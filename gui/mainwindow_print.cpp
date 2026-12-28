#include "../viewer_common/dimension_snapshot.h"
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
#include "dimension_project.h"
#include "layout_scale_properties.h"
#include "viewer2dstate.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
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
#include "layouttextutils.h"
#include "layout_image_export.h"
#include "layouts/LayoutVisibility.h"
#include "layouts/PageOutputMapping.h"
#include "layout_viewport_adapter.h"
#include "ui_render_size.h"
#include "logger.h"
#include "layoutlegenditems.h"
#include "Viewer2DPrintSettings.h"
#include "print_diagnostics.h"
#include "pdf/pdf_fixture_symbol_source.h"
#include "services/window_tasks.h"
#include "tableprinter.h"
#include "viewer2dpanel.h"
#include "viewer2dcommandrenderer.h"
#include "../viewer3d/render/layout_vector_capture.h"
#include <wx/statusbr.h>
#include <wx/timer.h>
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
  // Paint status without dispatching user input during a synchronous GL pass.
  window->GetStatusBar()->Update();
}

// The completion owns this timer on the GUI thread. The worker only receives
// an atomic counter, so closing the window cannot race a queued UI callback.
class LayoutPrintProgress final : public wxTimer {
public:
  LayoutPrintProgress(MainWindow *owner, size_t count) : window(owner), total(count) {
    if (total) Start(150);
  }
  std::shared_ptr<std::atomic_size_t> written = std::make_shared<std::atomic_size_t>(0);
  void Notify() override {
    const auto done = written->load();
    if (done == last) return;
    last = done;
    if (done >= total) {
      Stop();
      SetPrintStatus(window, _("Writing PDF..."));
    } else {
      SetPrintStatus(window, wxString::Format(_("PDF symbols %zu/%zu"), done, total));
    }
  }
private:
  MainWindow *window;
  size_t total;
  size_t last = 0;
};

struct CapturedPdfView {
  CommandBuffer buffer;
  Viewer2DViewState state;
};

std::optional<CapturedPdfView> CapturePdfView(Viewer2DPanel &panel,
                                             bool simplified, bool grid) {
  auto capture = std::make_shared<std::optional<CapturedPdfView>>();
  panel.CaptureFrameNow(
      [pending = std::weak_ptr(capture)](CommandBuffer buffer, Viewer2DViewState state) {
        if (auto result = pending.lock())
          result->emplace(CapturedPdfView{std::move(buffer), state});
      }, simplified, grid);
  return std::move(*capture);
}

std::optional<LayoutViewExportData> CaptureLayoutView(
    MainWindow *window, ConfigManager &cfg, Viewer2DOffscreenRenderer *offscreenRenderer,
    Viewer2DPanel *capturePanel, const layouts::Layout2DViewDefinition &view,
    const wxString &step, bool useSimplifiedFootprints, bool includeGrid) {
  viewer2d::Viewer2DState layoutState =
      viewer2d::FromLayoutDefinition(view);
  viewer2d::ApplyEditorRenderOptions(layoutState, cfg);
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
  viewer2d::ScopedViewer2DState stateGuard(
      capturePanel, nullptr, cfg, layoutState, nullptr, nullptr, false);
  auto projected = capturePanel->GetViewState();
  viewer2d::AttachPhysicalMapping(view, projected);
  viewer2d::Viewer2DRenderMapping mapping;
  viewer3d::layout::Capture crop;
  if (viewer2d::BuildViewMapping(projected, frame.width, frame.height, 0, mapping)
      && mapping.scale > 0) {
    // Include letterboxing and a conservative paper-space stroke allowance.
    constexpr double guard = 12.0;
    crop.left = mapping.minX - (mapping.offsetX + guard) / mapping.scale;
    crop.bottom = mapping.minY - (mapping.offsetY + guard) / mapping.scale;
    crop.right = crop.left + (frame.width + 2 * guard) / mapping.scale;
    crop.top = crop.bottom + (frame.height + 2 * guard) / mapping.scale;
  }
  crop.progress = [window, step](size_t done, size_t total) {
    SetPrintStatus(window, step + "   " + wxString::Format(_("Objects %zu/%zu"), done, total));
  };
  Viewer2DPanel::LayoutCaptureScope scope(*capturePanel, crop);
  auto capture = CapturePdfView(*capturePanel, useSimplifiedFootprints, includeGrid);
  if (!capture) return std::nullopt;
  LayoutViewExportData data;
  data.buffer = std::move(capture->buffer);
  viewer2d::AttachPhysicalMapping(view, capture->state);
  data.viewState = capture->state;
  if (data.viewState.viewportWidth <= 0)
    data.viewState.viewportWidth = viewportWidth;
  if (data.viewState.viewportHeight <= 0)
    data.viewState.viewportHeight = viewportHeight;
  data.frame = frame;
  data.zIndex = view.zIndex;
  data.drawFrame = view.drawFrame;
  data.appearance = view.appearance;
  const auto hidden = layouts::ResolveContentLayers(cfg.GetScene(), view.layers);
  if (view.renderOptions.showDimensions && !view.layers.Hides("Dimension"))
    if (const auto plane = viewer_common::DimensionPlane(view.camera.view))
      for (const auto &d : viewer_common::DimensionSnapshot(cfg).records)
        if (d.visible && d.plane == *plane && !dimensions::LayerHidden(cfg.GetScene(), d, hidden))
          data.dimensions.push_back(d);
  data.symbolSnapshot = scope.TakeSymbols(data.buffer);
  return data;
}

struct LayoutSymbolPreference {
  Viewer2DPanel &panel;
  bool saved;
  explicit LayoutSymbolPreference(Viewer2DPanel &panel)
      : panel(panel), saved(panel.GetPreferPerastageSvgSymbolsForLayouts()) {
    panel.SetPreferPerastageSvgSymbolsForLayouts(true);
  }
  ~LayoutSymbolPreference() { panel.SetPreferPerastageSvgSymbolsForLayouts(saved); }
};

} // namespace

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
  const auto projectEpoch = sceneClipboardEpoch;
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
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

  if (projectEpoch != sceneClipboardEpoch)
    return;

  Viewer2DOffscreenRenderer *offscreenRenderer = GetOffscreenRenderer();
  Viewer2DPanel *capturePanel =
      offscreenRenderer ? offscreenRenderer->GetPanel() : nullptr;
  if (!capturePanel) {
    wxMessageBox(_("2D viewport is not available."), _("Print Viewer 2D"),
                 wxOK | wxICON_ERROR);
    return;
  }

  Viewer2DPrintOptions opts; // Defaults to A3 portrait.
  opts.dimensionUnits = Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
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

  auto capture = CapturePdfView(*capturePanel, opts.useSimplifiedFootprints,
                                opts.printIncludeGrid);
  if (capture && viewport2DPanel && viewport2DPanel->ShowDimensions()) {
    const auto plane = viewer_common::DimensionPlane(static_cast<int>(capture->state.view));
    const auto hidden = cfg.GetHiddenLayers();
    if (plane)
      for (const auto &d : viewer_common::DimensionSnapshot(cfg).records)
        if (d.visible && d.plane == *plane && !dimensions::LayerHidden(cfg.GetScene(), d, hidden))
          opts.dimensions.push_back(d);
  }
  if (!capture || capture->buffer.commands.empty()) {
    SetPrintStatus(this, {});
    wxMessageBox(_("Unable to capture the 2D view for printing."),
                 _("Print Viewer 2D"), wxOK | wxICON_ERROR, this);
    return;
  }

  std::string diagnostics = BuildPrintDiagnostics(capture->buffer);
  if (ConsolePanel::Instance()) {
    ConsolePanel::Instance()->AppendMessage(
        wxString::FromUTF8(diagnostics));
  }

  const auto fixtureReport = capturePanel->GetLastFixtureDebugReport();
  if (!fixtureReport.empty()) {
    wxLogMessage(wxString::FromUTF8(fixtureReport));
    if (ConsolePanel::Instance()) {
      ConsolePanel::Instance()->AppendMessage(
          wxString::FromUTF8(fixtureReport));
    }
  }

  auto symbolSnapshot = capturePanel->GetBottomSymbolCacheSnapshot();
  windowTasks->Start(
      [capture = std::move(*capture), opts, outputPath, symbolSnapshot](perastage::BackgroundStopToken stop) mutable {
        opts.stop = stop;
        return ExportViewer2DToPdf(capture.buffer, capture.state, opts, outputPath,
                                   symbolSnapshot);
      },
      [this, outputPathDisplay](std::future<Viewer2DExportResult> &task) {
        const auto res = gui::ReadTaskResult(task, &Viewer2DExportResult::message);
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
  const auto document = *layout;
  layout = &document;
  const auto projectEpoch = sceneClipboardEpoch;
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

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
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

  if (projectEpoch != sceneClipboardEpoch)
    return;

  Viewer2DOffscreenRenderer *offscreenRenderer = GetOffscreenRenderer();
  Viewer2DPanel *capturePanel =
      offscreenRenderer ? offscreenRenderer->GetPanel() : nullptr;
  if (!capturePanel) {
    wxMessageBox(_("2D viewport is not available."), _("Print Layout"), wxOK,
                 this);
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
  SetPrintStatus(this, _("Printing layout..."));
  size_t totalSymbols = 0;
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
    legendData.options = legend.options;
    legendData.items = layouts::ResolveLegendItems(BuildLegendPopulation(
        cfg.GetScene(), layouts::LegendFilter(*layout, legend.options),
        legend.options.manufacturer), &legend);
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
  std::vector<LayoutViewExportData> views;
  views.reserve(layout->view2dViews.size());
  auto legendSvg = std::make_shared<PdfLegendSvgSnapshot>();
  {
    LayoutSymbolPreference symbolPreference(*capturePanel);
    for (const auto &view : layout->view2dViews) {
      const auto step = wxString::Format(_("PDF view %zu/%zu"), views.size() + 1,
                                         layout->view2dViews.size());
      SetPrintStatus(this, step);
      auto captured = CaptureLayoutView(this, cfg, offscreenRenderer, capturePanel,
                                        view, step, useSimplifiedFootprints, includeGrid);
      if (!captured) {
        SetPrintStatus(this, {});
        wxMessageBox(_("Unable to capture the 2D view for printing."),
                     _("Print Layout"), wxOK | wxICON_ERROR, this);
        return;
      }
      auto &data = *captured;
      totalSymbols += data.symbolSnapshot->size();
      views.push_back(std::move(data));
    }

    if (!layoutLegends.empty()) {
      SetPrintStatus(this, _("Preparing PDF legends..."));
      viewer3d::layout::Capture legendCapture;
      Viewer2DPanel::LayoutCaptureScope scope(*capturePanel, legendCapture);
      auto symbols = CaptureLegendSymbolSnapshot(capturePanel, cfg, true);
      for (auto &legend : layoutLegends) {
        legend.symbolSnapshot = symbols;
        for (const auto &item : legend.items) {
          if (item.symbolKey.empty()) continue;
          const auto captureSymbol = [&](SymbolViewKind view) {
            auto [entry, inserted] =
                legendSvg->try_emplace({item.symbolKey, item.gdtfPath, view});
            if (inserted)
              entry->second = viewer2d::pdf::LoadLegendSvg(item.symbolKey, item.gdtfPath, view);
          };
          if (item.showBottomSymbol) captureSymbol(SymbolViewKind::Bottom);
          if (item.showFrontSymbol) captureSymbol(SymbolViewKind::Front);
          if (item.showSideSymbol) captureSymbol(SymbolViewKind::Right);
        }
      }
    }
  }

  Viewer2DPrintOptions opts;
  opts.dimensionUnits = Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
  opts.fontCatalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  opts.legendSvgSnapshot = std::move(legendSvg);
  opts.pageWidthPt = outputPageW;
  opts.pageHeightPt = outputPageH;
  opts.marginPt = 0.0;
  opts.layoutScaleX = scaleX;
  opts.layoutScaleY = scaleY;
  opts.landscape = outputLandscape;
  opts.printIncludeGrid = includeGrid;
  opts.useSimplifiedFootprints = useSimplifiedFootprints;
  const std::filesystem::path outputPath(outputPathWx.ToStdWstring());
  auto progress = std::make_shared<LayoutPrintProgress>(this, totalSymbols);
  opts.layoutSymbolsWritten = progress->written;
  SetPrintStatus(this, totalSymbols ? wxString::Format(_("PDF symbols %zu/%zu"), size_t{0}, totalSymbols)
                                   : _("Writing PDF..."));
  windowTasks->Start(
      [views = std::move(views), opts, outputPath, legends = std::move(layoutLegends),
       tables = std::move(layoutTables), texts = std::move(layoutTexts),
       images = std::move(layoutImages), scales = std::move(exportScales)](perastage::BackgroundStopToken stop) mutable {
        opts.stop = stop;
        return ExportLayoutToPdf(views, legends, tables, texts, images, opts, outputPath, scales);
      },
      [this, outputPathWx, progress](std::future<Viewer2DExportResult> &task) {
        progress->Stop();
        const auto res = gui::ReadTaskResult(task, &Viewer2DExportResult::message);
        if (!res.success) {
          wxString msg = wxString::Format(_("Failed to generate layout PDF: %s"),
                                       wxString::FromUTF8(res.message));
          SetPrintStatus(this,
                         _("Print failed. Please review the error and try again."));
          wxMessageBox(msg, _("Print Layout"), wxOK | wxICON_ERROR, this);
        } else {
          SetPrintStatus(this, "");
          wxString successMessage =
              wxString::Format(_("Layout saved to %s"), outputPathWx);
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
}

void MainWindow::OnPrintTable(wxCommandEvent &WXUNUSED(event)) {
  TablePrinter::Print(this, GetDefaultGuiConfigServices().LegacyConfigManager(), OutputTables());
}
