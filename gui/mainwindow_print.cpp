#include "layouts/OrthographicViewportMapping.h"
#include <wx/richmsgdlg.h>
/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "mainwindow.h"
#include "layout_scale_properties.h"
#include "viewer2dstate.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <wx/intl.h>
#include <wx/choicdlg.h>

#include "configmanager.h"
#include "ui_feature_flags.h"
#include "guiconfigservices.h"
#include "legendsymbolcapture.h"
#include "consolepanel.h"
#include "fixturetablepanel.h"
#include "supporttablepanel.h"
#include "scene_table_columns.h"
#include "layouttextutils.h"
#include "layout_image_export.h"
#include "layouts/PageOutputMapping.h"
#include "layout_viewport_adapter.h"
#include "ui_render_size.h"
#include "logger.h"
#include "layoutlegenditems.h"
#include "Viewer2DPrintSettings.h"
#include "print_diagnostics.h"
#include "sceneobjecttablepanel.h"
#include "symbols/project_fixture_symbol_runtime.h"
#include "tableprinter.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer2doffscreenrenderer.h"
#include "viewer2dpdfexporter.h"
#include "viewer2dprintdialog.h"
#include "LayoutManager.h"
#include "projectutils.h"
#include "typography/font_resources.h"

namespace {
void SetPrintStatus(MainWindow *window, const wxString &message) {
  if (!window || !window->GetStatusBar())
    return;
  window->SetStatusText(message, 0);
}

std::vector<LayoutLegendItem> BuildLayoutLegendItems(
    const layouts::LayoutLegendDefinition *legend) {
  return layouts::ResolveLegendItems(BuildSharedLayoutLegendItems(), legend);
}


}

void MainWindow::OnPrintMenu(wxCommandEvent &WXUNUSED(event)) {
  wxArrayString choices;
  choices.Add(_("Layout"));
  choices.Add(_("2D View"));
  choices.Add(_("Table"));

  wxSingleChoiceDialog dialog(this, _("Select what to print:"),
                              _("Print"), choices);
  if (dialog.ShowModal() != wxID_OK)
    return;

  wxCommandEvent printEvent;
  const int selection = dialog.GetSelection();
  if (selection == 0) {
    OnPrintLayout(printEvent);
  } else if (selection == 1) {
    OnPrintViewer2D(printEvent);
  } else {
    OnPrintTable(printEvent);
  }
}

void MainWindow::OnPrintViewer2D(wxCommandEvent &WXUNUSED(event)) {
  Viewer2DOffscreenRenderer *offscreenRenderer = GetOffscreenRenderer();
  Viewer2DPanel *capturePanel =
      offscreenRenderer ? offscreenRenderer->GetPanel() : nullptr;
  if (!capturePanel) {
    wxMessageBox(_("2D viewport is not available."), _("Print Viewer 2D"),
                 wxOK | wxICON_ERROR);
    return;
  }

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  ConfigManager *cfgPtr = &cfg;
  print::Viewer2DPrintSettings settings =
      print::Viewer2DPrintSettings::LoadFromConfig(cfg);
  if (ui::IsFeatureEnabled(ui::FeatureFlag::PrintViewer2DDialog)) {
    Viewer2DPrintDialog settingsDialog(this, settings);
    if (settingsDialog.ShowModal() != wxID_OK)
      return;

    settings = settingsDialog.GetSettings();
  }
  ui::ApplyBuildDefaultsToViewer2DPrintSettings(settings);
  settings.includeGrid = true;
  settings.SaveToConfig(cfg);

  wxFileDialog dlg(this, _("Save 2D view as"), "", "viewer2d.pdf",
                   "PDF files (*.pdf)|*.pdf",
                   wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if (dlg.ShowModal() != wxID_OK)
    return;

  wxString outputPathWx = dlg.GetPath();
  outputPathWx.Trim(true).Trim(false);
  if (outputPathWx.empty()) {
    wxMessageBox(_("Please choose a destination file for the 2D view."),
                 _("Print Viewer 2D"), wxOK | wxICON_WARNING);
    return;
  }

  Viewer2DPrintOptions opts; // Defaults to A3 portrait.
  opts.fontCatalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  opts.landscape = settings.landscape;
  opts.printIncludeGrid = settings.includeGrid;
  opts.useSimplifiedFootprints = !settings.detailedFootprints;
  opts.pageWidthPt = settings.PageWidthPt();
  opts.pageHeightPt = settings.PageHeightPt();
  std::filesystem::path outputPath(
      std::filesystem::path(outputPathWx.ToStdWstring()));
  wxString outputPathDisplay = outputPathWx;
  SetPrintStatus(this, _("Printing 2D view..."));

  wxSize captureSize = viewport2DPanel ? viewport2DPanel->GetClientSize()
                                       : GetClientSize();
  if (captureSize.GetWidth() <= 0 || captureSize.GetHeight() <= 0) {
    captureSize = wxSize(1600, 900);
  }
  if (viewport2DPanel)
    viewport2DPanel->SaveViewToConfig();
  offscreenRenderer->SetViewportSize(captureSize);
  offscreenRenderer->PrepareForCapture();

  capturePanel->CaptureFrameNow(
      [this, capturePanel, opts, outputPath, outputPathDisplay](
          CommandBuffer buffer, Viewer2DViewState state) {
        if (buffer.commands.empty()) {
          wxMessageBox(_("Unable to capture the 2D view for printing."),
                       _("Print Viewer 2D"), wxOK | wxICON_ERROR);
          return;
        }

        std::string diagnostics = BuildPrintDiagnostics(buffer);
        if (ConsolePanel::Instance()) {
          ConsolePanel::Instance()->AppendMessage(
              wxString::FromUTF8(diagnostics));
        }

        std::string fixtureReport;
        if (capturePanel)
          fixtureReport = capturePanel->GetLastFixtureDebugReport();
        if (!fixtureReport.empty()) {
          wxLogMessage(wxString::FromUTF8(fixtureReport));
          if (ConsolePanel::Instance()) {
            ConsolePanel::Instance()->AppendMessage(
                wxString::FromUTF8(fixtureReport));
          }
        }

        std::shared_ptr<const SymbolDefinitionSnapshot> symbolSnapshot = nullptr;
        if (capturePanel) {
          symbolSnapshot = capturePanel->GetBottomSymbolCacheSnapshot();
        }

        // Run the PDF generation off the UI thread to avoid freezing the
        // window while writing potentially large plans to disk.
        std::thread([this, buffer = std::move(buffer), state, opts, outputPath,
                     outputPathDisplay, symbolSnapshot]() {
          Viewer2DExportResult res = ExportViewer2DToPdf(
              buffer, state, opts, outputPath, symbolSnapshot);

          wxTheApp->CallAfter([this, res, outputPathDisplay]() {
            if (!res.success) {
              wxString msg = wxString::Format(_("Failed to generate PDF plan: %s"),
                                           wxString::FromUTF8(res.message));
              SetPrintStatus(this, _("Print failed. Please review the error and try again."));
              wxMessageBox(msg, _("Print Viewer 2D"), wxOK | wxICON_ERROR, this);
            } else {
              SetPrintStatus(this, res.fontDiagnostics.empty() ? wxString{} :
                             wxString::FromUTF8(res.fontDiagnostics.front()));
              if (auto *console = ConsolePanel::Instance())
                for (const auto &warning : res.fontDiagnostics)
                  console->AppendMessage(wxString::FromUTF8(warning));
              wxMessageBox(wxString::Format(_("2D view saved to %s"), outputPathDisplay),
                           _("Print Viewer 2D"), wxOK | wxICON_INFORMATION, this);
            }
          });
        }).detach();
      },
      opts.useSimplifiedFootprints, opts.printIncludeGrid);
}

// Captures layout views and exports them as a PDF using the current print settings.
void MainWindow::OnPrintLayout(wxCommandEvent &WXUNUSED(event)) {
  // Flow overview: validate selection and 2D resources, collect settings/file,
  // scale frames to the output, and capture views sequentially before exporting
  // to PDF (ordering guarantees consistent renderer/caches during export).
  if (activeLayoutName.empty()) {
    wxMessageBox(_("No layout is selected."), _("Print Layout"), wxOK | wxICON_WARNING,
                 this);
    return;
  }

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout) {
    wxMessageBox(_("Selected layout is not available."), _("Print Layout"), wxOK,
                 this);
    return;
  }
  const bool hasFixedScale = std::any_of(layout->view2dViews.begin(), layout->view2dViews.end(),
      [](const auto &v) { return v.scaleMode == layouts::ViewportScaleMode::Fixed; });
  const bool hasResolvedScales = std::ranges::any_of(layout->scaleAnnotations,
      [&](const auto &item) {
        return layouts::ResolveScaleAnnotation(*layout, item).status == layouts::ScaleStatus::Resolved;
      });
  const bool layoutIsEmpty =
      layout->view2dViews.empty() && layout->legendViews.empty() &&
      layout->eventTables.empty() && layout->textViews.empty() &&
      layout->imageViews.empty() && layout->scaleAnnotations.empty();
  if (layoutIsEmpty) {
    wxMessageBox(_("The selected layout is empty."),
                 _("Print Layout"), wxOK | wxICON_INFORMATION, this);
    return;
  }

  Viewer2DOffscreenRenderer *offscreenRenderer = GetOffscreenRenderer();
  Viewer2DPanel *capturePanel =
      offscreenRenderer ? offscreenRenderer->GetPanel() : nullptr;
  if (!capturePanel) {
    wxMessageBox(_("2D viewport is not available."), _("Print Layout"), wxOK,
                 this);
    return;
  }

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  ConfigManager *cfgPtr = &cfg;
  print::Viewer2DPrintSettings settings =
      print::Viewer2DPrintSettings::LoadFromConfig(cfg);
  settings.pageSize = layout->pageSetup.pageSize;
  settings.landscape = layout->pageSetup.landscape;
  if (ui::IsFeatureEnabled(ui::FeatureFlag::PrintViewer2DDialog)) {
    Viewer2DPrintDialog settingsDialog(this, settings, false);
    if (settingsDialog.ShowModal() != wxID_OK)
      return;

    settings = settingsDialog.GetSettings();
  }
  settings.landscape = layout->pageSetup.landscape;
  if (hasFixedScale || hasResolvedScales) ui::ApplyBuildDefaultsToViewer2DPrintSettings(settings, layout->pageSetup);
  else ui::ApplyBuildDefaultsToViewer2DPrintSettings(settings);
  settings.includeGrid = true;
  // Layout printing is derived: do not publish print preferences as project edits.

  wxFileDialog dlg(this, _("Save layout as"), "", "layout.pdf",
                   "PDF files (*.pdf)|*.pdf",
                   wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if (dlg.ShowModal() != wxID_OK)
    return;

  wxString outputPathWx = dlg.GetPath();
  outputPathWx.Trim(true).Trim(false);
  if (outputPathWx.empty()) {
    wxMessageBox(_("Please choose a destination file for the layout."),
                 _("Print Layout"), wxOK | wxICON_WARNING, this);
    return;
  }

  print::PageSetup outputSetup = settings;
  outputSetup.landscape = layout->pageSetup.landscape;
  const double outputPageW = outputSetup.PageWidthPt();
  const double outputPageH = outputSetup.PageHeightPt();
  const bool outputLandscape = outputSetup.landscape;
  const double layoutPageW = layout->pageSetup.PageWidthPt();
  const double layoutPageH = layout->pageSetup.PageHeightPt();
  layouts::composition::PageOutputMapping pageMapping;
  try {
    layouts::ValidatePhysicalOutput(hasFixedScale || hasResolvedScales,
        outputPageW / layoutPageW, outputPageH / layoutPageH);
    pageMapping = layouts::composition::PageFitForSizes(layoutPageW, layoutPageH, outputPageW, outputPageH);
  } catch (const std::invalid_argument &error) {
    wxMessageBox(wxString::Format(_("Failed to generate layout PDF: %s"), wxString::FromUTF8(error.what())),
                 _("Print Layout"), wxOK | wxICON_ERROR, this);
    return;
  }
  const double scaleX = outputPageW / layoutPageW;
  const double scaleY = outputPageH / layoutPageH;

  const bool useSimplifiedFootprints = !settings.detailedFootprints;
  const bool includeGrid = true;
  std::vector<layouts::Layout2DViewDefinition> layoutViews =
      layout->view2dViews;
  auto projectSymbols =
      std::make_shared<const symbols::ProjectFixtureSymbolStore>(
          cfg.GetProjectFixtureSymbols());
  std::vector<LayoutLegendExportData> layoutLegends;
  layoutLegends.reserve(layout->legendViews.size());
  std::vector<LayoutEventTableExportData> layoutTables;
  layoutTables.reserve(layout->eventTables.size());
  std::vector<LayoutTextExportData> layoutTexts;
  layoutTexts.reserve(layout->textViews.size());
  std::vector<LayoutImageExportData> layoutImages;
  layoutImages.reserve(layout->imageViews.size());
  for (const auto &legend : layout->legendViews) {
    LayoutLegendExportData legendData;
    legendData.items = BuildLayoutLegendItems(&legend);
    legendData.zIndex = legend.zIndex;
    legendData.showChannelColumn = legend.showChannelColumn;
    legendData.frame = legend.frame;
    legendData.appearance = legend.appearance;
    legendData.fontFamily = legend.fontFamily;
    layoutLegends.push_back(std::move(legendData));
  }
  for (const auto &table : layout->eventTables) {
    LayoutEventTableExportData tableData;
    tableData.fields = table.fields;
    tableData.zIndex = table.zIndex;
    tableData.frame = table.frame;
    tableData.appearance = table.appearance;
    tableData.fontFamily = table.fontFamily;
    layoutTables.push_back(std::move(tableData));
  }
  for (const auto &text : layout->textViews) {
    layoutTexts.push_back(
        layouttext::BuildLayoutTextExportData(text));
  }
  for (const auto &image : layout->imageViews) {
    std::string diagnostic;
    auto imageData = gui::BuildLayoutImageExportData(image, pageMapping, &diagnostic);
    if (!diagnostic.empty()) Logger::Instance().Log(diagnostic);
    if (imageData.has_value())
      layoutImages.push_back(std::move(*imageData));
  }
  std::vector<LayoutScaleExportData> exportScales;
  const auto scaleUnits = Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
  for (const auto &annotation : layout->scaleAnnotations) {
    const auto mapping = layouts::ResolveScaleAnnotation(*layout, annotation);
    auto &scale = exportScales.emplace_back(LayoutScaleExportData{annotation, mapping, scaleUnits, {}});
    if (mapping.status != layouts::ScaleStatus::Resolved)
      scale.diagnostic = wxString::Format(_("Scale annotation #%d omitted. %s"), annotation.id,
          gui::layoutproperties::ScaleStatusText(mapping.status)).utf8_string();
  }
  auto exportViews = std::make_shared<std::vector<LayoutViewExportData>>();
  exportViews->reserve(layoutViews.size());
  auto exportLegends =
      std::make_shared<std::vector<LayoutLegendExportData>>(
          std::move(layoutLegends));
  auto exportTables =
      std::make_shared<std::vector<LayoutEventTableExportData>>(
          std::move(layoutTables));
  auto exportTexts =
      std::make_shared<std::vector<LayoutTextExportData>>(
          std::move(layoutTexts));
  auto exportImages =
      std::make_shared<std::vector<LayoutImageExportData>>(
          std::move(layoutImages));

  if (capturePanel)
    capturePanel->SetPreferPerastageSvgSymbolsForLayouts(true);

  auto captureNext =
      std::make_shared<std::function<void(size_t)>>();
  *captureNext =
      [this, captureNext, exportViews, layoutViews, offscreenRenderer,
       capturePanel, cfgPtr, useSimplifiedFootprints, includeGrid, scaleX,
       scaleY, outputPageW, outputPageH, outputLandscape, exportLegends,
       exportTables, exportTexts, exportImages, outputPathWx,
       projectSymbols, exportScales = std::move(exportScales)](size_t index) mutable {
        if (index >= layoutViews.size()) {
          Viewer2DPrintOptions opts;
          opts.fontCatalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
          opts.pageWidthPt = outputPageW;
          opts.pageHeightPt = outputPageH;
          opts.marginPt = 0.0;
          opts.layoutScaleX = scaleX;
          opts.layoutScaleY = scaleY;
          opts.landscape = outputLandscape;
          opts.printIncludeGrid = includeGrid;
          opts.useSimplifiedFootprints = useSimplifiedFootprints;
          std::filesystem::path outputPath(
              std::filesystem::path(outputPathWx.ToStdWstring()));
          wxString outputPathDisplay = outputPathWx;
          auto viewsToExport = std::move(*exportViews);
          auto legendsToExport = std::move(*exportLegends);
          auto tablesToExport = std::move(*exportTables);
          auto textsToExport = std::move(*exportTexts);
          auto imagesToExport = std::move(*exportImages);
          if (capturePanel) {
            auto legendSymbols =
                CaptureLegendSymbolSnapshot(capturePanel, *cfgPtr, true);
            for (auto &legend : legendsToExport) {
              legend.symbolSnapshot = legendSymbols;
            }
          }

          std::thread([this, views = std::move(viewsToExport), opts,
                       legends = std::move(legendsToExport),
                       tables = std::move(tablesToExport),
                       texts = std::move(textsToExport),
                       images = std::move(imagesToExport), outputPath,
                       outputPathDisplay, projectSymbols, scales = std::move(exportScales)]() {
            symbols::ScopedProjectFixtureSymbolReadContext symbolReadContext(
                projectSymbols);
            Viewer2DExportResult res =
                ExportLayoutToPdf(views, legends, tables, texts, images, opts,
                                  outputPath, scales);

            wxTheApp->CallAfter([this, res, outputPathDisplay]() {
              if (!res.success) {
                wxString msg = wxString::Format(_("Failed to generate layout PDF: %s"),
                                             wxString::FromUTF8(res.message));
                SetPrintStatus(this,
                               _("Print failed. Please review the error and try again."));
                wxMessageBox(msg, _("Print Layout"), wxOK | wxICON_ERROR, this);
              } else {
                SetPrintStatus(this, "");
                wxString successMessage =
                    wxString::Format(_("Layout saved to %s"), outputPathDisplay);
                successMessage += wxString::Format(
                    _("\n\nSymbol summary:\nPerastage symbols: %zu\nRendered fallbacks: %zu"),
                    res.perastageSymbolInstances,
                    res.fallbackSymbolInstances);
                auto diagnostics = res.scaleDiagnostics;
                diagnostics.insert(diagnostics.end(), res.fontDiagnostics.begin(), res.fontDiagnostics.end());
                diagnostics.insert(diagnostics.end(), res.legendTextDiagnostics.begin(),
                                   res.legendTextDiagnostics.end());
                diagnostics.insert(diagnostics.end(), res.eventTableTextDiagnostics.begin(),
                                   res.eventTableTextDiagnostics.end());
                wxRichMessageDialog dialog(this, successMessage, _("Print Layout"),
                    wxOK | (diagnostics.empty() ? wxICON_INFORMATION : wxICON_WARNING));
                if (!diagnostics.empty()) {
                  wxString details;
                  for (const auto &finding : diagnostics) details += wxString::FromUTF8(finding) + "\n";
                  dialog.SetMessage(successMessage + "\n\n" + wxString::FromUTF8(diagnostics.front()));
                  dialog.ShowDetailedText(details);
                }
                dialog.ShowModal();
              }
            });
          }).detach();
          if (capturePanel)
            capturePanel->SetPreferPerastageSvgSymbolsForLayouts(false);
          return;
        }

        const auto &view = layoutViews[index];
        viewer2d::Viewer2DState layoutState =
            viewer2d::FromLayoutDefinition(view);
        viewer2d::ApplyEditorRenderOptions(layoutState, *cfgPtr);
        layoutState.renderOptions.darkMode = false;

        const auto frame = layouts::ResolveViewportFrame(view);
        const bool fixed = view.scaleMode == layouts::ViewportScaleMode::Fixed;
        const int fallbackViewportWidth = fixed ? 1600 :
            layouts::ResolveFreeCameraDimension(view.camera.viewportWidth, frame.width);
        const int fallbackViewportHeight = fixed ? 1200 :
            layouts::ResolveFreeCameraDimension(view.camera.viewportHeight, frame.height);
        const int viewportWidth =
            fallbackViewportWidth > 0 ? fallbackViewportWidth : 1600;
        const int viewportHeight =
            fallbackViewportHeight > 0 ? fallbackViewportHeight : 900;

        if (offscreenRenderer && viewportWidth > 0 && viewportHeight > 0) {
          offscreenRenderer->SetViewportSize(
              wxSize(viewportWidth, viewportHeight));
          offscreenRenderer->PrepareForCapture();
        }

        const auto framebuffer = ResolveRenderSize(capturePanel);
        viewer2d::PreparePhysicalCapture(view, layoutState.camera,
            framebuffer.IsValid() ? framebuffer.width : viewportWidth,
            framebuffer.IsValid() ? framebuffer.height : viewportHeight);
        auto stateGuard = std::make_shared<viewer2d::ScopedViewer2DState>(
            capturePanel, nullptr, *cfgPtr, layoutState, nullptr, nullptr,
            false);
        capturePanel->CaptureFrameNow(
            [captureNext, exportViews, view, viewportWidth, viewportHeight,
             capturePanel,
             stateGuard](CommandBuffer buffer, Viewer2DViewState state) {
              LayoutViewExportData data;
              data.buffer = std::move(buffer);
              viewer2d::AttachPhysicalMapping(view, state);
              data.viewState = state;
              if (data.viewState.viewportWidth <= 0)
                data.viewState.viewportWidth = viewportWidth;
              if (data.viewState.viewportHeight <= 0)
                data.viewState.viewportHeight = viewportHeight;
              data.frame = layouts::ResolveViewportFrame(view);
              data.zIndex = view.zIndex;
              data.drawFrame = view.drawFrame;
              data.appearance = view.appearance;
              if (capturePanel)
                data.symbolSnapshot =
                    capturePanel->GetBottomSymbolCacheSnapshot();
              exportViews->push_back(std::move(data));
              (*captureNext)(exportViews->size());
            },
            useSimplifiedFootprints, includeGrid);
      };

  SetPrintStatus(this, _("Printing layout..."));
  (*captureNext)(0);
}

void MainWindow::OnPrintTable(wxCommandEvent &WXUNUSED(event)) {
  struct PrintableTableChoice {
    wxString label;
    wxDataViewListCtrl *ctrl = nullptr;
    const std::vector<wxString> *titles = nullptr;
    TablePrinter::TableType type = TablePrinter::TableType::Fixtures;
  };

  std::vector<PrintableTableChoice> tableChoices;
  if (fixturePanel)
    tableChoices.push_back({gui::scene_tables::Title(perastage::tables::Id::Fixtures), fixturePanel->GetTableCtrl(),
                            &fixturePanel->GetModelColumnTitles(),
                            TablePrinter::TableType::Fixtures});
  if (trussPanel)
    tableChoices.push_back({gui::scene_tables::Title(perastage::tables::Id::Trusses), trussPanel->GetTableCtrl(),
                            &trussPanel->GetModelColumnTitles(),
                            TablePrinter::TableType::Trusses});
  if (supportPanel)
    tableChoices.push_back({gui::scene_tables::Title(perastage::tables::Id::Supports), supportPanel->GetTableCtrl(),
                            &supportPanel->GetModelColumnTitles(),
                            TablePrinter::TableType::Supports});
  if (sceneObjPanel)
    tableChoices.push_back({gui::scene_tables::Title(perastage::tables::Id::SceneObjects), sceneObjPanel->GetTableCtrl(),
                            &sceneObjPanel->GetModelColumnTitles(),
                            TablePrinter::TableType::SceneObjects});
  if (tableChoices.empty())
    return;

  wxArrayString options;
  for (const auto &choice : tableChoices)
    options.Add(choice.label);

  wxSingleChoiceDialog dlg(this, _("Select table"), _("Print Table"), options);
  if (dlg.ShowModal() != wxID_OK)
    return;

  const int selection = dlg.GetSelection();
  if (selection < 0 || static_cast<size_t>(selection) >= tableChoices.size())
    return;

  const auto &choice = tableChoices[static_cast<size_t>(selection)];
  if (choice.ctrl)
    TablePrinter::Print(this, choice.ctrl, choice.type,
                        GetDefaultGuiConfigServices().LegacyConfigManager(), *choice.titles);
}
