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
#include "dimension_table.h"
#include "viewer3dpanel.h"
#include "native_gui_publication.h"
#include "main_toolbar_pane_policy.h"
#include "startup_profile.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

#include <wx/notebook.h>

#include "app_version.h"
#include "build_info.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "highlight_status_bar.h"
#include "logger.h"
#include "consolepanel.h"
#include "fixturetablepanel.h"
#include "supporttablepanel.h"
#include "scene_table_columns.h"
#include "inspection/inspector_workspace_panel.h"
#include "layout2dviewdialog.h"
#include "preference_draft.h"
#include "layoutimageutils.h"
#include "layoutpanel.h"
#include "layoutviewerpanel.h"
#include "layoutviewpresets.h"
#include "layerpanel.h"
#include "scene_navigator_panel.h"
#include "riggingpanel.h"
#include "sceneobjecttablepanel.h"
#include "scene_entity_table.h"
#include "summarypanel.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer2drenderpanel.h"
#include "LayoutManager.h"

namespace {
layouts::Layout2DViewFrame BuildDefaultLayout2DFrame(
    const layouts::LayoutDefinition &layout) {
  constexpr double kFrameScale = 0.6;
  constexpr int kMinFrameSize = 120;

  const double pageWidth = layout.pageSetup.PageWidthPt();
  const double pageHeight = layout.pageSetup.PageHeightPt();

  int width = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageWidth * kFrameScale)));
  int height = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageHeight * kFrameScale)));

  width = std::min(width, static_cast<int>(std::lround(pageWidth)));
  height = std::min(height, static_cast<int>(std::lround(pageHeight)));

  int x =
      std::max(0, static_cast<int>(std::lround((pageWidth - width) / 2.0)));
  int y =
      std::max(0, static_cast<int>(std::lround((pageHeight - height) / 2.0)));

  return {x, y, width, height};
}

bool IsPaneShown(wxAuiManager *manager, const char *name) {
  if (!manager)
    return false;
  const auto &pane = manager->GetPane(name);
  return pane.IsOk() && pane.IsShown();
}

bool IsPerspectiveCompatibleWithPreset(wxAuiManager *manager,
                                       const LayoutViewPreset &preset) {
  if (!manager)
    return false;

  if (preset.name == "3d_layout_view") {
    return IsPaneShown(manager, "3DViewport") &&
           !IsPaneShown(manager, "2DViewport") &&
           !IsPaneShown(manager, "LayoutViewer");
  }

  if (preset.name == "2d_layout_view") {
    return IsPaneShown(manager, "2DViewport") &&
           !IsPaneShown(manager, "3DViewport") &&
           !IsPaneShown(manager, "LayoutViewer");
  }

  if (preset.name == "layout_mode_view") {
    return IsPaneShown(manager, "LayoutViewer") &&
           !IsPaneShown(manager, "3DViewport") &&
           !IsPaneShown(manager, "2DViewport");
  }

  if (preset.name == "inspector_view") {
    return IsPaneShown(manager, "InspectorWorkspace") &&
           !IsPaneShown(manager, "3DViewport") &&
           !IsPaneShown(manager, "2DViewport") &&
           !IsPaneShown(manager, "LayoutViewer");
  }

  return true;
}

bool PerspectiveHasDuplicatePaneNames(const std::string &perspective) {
  std::unordered_set<std::string> paneNames;
  std::size_t offset = 0;
  while (true) {
    const std::size_t namePos = perspective.find("name=", offset);
    if (namePos == std::string::npos)
      break;
    const std::size_t valueStart = namePos + 5;
    const std::size_t valueEnd = perspective.find(';', valueStart);
    if (valueEnd == std::string::npos)
      break;

    std::string paneName = perspective.substr(valueStart, valueEnd - valueStart);
    if (!paneName.empty()) {
      if (!paneNames.insert(paneName).second)
        return true;
    }
    offset = valueEnd + 1;
  }
  return false;
}

void OverridePaneProportion(std::string &perspective, const std::string &paneName,
                            const std::string &proportionValue) {
  const std::string nameToken = "name=" + paneName + ";";
  std::size_t searchPos = 0;
  while (true) {
    const std::size_t namePos = perspective.find(nameToken, searchPos);
    if (namePos == std::string::npos)
      break;

    std::size_t paneStart = perspective.rfind('|', namePos);
    paneStart = (paneStart == std::string::npos) ? 0 : paneStart + 1;
    std::size_t paneEnd = perspective.find('|', namePos);
    if (paneEnd == std::string::npos)
      paneEnd = perspective.size();

    const std::size_t propPos = perspective.find("prop=", paneStart);
    if (propPos != std::string::npos && propPos < paneEnd) {
      const std::size_t valueStart = propPos + 5;
      const std::size_t valueEnd = perspective.find(';', valueStart);
      if (valueEnd != std::string::npos && valueEnd <= paneEnd) {
        perspective.replace(valueStart, valueEnd - valueStart, proportionValue);
      }
    }

    searchPos = paneEnd;
  }
}

std::string ApplyBottomPaneProportionsToPerspective(
    const std::string &perspective) {
  std::string adjusted = perspective;
  OverridePaneProportion(adjusted, "Console", "45000");
  OverridePaneProportion(adjusted, "RiggingPanel", "55000");
  return adjusted;
}

layouts::Layout2DViewFrame BuildDefaultLayoutLegendFrame(
    const layouts::LayoutDefinition &layout) {
  constexpr double kWidthScale = 0.35;
  constexpr double kHeightScale = 0.4;
  constexpr int kMinFrameSize = 120;
  constexpr int kMargin = 20;

  const double pageWidth = layout.pageSetup.PageWidthPt();
  const double pageHeight = layout.pageSetup.PageHeightPt();

  int width = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageWidth * kWidthScale)));
  int height = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageHeight * kHeightScale)));

  width = std::min(width, static_cast<int>(std::lround(pageWidth)));
  height = std::min(height, static_cast<int>(std::lround(pageHeight)));

  int x = std::max(
      0, static_cast<int>(std::lround(pageWidth - width - kMargin)));
  int y = std::max(0, kMargin);

  return {x, y, width, height};
}

layouts::Layout2DViewFrame BuildDefaultLayoutEventTableFrame(
    const layouts::LayoutDefinition &layout) {
  constexpr double kWidthScale = 0.45;
  constexpr double kHeightScale = 0.3;
  constexpr int kMinFrameSize = 140;
  constexpr int kMargin = 20;

  const double pageWidth = layout.pageSetup.PageWidthPt();
  const double pageHeight = layout.pageSetup.PageHeightPt();

  int width = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageWidth * kWidthScale)));
  int height = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageHeight * kHeightScale)));

  width = std::min(width, static_cast<int>(std::lround(pageWidth)));
  height = std::min(height, static_cast<int>(std::lround(pageHeight)));

  int x = std::max(0, kMargin);
  int y = std::max(
      0, static_cast<int>(std::lround(pageHeight - height - kMargin)));

  return {x, y, width, height};
}

layouts::Layout2DViewFrame BuildDefaultLayoutTextFrame(
    const layouts::LayoutDefinition &layout) {
  constexpr double kWidthScale = 0.35;
  constexpr double kHeightScale = 0.14;
  constexpr int kMinFrameSize = 80;
  constexpr int kMargin = 20;

  const double pageWidth = layout.pageSetup.PageWidthPt();
  const double pageHeight = layout.pageSetup.PageHeightPt();

  int width = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageWidth * kWidthScale)));
  int height = std::max(
      kMinFrameSize,
      static_cast<int>(std::lround(pageHeight * kHeightScale)));

  width = std::min(width, static_cast<int>(std::lround(pageWidth)));
  height = std::min(height, static_cast<int>(std::lround(pageHeight)));

  int x =
      std::max(0, static_cast<int>(std::lround((pageWidth - width) / 2.0)));
  int y = std::max(0, kMargin);

  return {x, y, width, height};
}

layouts::Layout2DViewFrame BuildDefaultLayoutImageFrame(
    const layouts::LayoutDefinition &layout, double aspectRatio) {
  constexpr double kMaxScale = 0.4;
  constexpr int kMinFrameSize = 120;

  const double pageWidth = layout.pageSetup.PageWidthPt();
  const double pageHeight = layout.pageSetup.PageHeightPt();
  const double ratio = aspectRatio > 0.0 ? aspectRatio : 1.0;

  double width = pageWidth * kMaxScale;
  double height = width / ratio;
  if (height > pageHeight * kMaxScale) {
    height = pageHeight * kMaxScale;
    width = height * ratio;
  }

  if (width < kMinFrameSize || height < kMinFrameSize) {
    const double scale =
        std::max(kMinFrameSize / width, kMinFrameSize / height);
    width *= scale;
    height *= scale;
  }

  const double maxScale = std::min(pageWidth / width, pageHeight / height);
  if (maxScale < 1.0) {
    width *= maxScale;
    height *= maxScale;
  }

  int finalWidth = static_cast<int>(std::lround(width));
  int finalHeight = static_cast<int>(std::lround(height));

  int x = std::max(
      0, static_cast<int>(std::lround((pageWidth - finalWidth) / 2.0)));
  int y = std::max(
      0, static_cast<int>(std::lround((pageHeight - finalHeight) / 2.0)));

  return {x, y, finalWidth, finalHeight};
}

const layouts::Layout2DViewDefinition *FindLayout2DViewById(
    const layouts::LayoutDefinition *layout, int viewId) {
  if (!layout || viewId <= 0)
    return nullptr;
  for (const auto &view : layout->view2dViews) {
    if (view.id == viewId)
      return &view;
  }
  return nullptr;
}
}

void MainWindow::SetupLayout() {
  CreateMenuBar();

  // Initialize AUI manager for dynamic pane layout
  auiManager = new wxAuiManager(this);
  Bind(wxEVT_AUI_PANE_CLOSE, &MainWindow::OnPaneClose, this);

  CreateToolBars();

  // Create notebook with data panels
  notebook = new wxNotebook(this, wxID_ANY);
  notebook->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED,
                 &MainWindow::OnNotebookPageChanged, this);

  fixturePanel = new FixtureTablePanel(
      notebook, guiConfigServices, gui::InitialPopulationPolicy::Deferred);
  FixtureTablePanel::SetInstance(fixturePanel);
  notebook->AddPage(fixturePanel, gui::scene_tables::Title(perastage::tables::Id::Fixtures));

  trussPanel = new TrussTablePanel(
      notebook, guiConfigServices, gui::InitialPopulationPolicy::Deferred);
  TrussTablePanel::SetInstance(trussPanel);
  notebook->AddPage(trussPanel, gui::scene_tables::Title(perastage::tables::Id::Trusses));

  supportPanel = new SupportTablePanel(
      notebook, guiConfigServices, gui::InitialPopulationPolicy::Deferred);
  SupportTablePanel::SetInstance(supportPanel);
  notebook->AddPage(supportPanel, gui::scene_tables::Title(perastage::tables::Id::Supports));

  sceneObjPanel = new SceneObjectTablePanel(
      notebook, guiConfigServices, gui::InitialPopulationPolicy::Deferred);
  SceneObjectTablePanel::SetInstance(sceneObjPanel);
  notebook->AddPage(sceneObjPanel, gui::scene_tables::Title(perastage::tables::Id::SceneObjects));
  for (const auto id : {perastage::tables::Id::FocusPoints, perastage::tables::Id::VideoDevices})
    notebook->AddPage(new gui::SceneEntityTable(*notebook, *guiConfigServices, id), gui::scene_tables::Title(id));

  dimensionsTable = gui::CreateDimensionTable(*notebook, *guiConfigServices);
  notebook->AddPage(dimensionsTable, _("Dimensions"));

  // Add notebook on the left so the viewport can occupy
  // the remaining (and larger) central area
  int halfWidth = GetClientSize().GetWidth() / 2;

  auiManager->AddPane(notebook, wxAuiPaneInfo()
                                    .Name("DataNotebook")
                                    .Caption(_("Data Views"))
                                    .Left()
                                    .BestSize(500, 600)
                                    .MinSize(wxSize(200, 300))
                                    .PaneBorder(false)
                                    .CaptionVisible(true)
                                    .CloseButton(true)
                                    .MaximizeButton(true));

  // Bottom console panel for messages
  consolePanel = new ConsolePanel(this);
  ConsolePanel::SetInstance(consolePanel);
  auiManager->AddPane(consolePanel, wxAuiPaneInfo()
                                        .Name("Console")
                                        .Caption(_("Console"))
                                        .Bottom()
                                        .Layer(1)
                                        .BestSize(-1, 150)
                                        .CloseButton(true)
                                        .MaximizeButton(true)
                                        .PaneBorder(true));

  sceneNavigatorPanel = new SceneNavigatorPanel(
      *this, guiConfigServices->LegacyConfigManager(), guiConfigServices->Preferences());
  layerPanel = sceneNavigatorPanel->Layers();
  LayerPanel::SetInstance(layerPanel);
  auiManager->AddPane(sceneNavigatorPanel, wxAuiPaneInfo()
                                      .Name("LayerPanel")
                                      .Caption(_("Scene Navigator"))
                                      .Right()
                                      .Layer(1)
                                      .Row(0)
                                      .Position(0)
                                      .BestSize(FromDIP(wxSize(295, 300)))
                                      .MinSize(FromDIP(wxSize(195, 175)))
                                      .CloseButton(true)
                                      .MaximizeButton(true)
                                      .PaneBorder(true));

  layoutPanel = new LayoutPanel(this);
  LayoutPanel::SetInstance(layoutPanel);
  auiManager->AddPane(layoutPanel, wxAuiPaneInfo()
                                       .Name("LayoutPanel")
                                       .Caption(_("Layouts"))
                                       .Left()
                                       .Row(1)
                                       .Position(0)
                                       .BestSize(FromDIP(wxSize(205, 260)))
                                       .MinSize(FromDIP(wxSize(145, 160)))
                                       .CloseButton(true)
                                       .MaximizeButton(true)
                                       .PaneBorder(true)
                                       .Hide());

  layoutViewerPanel = new LayoutViewerPanel(this);
  auiManager->AddPane(layoutViewerPanel, wxAuiPaneInfo()
                                            .Name("LayoutViewer")
                                            .Caption(_("Layout Viewer"))
                                            .Center()
                                            .Dockable(true)
                                            .CaptionVisible(true)
                                            .PaneBorder(false)
                                            .BestSize(halfWidth, 600)
                                            .MinSize(wxSize(200, 300))
                                            .CloseButton(true)
                                            .MaximizeButton(true)
                                            .Hide());

  CreateLayoutProperties();

  summaryPanel = new SummaryPanel(this);
  SummaryPanel::SetInstance(summaryPanel);
  auiManager->AddPane(summaryPanel, wxAuiPaneInfo()
                                        .Name("SummaryPanel")
                                        .Caption(_("Summary"))
                                        .Right()
                                        .Layer(1)
                                        .Row(0)
                                        .Position(1)
                                        .BestSize(295, 150)
                                        .CloseButton(true)
                                        .MaximizeButton(true)
                                        .PaneBorder(true));

  riggingPanel = new RiggingPanel(this);
  RiggingPanel::SetInstance(riggingPanel);
  auiManager->AddPane(riggingPanel, wxAuiPaneInfo()
                                        .Name("RiggingPanel")
                                        .Caption(_("Rigging"))
                                        .Bottom()
                                        .Layer(1)
                                        .Row(0)
                                        .Position(1)
                                        .BestSize(720, 200)
                                        .MinSize(wxSize(500, 200))
                                        .CloseButton(true)
                                        .MaximizeButton(true)
                                        .PaneBorder(true));

  inspectorWorkspacePanel = new gui::inspection::InspectorWorkspacePanel(
      this, guiConfigServices->Preferences(), guiConfigServices->Project());
  auiManager->AddPane(inspectorWorkspacePanel,
                      wxAuiPaneInfo()
                          .Name("InspectorWorkspace")
                          .Caption(_("MVR / GDTF Inspector"))
                          .Center()
                          .Dockable(true)
                          .CaptionVisible(true)
                          .PaneBorder(false)
                          .BestSize(halfWidth, 600)
                          .MinSize(wxSize(640, 400))
                          .CloseButton(true)
                          .MaximizeButton(true)
                          .Hide());

  CreatePositionTool();
  CreateObjectProperties();
  gui::InitializeNativeGuiBackgrounds(*this);

  // Apply all changes to layout
  auiManager->Update();

  if (summaryPanel)
    summaryPanel->RefreshForActiveSceneTable();
  if (riggingPanel)
    riggingPanel->RefreshData();

  // Keyboard shortcuts are routed through MainWindow::OnGlobalCharHook
  // using gui::ShortcutRegistry.
  m_accel = wxAcceleratorTable();
  SetAcceleratorTable(m_accel);

  SetStatusBar(new HighlightStatusBar(this));
  SetStatusBarPane(0);
  GetStatusBar()->SetFieldsCount(3);
  const int statusWidths[] = {-1, 260, 220};
  SetStatusWidths(3, statusWidths);
  SetStatusText(_("Ready"), 0);
  SetStatusText(_("X: -- m  Y: -- m  Z: -- m"), 1);
  SetStatusText(wxString::Format(
                    _("Version %s"),
                    wxString::FromUTF8(
                        perastage::build_info::appVersionDisplay().data())),
                2);

  // Ensure the View menu reflects the actual pane visibility
  UpdateViewMenuChecks();
}

// Restores canonical docking for standard panes.
void MainWindow::ShowHangPositions() {
  if (!auiManager || !sceneNavigatorPanel)
    return;
  auiManager->GetPane("LayerPanel").Show();
  auiManager->Update();
  sceneNavigatorPanel->ShowPositions();
  UpdateViewMenuChecks();
}

void MainWindow::ApplyCanonicalPaneDocking() {
  if (!auiManager)
    return;

  auto dockPane = [this](const char *name, const auto &configure) {
    auto &pane = auiManager->GetPane(name);
    if (pane.IsOk())
      configure(pane);
  };
  dockPane("DataNotebook", [](wxAuiPaneInfo &pane) {
    pane.Left().Layer(0).Row(0).Position(0);
  });
  dockPane("Console", [](wxAuiPaneInfo &pane) {
    pane.Bottom().Layer(1).Row(0).Position(0);
  });
  dockPane("LayerPanel", [](wxAuiPaneInfo &pane) {
    pane.Right().Layer(1).Row(0).Position(0);
  });
  dockPane("PositionTool", [](wxAuiPaneInfo &pane) {
    pane.Right().Layer(1).Row(0).Position(2);
  });
  dockPane("SummaryPanel", [](wxAuiPaneInfo &pane) {
    pane.Right().Layer(1).Row(0).Position(1);
  });
  dockPane("RiggingPanel", [](wxAuiPaneInfo &pane) {
    pane.Bottom().Layer(1).Row(0).Position(1);
  });
  dockPane("LayoutPanel", [](wxAuiPaneInfo &pane) {
    pane.Dock().Left().Layer(0).Row(1).Position(0);
  });
  dockPane("LayoutViewer", [](wxAuiPaneInfo &pane) { pane.Center().Layer(0).Row(0).Position(0); });
  dockPane("LayoutProperties", [this](wxAuiPaneInfo &pane) {
    pane.Dock().Right().Layer(0).Row(1).Position(0).BestSize(FromDIP(wxSize(320, 500)));
  });
  dockPane("3DViewport", [](wxAuiPaneInfo &pane) { pane.Center().Layer(0).Row(0).Position(0); });
  dockPane("2DViewport", [](wxAuiPaneInfo &pane) { pane.Center().Layer(0).Row(0).Position(0); });
  dockPane("InspectorWorkspace", [](wxAuiPaneInfo &pane) { pane.Center().Layer(0).Row(0).Position(0); });
  dockPane("2DRenderOptions", [](wxAuiPaneInfo &pane) {
    pane.Right().Layer(0).Row(0).Position(0);
  });
}

// Keeps primary toolbars visible and repairs legacy offscreen alignment docking.
void MainWindow::EnforceMainToolbarVisibility() {
  if (!auiManager)
    return;
  auto &preferences = guiConfigServices->Preferences();
  auto &alignment = auiManager->GetPane("AlignmentToolbar");
  const bool offscreen = alignment.IsOk() && !alignment.IsFloating() &&
      alignment.dock_direction == wxAUI_DOCK_TOP &&
      (alignment.dock_pos >= GetClientSize().x ||
       (alignment.window && alignment.dock_pos + alignment.window->GetBestSize().x > GetClientSize().x));
  if (!preferences.GetValue("ui_alignment_inline_toolbar") || offscreen) {
    int position = 0;
    for (const auto name : gui::kAlwaysVisibleToolbarPanes) {
      if (name == "AlignmentToolbar") continue;
      const auto &pane = auiManager->GetPane(std::string(name));
      if (pane.IsOk() && pane.window) position += pane.window->GetBestSize().x;
    }
    if (alignment.IsOk() && alignment.window) {
      const bool fits = position + alignment.window->GetBestSize().x <= GetClientSize().x;
      alignment.Top().Row(fits ? 0 : 1).Position(fits ? position : 0);
    }
    auto &config = guiConfigServices->LegacyConfigManager();
    const auto dirty = config.CaptureDirtyState();
    preferences.SetValue("ui_alignment_inline_toolbar","1");
    config.RestoreDirtyState(dirty);
  }
  for (const std::string_view name : gui::kAlwaysVisibleToolbarPanes) {
    auto &pane = auiManager->GetPane(std::string(name));
    if (pane.IsOk()) {
      pane.Show().CloseButton(false);
      if (pane.window)
        pane.BestSize(pane.window->GetBestSize());
    }
  }
}

// Applies a named pane preset while synchronizing mode-specific 2D viewport state transitions.
void MainWindow::ApplyLayoutPreset(const LayoutViewPreset &preset,
                                   const std::optional<std::string> &perspective,
                                   bool layoutMode,
                                   bool persistPerspective, bool commitAui) {
  if (!auiManager)
    return;

  if (!layoutMode)
    ClearLayoutLoadingIndicator();

  SaveObjectPropertiesPane();
  const bool wasLayoutMode = layoutModeActive;
  if (layoutMode && !wasLayoutMode) {
    ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
    if (!standalone2DState)
      standalone2DState = viewer2d::CaptureState(viewport2DPanel, cfg);
  } else if (!layoutMode && wasLayoutMode) {
    SaveLayoutWorkspacePerspective();
    ClearLayoutLoadingIndicator();
    if (standalone2DState) {
      ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
      if (viewport2DPanel) {
        const auto viewState = viewport2DPanel->GetViewState();
        standalone2DState->camera.offsetPixelsX = viewState.offsetPixelsX;
        standalone2DState->camera.offsetPixelsY = viewState.offsetPixelsY;
        standalone2DState->camera.zoom = viewState.zoom;
        standalone2DState->camera.viewportWidth = viewState.viewportWidth;
        standalone2DState->camera.viewportHeight = viewState.viewportHeight;
        standalone2DState->camera.view = static_cast<int>(viewState.view);
      } else {
        standalone2DState->camera = viewer2d::CaptureState(nullptr, cfg).camera;
      }
      if (viewport2DPanel) {
        viewer2d::ApplyState(viewport2DPanel, viewport2DRenderPanel, cfg,
                             *standalone2DState);
      } else {
        viewer2d::ApplyState(nullptr, nullptr, cfg, *standalone2DState);
      }
      SyncLayerVisibilityPanels();
      standalone2DState.reset();
    }
  }

  bool perspectiveLoaded = false;
  if (perspective && !perspective->empty()) {
    const std::string adjustedPerspective =
        ApplyBottomPaneProportionsToPerspective(*perspective);
    perspectiveLoaded = auiManager->LoadPerspective(
        NormalizeAuiPerspective(WithoutObjectPropertiesPane(adjustedPerspective)), false);
    auiManager->GetPane("LayerPanel").Caption(_("Scene Navigator"));
    if (startupSplashInitializationPending && startupMetrics_)
      ++startupMetrics_->auiPerspectiveLoads;
  }
  if (!perspectiveLoaded)
    ApplyCanonicalPaneDocking();

  auto applyPaneState = [this](const std::vector<std::string> &panes,
                               bool show) {
    for (const auto &name : panes) {
      auto &pane = auiManager->GetPane(name);
      if (pane.IsOk())
        pane.Show(show);
    }
  };

  if (perspectiveLoaded) {
    if (preset.name == "3d_layout_view") {
      applyPaneState({"3DViewport"}, true);
      applyPaneState(
          {"2DViewport", "2DRenderOptions", "LayoutPanel", "LayoutViewer",
           "InspectorWorkspace"},
          false);
    } else if (preset.name == "2d_layout_view") {
      applyPaneState({"2DViewport", "2DRenderOptions"}, true);
      applyPaneState(
          {"3DViewport", "LayoutPanel", "LayoutViewer", "InspectorWorkspace"},
          false);
    } else if (preset.name == "layout_mode_view") {
      applyPaneState({"LayoutPanel", "LayoutViewer"}, true);
      applyPaneState({"3DViewport", "2DViewport", "2DRenderOptions",
                      "PositionTool", "InspectorWorkspace"},
                     false);
    } else if (preset.name == "inspector_view") {
      applyPaneState({"InspectorWorkspace", "Console"}, true);
      applyPaneState({"3DViewport", "2DViewport", "2DRenderOptions",
                      "DataNotebook", "LayerPanel", "SummaryPanel", "PositionTool",
                      "RiggingPanel", "LayoutPanel", "LayoutViewer"},
                     false);
    }
  } else {
    applyPaneState(preset.showPanes, true);
    applyPaneState(preset.hidePanes, false);
  }
  SyncDmxPatchWorkspace();
  RestoreLayoutPropertiesVisibility(layoutMode);
  SetObjectPropertiesWorkspace(preset.name == "2d_layout_view" || preset.name == "3d_layout_view");
  InitializePositionToolSidebar(preset.name == "2d_layout_view" ||
                                preset.name == "3d_layout_view");
  EnforceMainToolbarVisibility();

  if (commitAui) {
    auiManager->Update();
    if (startupSplashInitializationPending && startupMetrics_)
      ++startupMetrics_->auiUpdates;
  }

  if (preset.name == "inspector_view")
    ActivateInspectorIfVisible();

  if (layoutModeActive != layoutMode && viewport2DPanel) viewport2DPanel->ClearDimensionGesture();
  layoutModeActive = layoutMode;
  RefreshLayoutProperties();

  if (layoutMode && layoutViewerPanel &&
      IsPaneShown(auiManager, "LayoutViewer")) {
    layoutViewerPanel->RequestFitToViewport();
  }

  if (persistPerspective) {
    ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
    const auto dirty = cfg.CaptureDirtyState();
    cfg.SetValue("layout_view_mode", preset.name);
    if (layoutMode) {
      SaveLayoutWorkspacePerspective();
    } else if (auiManager) {
      cfg.SetValue("layout_perspective",
                   NormalizeAuiPerspective(auiManager->SavePerspective().ToStdString()));
    }
    cfg.RestoreDirtyState(dirty);
  }

  UpdateViewMenuChecks();
}

// Activates the Inspector only after startup loading and while its pane is visible.
void MainWindow::ActivateInspectorIfVisible() {
  if (!startupProjectLoadPending && inspectorWorkspacePanel && auiManager &&
      IsPaneShown(auiManager, "InspectorWorkspace"))
    inspectorWorkspacePanel->Activate();
}

void MainWindow::ApplySavedLayout() {
  if (startupSplashInitializationPending && startupMetrics_)
    ++startupMetrics_->applySavedLayoutCalls;
  // Flow overview: choose which perspective to apply (layout mode/2D/3D) from
  // saved config, ensuring viewports exist before restoring; then re-apply
  // minimum sizes so the saved perspective cannot degrade the UI.
  if (!auiManager)
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const std::string viewMode = cfg.GetValue("layout_view_mode").value_or("");
  std::optional<std::string> perspective = cfg.GetValue("layout_perspective");
  if (viewMode == "layout_mode_view")
    if (auto userLayout = ReadLayoutWorkspacePerspective()) perspective = std::move(userLayout);

  if (perspective && PerspectiveHasDuplicatePaneNames(*perspective)) {
    Logger::Instance().Log(
        "Saved layout perspective contains duplicate pane names; "
        "falling back to default layout.");
    cfg.RemoveKey("layout_perspective");
    cfg.SaveUserConfig();
    perspective.reset();
  }

  const LayoutViewPreset *preset = LayoutViewPresetRegistry::GetPreset(viewMode);
  if (!preset && perspective &&
      (perspective->find("2DViewport") != std::string::npos ||
       perspective->find("2DRenderOptions") != std::string::npos)) {
    // Backward compatibility for configs without layout_view_mode.
    preset = LayoutViewPresetRegistry::GetPreset("2d_layout_view");
  }
  if (!preset)
    preset = LayoutViewPresetRegistry::GetPreset("3d_layout_view");

  startup::PrepareRequiredViewport(
      preset ? preset->name : viewMode,
      perspective ? &*perspective : nullptr,
      [this]() { Ensure2DViewport(false); },
      [this]() { Ensure3DViewport(false); });

  if (startupMetrics_)
    startupMetrics_->finalViewMode = preset ? preset->name : viewMode;

  const bool savedLayoutMode = preset && preset->name == "layout_mode_view";
  bool usedSavedPerspective = false;
  if (preset && perspective) {
    ApplyLayoutPreset(*preset, perspective, savedLayoutMode, false, false);
    usedSavedPerspective = true;
  } else if (preset) {
    ApplyLayoutPreset(*preset, std::nullopt, savedLayoutMode, false, false);
  }

  if (preset && usedSavedPerspective &&
      !IsPerspectiveCompatibleWithPreset(auiManager, *preset)) {
    Logger::Instance().Log(
        "Saved layout perspective is incompatible with preset '" +
        preset->name + "'; falling back to default layout.");
    ApplyLayoutPreset(*preset, std::nullopt, savedLayoutMode, false, false);
    cfg.RemoveKey("layout_perspective");
    cfg.SaveUserConfig();
  }

  // Re-apply hard-coded minimum sizes so they are not overridden by the saved perspective
  auto &dataPane = auiManager->GetPane("DataNotebook");
  if (dataPane.IsOk())
    dataPane.MinSize(wxSize(250, 300));

  auto &view3dPane = auiManager->GetPane("3DViewport");
  if (view3dPane.IsOk())
    view3dPane.MinSize(wxSize(250, 600));

  auto &view2dPane = auiManager->GetPane("2DViewport");
  if (view2dPane.IsOk())
    view2dPane.MinSize(wxSize(250, 600));

  auiManager->Update();
  if (startupSplashInitializationPending && startupMetrics_)
    ++startupMetrics_->auiUpdates;
  SendSizeEvent();
  UpdateViewMenuChecks();
}

std::optional<std::string> MainWindow::ReadLayoutWorkspacePerspective() const {
  auto perspective = guiConfigServices->Preferences().GetValue("ui_layout_mode_perspective");
  if (perspective && PerspectiveHasDuplicatePaneNames(*perspective)) return std::nullopt;
  return perspective;
}

// Applies the Layout Mode preset and avoids persisting transient startup-only perspective changes.
void MainWindow::ApplyLayoutModePerspective(bool resetDocking) {
  if (!auiManager)
    return;

  const auto *preset =
      LayoutViewPresetRegistry::GetPreset("layout_mode_view");
  if (!preset)
    return;

  ApplyLayoutPreset(*preset, resetDocking ? std::nullopt : ReadLayoutWorkspacePerspective(),
                    true, !startupProjectLoadPending);
}

void MainWindow::OnApplyDefaultLayout(wxCommandEvent &WXUNUSED(event)) {
  if (!auiManager)
    return;
  if (layoutModeActive)
    PersistLayout2DViewState();
  Ensure3DViewport();
  const auto *preset =
      LayoutViewPresetRegistry::GetPreset("3d_layout_view");
  if (!preset)
    return;
  ApplyLayoutPreset(*preset, std::nullopt, false, true);
}

void MainWindow::OnApply2DLayout(wxCommandEvent &WXUNUSED(event)) {
  if (!auiManager)
    return;
  if (layoutModeActive)
    PersistLayout2DViewState();
  Ensure2DViewport();
  const auto *preset =
      LayoutViewPresetRegistry::GetPreset("2d_layout_view");
  if (!preset)
    return;
  ApplyLayoutPreset(*preset, std::nullopt, false, true);
}

void MainWindow::OnApplyLayoutModeLayout(wxCommandEvent &WXUNUSED(event)) {
  ApplyLayoutModePerspective(layoutModeActive);
}

// Applies the first-class read-only Inspector workspace preset.
void MainWindow::OnApplyInspectorLayout(wxCommandEvent &WXUNUSED(event)) {
  if (!auiManager)
    return;
  if (layoutModeActive)
    PersistLayout2DViewState();
  const auto *preset = LayoutViewPresetRegistry::GetPreset("inspector_view");
  if (!preset)
    return;
  ApplyLayoutPreset(*preset, std::nullopt, false, true);
}

void MainWindow::OnLayoutViewEdit(wxCommandEvent &WXUNUSED(event)) {
  BeginLayout2DViewEdit();
}

void MainWindow::OnLayoutAdd2DView(wxCommandEvent &WXUNUSED(event)) {
  if (!layoutModeActive || activeLayoutName.empty())
    return;

  Ensure2DViewport();
  if (!viewport2DPanel)
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout)
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  viewer2d::Viewer2DState baseState =
      viewer2d::CaptureState(viewport2DPanel, cfg);
  baseState.layers = {};
  viewer2d::ApplyEditorRenderOptions(baseState, cfg);
  layouts::Layout2DViewFrame frame = BuildDefaultLayout2DFrame(*layout);
  layouts::Layout2DViewDefinition view =
      viewer2d::ToLayoutDefinition(baseState, frame);

  layouts::LayoutManager::Get().UpdateLayout2DView(activeLayoutName, view);

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        break;
      }
    }
  }
}

void MainWindow::OnLayoutAddLegend(wxCommandEvent &WXUNUSED(event)) {
  if (!layoutModeActive || activeLayoutName.empty())
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout)
    return;

  layouts::LayoutLegendDefinition legend;
  legend.frame = BuildDefaultLayoutLegendFrame(*layout);
  if (layoutViewerPanel && layoutViewerPanel->SelectedElementCount() == 1) {
    auto selected = layoutViewerPanel->SelectedElements().front();
    if (selected.kind == layouts::LayoutElementKind::View2D) {
      legend.options.source = layouts::LegendSource::Viewport;
      legend.options.viewport = selected;
    }
  }

  layouts::LayoutManager::Get().UpdateLayoutLegend(activeLayoutName, legend);

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        break;
      }
    }
  }
}

void MainWindow::OnLayoutAddEventTable(wxCommandEvent &WXUNUSED(event)) {
  if (!layoutModeActive || activeLayoutName.empty())
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout)
    return;

  layouts::LayoutEventTableDefinition table;
  table.frame = BuildDefaultLayoutEventTableFrame(*layout);

  layouts::LayoutManager::Get().UpdateLayoutEventTable(activeLayoutName, table);

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        break;
      }
    }
  }
}

void MainWindow::OnLayoutAddText(wxCommandEvent &WXUNUSED(event)) {
  if (!layoutModeActive || activeLayoutName.empty())
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout)
    return;

  layouts::LayoutTextDefinition text;
  text.frame = BuildDefaultLayoutTextFrame(*layout);
  text.text = "Light Plot";
  text.solidBackground = true;
  text.drawFrame = true;

  layouts::LayoutManager::Get().UpdateLayoutText(activeLayoutName, text);

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        break;
      }
    }
  }
}

void MainWindow::OnLayoutAddImage(wxCommandEvent &WXUNUSED(event)) {
  if (!layoutModeActive || activeLayoutName.empty())
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  if (!layout)
    return;

  auto result = PromptForLayoutImage(this, "Selecciona una imagen");
  if (!result)
    return;

  layouts::LayoutImageDefinition image;
  image.frame = BuildDefaultLayoutImageFrame(*layout, result->aspectRatio);
  wxScopedCharBuffer pathBuf = result->path.ToUTF8();
  image.imagePath = pathBuf.data() ? pathBuf.data() : "";
  image.aspectRatio = result->aspectRatio;

  layouts::LayoutManager::Get().UpdateLayoutImage(activeLayoutName, image);

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        break;
      }
    }
  }
}

// Opens the modal 2D view editor and initializes editing state for the selected layout view.
void MainWindow::BeginLayout2DViewEdit() {
  if (!layoutModeActive || activeLayoutName.empty() || layout2DViewEditing)
    return;

  layout2DViewEditingId = 0;
  Ensure2DViewport();
  if (!viewport2DPanel)
    return;

  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }

  const layouts::Layout2DViewDefinition *view = nullptr;
  int selectedViewId = 0;
  if (layoutViewerPanel) {
    if (const auto *editableView = layoutViewerPanel->GetEditableView()) {
      selectedViewId = editableView->id;
    }
  }
  if (layout && selectedViewId > 0) {
    view = FindLayout2DViewById(layout, selectedViewId);
  }
  if (!view && layoutViewerPanel)
    view = layoutViewerPanel->GetEditableView();
  if (!view && layout && !layout->view2dViews.empty())
    view = &layout->view2dViews.front();
  if (!view)
    return;
  layout2DViewEditingId = view->id;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();

  Layout2DViewDialog dialog(this, &cfg, &cfg);
  dialog.SetViewportDefinition(*view);
  layout2DViewEditPanel = dialog.GetViewerPanel();
  layout2DViewEditRenderPanel = dialog.GetRenderPanel();
  if (layout2DViewEditPanel) {
    std::weak_ptr<int> lifetimeToken = cursorStatusCallbackLifetimeToken;
    layout2DViewEditPanel->SetCursorWorldPositionCallback(
        [this, lifetimeToken](
            const std::optional<std::array<float, 3>> &positionMeters,
            bool highlighted) {
          if (lifetimeToken.expired() || !GetStatusBar())
            return;
          if (highlighted)
            UpdateHighlightedWorldPositionInStatusBar(positionMeters);
          else
            UpdateCursorWorldPositionInStatusBar(positionMeters);
        });
  }

  Viewer2DPanel *prevPanel = Viewer2DPanel::Instance();
  Viewer2DRenderPanel *prevRenderPanel = Viewer2DRenderPanel::Instance();
  Viewer2DPanel::SetInstance(layout2DViewEditPanel);
  Viewer2DRenderPanel::SetInstance(layout2DViewEditRenderPanel);

  ScopedPreferenceDraft preferenceDraft(&cfg, [](std::string_view key) {
    return viewer2d::IsViewer2DUserPreferenceConfigKey(key) || key == "view_hidden_fixture_types";
  });
  viewer2d::Viewer2DState state = viewer2d::FromLayoutDefinition(*view);
  viewer2d::ApplyEditorRenderOptions(state, cfg);
  layout2DViewStateGuard = std::make_unique<viewer2d::ScopedViewer2DState>(
      layout2DViewEditPanel, layout2DViewEditRenderPanel, cfg, state,
      viewport2DPanel, viewport2DRenderPanel, true);

  if (view->frame.height > 0 && layout2DViewEditPanel) {
    float aspect =
        static_cast<float>(view->frame.width) / view->frame.height;
    std::optional<wxSize> viewportSize;
    if (view->frame.width > 0) {
      viewportSize = wxSize(view->frame.width, view->frame.height);
    }
    layout2DViewEditPanel->SetLayoutEditOverlay(aspect, viewportSize);
  } else if (layout2DViewEditPanel) {
    layout2DViewEditPanel->SetLayoutEditOverlay(std::nullopt);
  }

  layout2DViewEditing = true;
  UpdateViewMenuChecks();

  int result = dialog.ShowModal();
  if (result == wxID_OK) {
    wxCommandEvent evt;
    OnLayout2DViewOk(evt);
  } else {
    wxCommandEvent evt;
    OnLayout2DViewCancel(evt);
  }

  layout2DViewEditPanel = nullptr;
  layout2DViewEditRenderPanel = nullptr;
  ClearCursorWorldPositionInStatusBar();
  Viewer2DPanel::SetInstance(prevPanel);
  Viewer2DRenderPanel::SetInstance(prevRenderPanel);
}

// Commits edited 2D view state back into the active layout while preserving target view identity and frame.
void MainWindow::OnLayout2DViewOk(wxCommandEvent &WXUNUSED(event)) {
  if (!layout2DViewEditing || !layout2DViewStateGuard)
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  Viewer2DPanel *editPanel =
      layout2DViewEditPanel ? layout2DViewEditPanel : viewport2DPanel;
  auto finishEditingSession = [this, editPanel]() {
    layout2DViewStateGuard.reset();
    layout2DViewEditingId = 0;
    RefreshSummary();
    if (editPanel)
      editPanel->SetLayoutEditOverlay(std::nullopt);
    layout2DViewEditing = false;
    UpdateViewMenuChecks();
  };
  viewer2d::Viewer2DState current =
      viewer2d::CaptureState(editPanel, cfg);
  viewer2d::ApplyEditorRenderOptions(current, cfg);
  const float overlayScale =
      editPanel ? editPanel->GetLayoutEditOverlayScale() : 1.0f;
  if (overlayScale > 0.0f) {
    current.camera.zoom /= overlayScale;
  }

  layouts::Layout2DViewFrame frame{};
  int viewId = layout2DViewEditingId;
  const layouts::Layout2DViewDefinition *editableView = nullptr;
  if (layoutViewerPanel) {
    editableView = layoutViewerPanel->GetEditableView();
  }
  if (viewId <= 0 && editableView) {
    viewId = editableView->id;
  }
  const layouts::LayoutDefinition *layout = nullptr;
  for (const auto &entry : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (entry.name == activeLayoutName) {
      layout = &entry;
      break;
    }
  }
  const layouts::Layout2DViewDefinition *matchedView =
      FindLayout2DViewById(layout, viewId);
  if (!matchedView && editableView && editableView->id > 0) {
    matchedView = editableView;
    if (viewId <= 0)
      viewId = editableView->id;
  }
  if (viewId <= 0 || !matchedView) {
    Logger::Instance().Log(
        "Layout 2D edit commit aborted: target view could not be resolved.");
    if (GetStatusBar()) {
      SetStatusText(_("Layout view update skipped: target view not found."), 0);
    }
    finishEditingSession();
    return;
  }
  frame = matchedView->frame;

  // Ensure the stored viewport matches the layout frame size, not the popup.
  if (frame.width > 0 || frame.height > 0) {
    current.camera.viewportWidth = frame.width;
    current.camera.viewportHeight = frame.height;
  } else {
    current.camera.viewportWidth = 0;
    current.camera.viewportHeight = 0;
  }

  layouts::Layout2DViewDefinition updatedView =
      viewer2d::ToLayoutDefinition(current, frame);
  if (auto *dialog = dynamic_cast<Layout2DViewDialog *>(editPanel ? editPanel->GetParent() : nullptr))
    dialog->ApplyViewportProperties(updatedView);
  updatedView.id = viewId;
  updatedView.zIndex = matchedView->zIndex;
  updatedView.appearance = matchedView->appearance;

  if (!layouts::LayoutManager::Get().UpdateLayout2DView(activeLayoutName,
                                                        updatedView)) {
    Logger::Instance().Log(
        "Layout 2D edit commit failed: UpdateLayout2DView returned false.");
    if (GetStatusBar()) {
      SetStatusText(_("Layout view update failed."), 0);
    }
    finishEditingSession();
    return;
  }

  if (layoutViewerPanel) {
    for (const auto &entry :
         layouts::LayoutManager::Get().GetLayouts().Items()) {
      if (entry.name == activeLayoutName) {
        layoutViewerPanel->SetLayoutDefinition(entry);
        layoutViewerPanel->RefreshEditedViewById(viewId);
        break;
      }
    }
  }

  finishEditingSession();
}

// Cancels 2D view editing and restores the viewer state without applying layout changes.
void MainWindow::OnLayout2DViewCancel(wxCommandEvent &WXUNUSED(event)) {
  if (!layout2DViewEditing || !layout2DViewStateGuard)
    return;

  layout2DViewStateGuard.reset();
  layout2DViewEditingId = 0;
  RefreshSummary();

  Viewer2DPanel *editPanel =
      layout2DViewEditPanel ? layout2DViewEditPanel : viewport2DPanel;
  if (editPanel)
    editPanel->SetLayoutEditOverlay(std::nullopt);

  layout2DViewEditing = false;
  UpdateViewMenuChecks();
}

// Legacy notification hook: modal view changes publish only through OK.
void MainWindow::PersistLayout2DViewState() {}
