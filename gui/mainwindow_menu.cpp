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
#include "recent_files.h"
#include "creation_layer.h"
#include "layer_identity.h"
#include "fixture_patch_workflow.h"
#include "about_dialog.h"
#include "filesystem_path_utils.h"
#include "gdtf_share_download_workflow.h"
#include "scene_navigator_actions.h"
#include "mainwindow.h"
#include "dimension_project.h"
#include "services/window_tasks.h"
#include "mainwindow/controllers/mainwindow_io_controller.h"
#include "mainwindow_menu_builders.h"
#include "mainwindow_menu_text_utils.h"
#include "mainwindow_view_controller.h"
#include "organization/allocate_scene_uuid.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
#include <wx/artprov.h>
#include <wx/choicdlg.h>
#include <wx/choice.h>
#include <wx/datetime.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/html/htmlwin.h>
#include <wx/numdlg.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>
#include <wx/window.h>

#include "addfixturedialog.h"
#include "addsceneobjectdialog.h"
#include "addtrussdialog.h"
#include "configmanager.h"
#include "consolepanel.h"
#include "diagnostics/DiagnosticLogger.h"
#include "diagnostics/DiagnosticPaths.h"
#include "diagnostics/DiagnosticReport.h"
#include "dictionaryeditdialog.h"
#include "fixture.h"
#include "fixture_visual_color.h"
#include "fixturetablepanel.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "guiconfigservices.h"
#include "hoist_weight_distribution.h"
#include "hang_position_dialog.h"
#include "supporttablepanel.h"
#include "layerpanel.h"
#include "layoutpanel.h"
#include "layoutviewerpanel.h"
#include "loader_obj.h"
#include "logger.h"
#include "magnet_snap.h"
#include "viewport_interaction_scope.h"
#include "localization/app_language.h"
#include "user_manual_dialog.h"
#include "preferencesdialog.h"
#include "projectutils.h"
#include "resource_path_utils.h"
#include "runtime_storage.h"
#include "rigging_extra_weight_settings.h"
#include "riggingpanel.h"
#include "scene_grouping.h"
#include "scene_object_primitive_creation.h"
#include "scene_object_primitive_dialogs.h"
#include "sceneobjecttablepanel.h"
#include "selectfixturetypedialog.h"
#include "selection_movement_settings.h"
#include "selectnamedialog.h"
#include "support.h"
#include "tools/fixture_category_assignment_tool.h"
#include "tools/fixture_symbol_generation_tool.h"
#include "truss_creation_source.h"
#include "trussloader.h"
#include "trusstablepanel.h"
#include "ui_feature_flags.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

// Builds and registers the main application toolbars.
void MainWindow::CreateToolBars() {
  const long toolbarStyle = (wxAUI_TB_DEFAULT_STYLE | wxAUI_TB_HORIZONTAL);
  fileToolBar = new wxAuiToolBar(this, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, toolbarStyle);
  fileToolBar->SetToolBitmapSize(wxSize(16, 16));

  const auto loadToolbarIcon = [](const std::string &name,
                                  const wxArtID &fallbackArtId) {
    const std::filesystem::path relativePath =
        std::filesystem::path("icons") / "outline" / (name + ".svg");
    const std::filesystem::path resourceRoot = ProjectUtils::GetResourceRoot();
    const std::filesystem::path svgPath =
        ProjectUtils::ResolveResourcePath(relativePath);
    std::error_code ec;
    const bool exists = !svgPath.empty() && std::filesystem::exists(svgPath, ec);
    if (exists) {
      wxBitmapBundle bundle =
          wxBitmapBundle::FromSVGFile(svgPath.string(), wxSize(16, 16));
      if (bundle.IsOk()) {
        return bundle;
      }
    }
    diagnostics::DiagnosticLogger::Warning(
        "Toolbar icon fallback: name=" + name +
        " relative_path=" + relativePath.generic_string() +
        " resource_root=" + resourceRoot.generic_string() +
        " attempted_path=" + svgPath.generic_string() +
        " exists=" + (exists ? "true" : "false") +
        " svg_load_failed=" + (exists ? "true" : "false"));
    return wxArtProvider::GetBitmapBundle(fallbackArtId, wxART_TOOLBAR,
                                          wxSize(16, 16));
  };
  const auto loadToolbarDisabledIcon = [&](const std::string &name,
                                           const wxArtID &fallbackArtId) {
    auto svgPath = ProjectUtils::ResolveResourcePath(
        std::filesystem::path("icons") / "outline" / (name + "-disabled.svg"));
    if (std::filesystem::exists(svgPath)) {
      wxBitmapBundle bundle =
          wxBitmapBundle::FromSVGFile(svgPath.string(), wxSize(16, 16));
      if (bundle.IsOk())
        return bundle;
    }
    return loadToolbarIcon(name, fallbackArtId);
  };
  const auto addToolWithDisabledIcon =
      [&](wxAuiToolBar *toolbar, int id, const wxString &label,
          const std::string &iconName, const wxArtID &fallbackArtId,
          const wxString &shortHelp, wxItemKind kind = wxITEM_NORMAL) {
        toolbar->AddTool(id, label, loadToolbarIcon(iconName, fallbackArtId),
                         shortHelp, kind);

        wxAuiToolBarItem *toolItem = toolbar->FindTool(id);
        if (toolItem) {
          toolItem->SetDisabledBitmap(
              loadToolbarDisabledIcon(iconName, fallbackArtId)
                  .GetBitmap(wxSize(16, 16)));
        }
      };
  fileToolBar->AddTool(ID_File_New, _("New"),
                       loadToolbarIcon("file", wxART_NEW),
                       _("Create a new project"));
  fileToolBar->AddTool(ID_File_Load, _("Open"),
                       loadToolbarIcon("folder-open", wxART_FILE_OPEN),
                       _("Open an existing project"));
  fileToolBar->AddTool(ID_File_Save, _("Save"),
                       loadToolbarIcon("save", wxART_FILE_SAVE),
                       _("Save the current project"));
  fileToolBar->AddTool(ID_File_SaveAs, _("Save As"),
                       loadToolbarIcon("save-all", wxART_FILE_SAVE),
                       _("Save the current project with a new name"));
  fileToolBar->AddTool(ID_File_ImportMVR, _("Import MVR"),
                       loadToolbarIcon("file-input", wxART_FILE_OPEN),
                       _("Import an MVR file"));
  fileToolBar->AddTool(ID_File_ExportMVR, _("Export MVR"),
                       loadToolbarIcon("file-output", wxART_FILE_SAVE),
                       _("Export the project to MVR"));
  fileToolBar->AddTool(ID_File_PrintMenu, _("Print"),
                       loadToolbarIcon("printer", wxART_PRINT),
                       _("Choose what to print"));
  fileToolBar->Realize();

  auiManager->AddPane(fileToolBar, wxAuiPaneInfo()
                                       .Name("FileToolbar")
                                       .Caption(_("File"))
                                       .ToolbarPane()
                                       .CloseButton(false)
                                       .Top());

  editToolBar = new wxAuiToolBar(this, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, toolbarStyle);
  editToolBar->SetToolBitmapSize(wxSize(16, 16));
  editToolBar->AddTool(ID_Edit_Undo, _("Undo"),
                       loadToolbarIcon("undo-2", wxART_UNDO),
                       _("Undo last action"));
  editToolBar->AddTool(ID_Edit_Redo, _("Redo"),
                       loadToolbarIcon("redo-2", wxART_REDO),
                       _("Redo last undone action"));
  editToolBar->AddSeparator();
  editToolBar->AddTool(ID_Edit_Cut, _("Cut"),
                       loadToolbarIcon("scissors", wxART_CUT),
                       _("Cut selected scene elements"));
  editToolBar->AddTool(ID_Edit_Copy, _("Copy"),
                       loadToolbarIcon("copy", wxART_COPY),
                       _("Copy selected scene elements"));
  editToolBar->AddTool(ID_Edit_Paste, _("Paste"),
                       loadToolbarIcon("clipboard-paste", wxART_PASTE),
                       _("Paste copied scene elements"));
  editToolBar->Realize();
  auiManager->AddPane(editToolBar, wxAuiPaneInfo()
                                       .Name("EditToolbar")
                                       .Caption(_("Edit"))
                                       .ToolbarPane()
                                       .CloseButton(false)
                                       .Top());

  layoutViewsToolBar = new wxAuiToolBar(this, wxID_ANY, wxDefaultPosition,
                                        wxDefaultSize, toolbarStyle);
  layoutViewsToolBar->SetToolBitmapSize(wxSize(16, 16));
  layoutViewsToolBar->AddTool(ID_View_Layout_Default, _("3D Layout View"),
                              loadToolbarIcon("box", wxART_MISSING_IMAGE),
                              _("Switch to 3D Layout View"));
  layoutViewsToolBar->AddTool(
      ID_View_Layout_2D, _("2D Layout View"),
      loadToolbarIcon("panels-right-bottom", wxART_MISSING_IMAGE),
      _("Switch to 2D Layout View"));
  layoutViewsToolBar->AddTool(
      ID_View_Layout_Mode, _("Layout Mode"),
      loadToolbarIcon("square-asterisk", wxART_MISSING_IMAGE),
      _("Switch to Layout Mode View"));
  layoutViewsToolBar->AddTool(ID_View_Layout_Inspector, _("MVR / GDTF Inspector"),
                              loadToolbarIcon("code-xml", wxART_NORMAL_FILE),
                              _("Switch to MVR / GDTF Inspector"));
  layoutViewsToolBar->AddSeparator();
  layoutViewsToolBar->AddTool(
      ID_View_Viewport_Top, _("Top View"),
      loadToolbarIcon("cube-view-top", wxART_MISSING_IMAGE),
      _("Apply top view to active viewport"));
  layoutViewsToolBar->AddTool(
      ID_View_Viewport_Front, _("Front View"),
      loadToolbarIcon("cube-view-front", wxART_MISSING_IMAGE),
      _("Apply front view to active viewport"));
  layoutViewsToolBar->AddTool(
      ID_View_Viewport_Side, _("Side View"),
      loadToolbarIcon("cube-view-side", wxART_MISSING_IMAGE),
      _("Apply side view to active viewport"));
  layoutViewsToolBar->AddSeparator();
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_SelectTool,
                          _("Select Tool"), "mouse-pointer-2",
                          wxART_NORMAL_FILE,
                          _("Switch to standard selection mode"), wxITEM_CHECK);
  addToolWithDisabledIcon(
      layoutViewsToolBar, ID_View_Viewport_MeasureTool, _("Measure Tool"),
      "ruler-dimension-line-center", wxART_MISSING_IMAGE,
      _("Toggle center-to-center measure tool"), wxITEM_CHECK);
  addToolWithDisabledIcon(
      layoutViewsToolBar, ID_View_Viewport_GapMeasureTool, _("Gap Measure Tool"),
      "ruler-dimension-line", wxART_MISSING_IMAGE,
      _("Toggle edge-to-edge gap measure tool"), wxITEM_CHECK);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_DimensionTool,
                          _("Dimension Tool"), "dimension-linear",
                          wxART_MISSING_IMAGE, _("Create a dimension"), wxITEM_NORMAL);
  layoutViewsToolBar->SetToolDropDown(ID_View_Viewport_DimensionTool, true);
  layoutViewsToolBar->Bind(wxEVT_AUITOOLBAR_TOOL_DROPDOWN, [this](wxAuiToolBarEvent &event) {
    if (!event.IsDropDownClicked()) {
      event.Skip();
      return;
    }
    std::unique_ptr<wxMenu> menu(BuildDimensionsMenu());
    layoutViewsToolBar->PopupMenu(menu.get(), event.GetItemRect().GetBottomLeft());
  }, ID_View_Viewport_DimensionTool);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_AxisConstraint,
                          _("Axis Lock"), "move-3d", wxART_MISSING_IMAGE,
                          _("Toggle axis-constrained selection movement"),
                          wxITEM_CHECK);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_LeftDragMove,
                          _("Drag Move"), "move", wxART_MISSING_IMAGE,
                          _("Toggle left-click selection dragging"),
                          wxITEM_CHECK);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_InteractivePatch,
                          _("Patch"), "patch-cable", wxART_MISSING_IMAGE,
                          _("Drag fixtures to the DMX Patch grid to assign primary addresses"), wxITEM_CHECK);
  Bind(wxEVT_TOOL, &MainWindow::OnInteractivePatch, this, ID_View_InteractivePatch);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_LocalAxes,
                          _("Local Axes"), "file-axis-3d",
                          wxART_MISSING_IMAGE,
                          _("Use local axes for viewport transforms"),
                          wxITEM_CHECK);
  addToolWithDisabledIcon(layoutViewsToolBar, ID_View_Viewport_Magnet,
                          _("Magnet"), "magnet", wxART_MISSING_IMAGE,
                          _("Toggle Magnet snapping while dragging"),
                          wxITEM_CHECK);
  addToolWithDisabledIcon(layoutViewsToolBar,
                          ID_View_Viewport_CrossTableActions,
                          _("Cross-table Actions"), "layers",
                          wxART_MISSING_IMAGE,
                          _("Toggle viewport actions across all tables"),
                          wxITEM_CHECK);
  layoutViewsToolBar->ToggleTool(ID_View_Viewport_SelectTool, true);
  layoutViewsToolBar->ToggleTool(ID_View_Viewport_MeasureTool, false);
  layoutViewsToolBar->ToggleTool(ID_View_Viewport_GapMeasureTool, false);
  layoutViewsToolBar->ToggleTool(
      ID_View_Viewport_AxisConstraint,
      GetDefaultGuiConfigServices().Preferences().GetValue(
          selection_movement_settings::kAxisConstrainedMovementConfigKey) !=
          "0");
  layoutViewsToolBar->ToggleTool(
      ID_View_Viewport_LeftDragMove,
      GetDefaultGuiConfigServices().Preferences().GetValue(
          selection_movement_settings::kLeftDragSelectionMovementConfigKey) ==
          "1");
  layoutViewsToolBar->ToggleTool(
      ID_View_Viewport_LocalAxes,
      GetDefaultGuiConfigServices().Preferences().GetValue(
          selection_movement_settings::kLocalTransformSpaceConfigKey) ==
          "1");
  layoutViewsToolBar->ToggleTool(
      ID_View_Viewport_Magnet,
      GetDefaultGuiConfigServices().Preferences().GetValue(
          magnet_snap::kMagnetEnabledConfigKey) == "1");
  layoutViewsToolBar->ToggleTool(
      ID_View_Viewport_CrossTableActions,
      GetDefaultGuiConfigServices().Preferences().GetValue(
          viewport_interaction_scope::kCrossTableActionsConfigKey) == "1");
  layoutViewsToolBar->Realize();
  auiManager->AddPane(layoutViewsToolBar, wxAuiPaneInfo()
                                              .Name("LayoutViewsToolbar")
                                              .Caption(_("Layout Views"))
                                              .ToolbarPane()
                                              .CloseButton(false)
                                              .Top());

  toolsToolBar = new wxAuiToolBar(this, wxID_ANY, wxDefaultPosition,
                                  wxDefaultSize, toolbarStyle);
  toolsToolBar->SetToolBitmapSize(wxSize(16, 16));
  addToolWithDisabledIcon(toolsToolBar, ID_Edit_AddFixture, _("Add Fixture"),
                          "spotlight", wxART_MISSING_IMAGE,
                          _("Insert a new fixture"));
  addToolWithDisabledIcon(toolsToolBar, ID_Edit_AddTruss, _("Add Truss"),
                          "truss", wxART_MISSING_IMAGE,
                          _("Insert a new truss"));
  addToolWithDisabledIcon(toolsToolBar, ID_Edit_AddSceneObject,
                          _("Add Scene Object"), "guitar", wxART_MISSING_IMAGE,
                          _("Insert a new scene object"));
  toolsToolBar->AddSeparator();
  toolsToolBar->AddTool(ID_Tools_DownloadGdtf, _("Download GDTF"),
                        loadToolbarIcon("cloud-download", wxART_MISSING_IMAGE),
                        _("Download GDTF"));
  toolsToolBar->AddTool(ID_Tools_ImportRiderText, _("Create from text"),
                        loadToolbarIcon("notepad-text", wxART_TIP),
                        _("Create from text"));
  toolsToolBar->Realize();
  auiManager->AddPane(toolsToolBar, wxAuiPaneInfo()
                                        .Name("ToolsToolbar")
                                        .Caption(_("Tools"))
                                        .ToolbarPane()
                                        .CloseButton(false)
                                        .Top());

  layoutToolBar = new wxAuiToolBar(this, wxID_ANY, wxDefaultPosition,
                                   wxDefaultSize, toolbarStyle);
  layoutToolBar->SetToolBitmapSize(wxSize(16, 16));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_2DView,
                          _("Add 2D View"), "panel-top-bottom-dashed",
                          wxART_MISSING_IMAGE, _("Add 2D View to Layout"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_Legend, _("Add Legend"),
                          "layout-list", wxART_MISSING_IMAGE,
                          _("Add fixture legend to layout"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_EventTable,
                          _("Add Event Table"), "table", wxART_LIST_VIEW,
                          _("Add event table to layout"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_Text, _("Add Text"),
                          "text-select", wxART_TIP,
                          _("Add text box to layout"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_Image, _("Add Image"),
                          "image-plus", wxART_MISSING_IMAGE,
                          _("Add image to layout"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_ScaleLabel, _("Add Scale Label"),
                          "scale-label", wxART_TIP, _("Add Scale Label"));
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_ScaleBar, _("Add Scale Bar"),
                          "scale-bar", wxART_LIST_VIEW, _("Add Scale Bar"));
  layoutToolBar->AddSeparator();
  addToolWithDisabledIcon(layoutToolBar, ID_View_Layout_SnapGrid,
                          _("Snap to grid"), "grid-3x3", wxART_LIST_VIEW,
                          _("Snap to grid"), wxITEM_CHECK);
  layoutToolBar->Bind(wxEVT_TOOL, [this](wxCommandEvent &event) {
    if (layoutViewerPanel) layoutViewerPanel->SetSnapToGrid(event.IsChecked());
  }, ID_View_Layout_SnapGrid);
  layoutToolBar->Realize();
  auiManager->AddPane(layoutToolBar, wxAuiPaneInfo()
                                         .Name("LayoutToolbar")
                                         .Caption(_("Layout"))
                                         .ToolbarPane()
                                         .CloseButton(false)
                                         .Top());

  CreateAlignmentToolBar();
  UpdateToolBarAvailability();
}

// Builds and assigns the main application menu bar.
void MainWindow::CreateMenuBar() {
  recentFilesMenu = new wxMenu();
  SetMenuBar(BuildMainWindowMenuBar(recentFilesMenu));
  recentFiles = recent_files::Read(guiConfigServices->Preferences().GetValue("ui_recent_files").value_or(""));
  RefreshRecentFiles();
  recentFilesMenu->Bind(wxEVT_MENU, [this](wxCommandEvent &event) {
    if (event.GetId() == wxID_CLEAR) {
      recentFiles.clear();
      SaveRecentFiles();
      return;
    }
    for (size_t i = 0; i < recentFiles.size() && i < recentFilesMenu->GetMenuItemCount(); ++i) {
      if (recentFilesMenu->FindItemByPosition(i)->GetId() != event.GetId()) continue;
      const auto path = recentFiles[i];
      const auto file = wxString::FromUTF8(path);
      if (!wxFileExists(file)) {
        wxMessageBox(wxString::Format(_("File not found: %s"), file), _("Recent Files"), wxOK | wxICON_WARNING, this);
      } else if (wxFileName(file).GetExt().Lower() == "mvr") {
        if (GuardStartupProjectLoadAction(_("opening another project"))) OpenPathFromCommandLine(path);
      } else {
        OpenProjectAtRuntime(path);
      }
      return;
    }
    event.Skip();
  });
}

// Starts a new project after guarding startup and save state.
void MainWindow::OnNew(wxCommandEvent &WXUNUSED(event)) {
  CancelActiveSceneClipboardPlacement();
  if (!GuardStartupProjectLoadAction(_("creating a new project")))
    return;

  if (!ConfirmSaveIfDirty(_("creating a new project"), _("New Project")))
    return;

  ResetProject(true);
}

// Delegates the GDTF Share download command to its GUI workflow owner.
void MainWindow::OnDownloadGdtf(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &configManager =
      GetDefaultGuiConfigServices().LegacyConfigManager();
  const GdtfShareDownloadGuiCallbacks callbacks{
      [this](const wxString &message) {
        if (consolePanel)
          consolePanel->AppendMessage(message);
      },
      [this](const auto &path, const auto &name, const auto &rid) {
        AddFixtureFromGdtfPath(path, {}, nullptr, name, rid);
      }};
  RunGdtfShareDownloadWorkflow(this, configManager, callbacks);
}

// Opens the dictionary editor dialog.
void MainWindow::OnEditDictionaries(wxCommandEvent &WXUNUSED(event)) {
  DictionaryEditDialog dlg(this);
  dlg.ShowModal();
}

// Opens the writable user library folder in the system file browser.
void MainWindow::OnOpenUserLibraryFolder(wxCommandEvent &WXUNUSED(event)) {
  const std::string fixturesPath =
      ProjectUtils::GetWritableLibraryPath("fixtures");
  if (fixturesPath.empty()) {
    wxMessageBox(_("Could not resolve writable user library path."),
                 _("Open user library folder"), wxOK | wxICON_ERROR);
    return;
  }

  const std::filesystem::path libraryRoot =
      PathUtils::PathFromUtf8(fixturesPath).parent_path();
  const std::u8string folderPathUtf8 = libraryRoot.u8string();
  const std::string folderPathBytes(folderPathUtf8.begin(),
                                    folderPathUtf8.end());
  const wxString folderPath = wxString::FromUTF8(folderPathBytes.c_str());
  if (!wxLaunchDefaultApplication(folderPath)) {
    wxMessageBox(_("Could not open the user library folder."),
                 _("Open user library folder"), wxOK | wxICON_ERROR);
  }
}

// Automatically assigns DMX patch values to fixtures.
void MainWindow::OnAutoPatch(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (fixture_patch_workflow::AutoPatch(cfg)) RefreshAfterSceneChange();
}

// Distributes rigging weight totals across selected hoists.
void MainWindow::OnDistributeHoistWeights(wxCommandEvent &WXUNUSED(event)) {
  SyncSceneData();
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto &scene = cfg.GetScene();

  using namespace perastage::organization;
  const auto epoch = cfg.GetSceneEpoch();
  const auto revision = cfg.GetRenderRevision();
  const PositionIndex positions(scene);
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto resolvedExtra = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto totals = HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(
      scene, resolvedExtra.kilograms, resolvedExtra.blocked);
  std::set<PositionKey> candidates;
  bool excluded = false;
  for (const auto &[uuid, support] : scene.supports) {
    if (support.loadSource == "Manual")
      continue;
    const auto key = positions.For(support);
    if (totals.contains(key))
      candidates.insert(key);
    else
      excluded = true;
  }
  if (excluded)
    wxMessageBox(_("Some positions have ambiguous or missing references or extra weight. Their automatic loads were left unchanged."),
                 _("Distribute hoist weights"), wxOK | wxICON_WARNING, this);
  if (cfg.GetSceneEpoch() != epoch || cfg.GetRenderRevision() != revision)
    return;
  if (candidates.empty()) {
    wxMessageBox(_("No hoists available for weight distribution."),
                 _("Distribute hoist weights"), wxOK | wxICON_INFORMATION, this);
    return;
  }
  const std::vector<PositionKey> keys(candidates.begin(), candidates.end());
  wxArrayString choices;
  choices.Add(_("All positions"));
  for (const auto &key : keys)
    choices.Add(gui::organization::PositionLabel(positions, key));

  wxSingleChoiceDialog dialog(
      this, _("Select hang position(s) to distribute hoist weights."),
      _("Distribute hoist weights"), choices);
  dialog.SetSelection(0);
  if (dialog.ShowModal() != wxID_OK || cfg.GetSceneEpoch() != epoch ||
      cfg.GetRenderRevision() != revision)
    return;
  const int selected = dialog.GetSelection();
  if (selected == wxNOT_FOUND)
    return;

  using namespace perastage::scene_identity;
  std::vector<std::string> supportUuids;
  std::vector<ObjectReference> targets;
  for (const auto &[uuid, support] : scene.supports) {
    const auto key = positions.For(support);
    const auto total = totals.find(key);
    if (support.loadSource != "Manual" && total != totals.end() && total->second > 0.0f &&
        (selected == 0 || key == keys[selected - 1])) {
      supportUuids.push_back(uuid);
      targets.push_back({ObjectKind::Support, uuid});
    }
  }
  if (targets.empty() || !gui::organization::CheckTargetsEditable(*this, cfg, targets, false))
    return;
  cfg.PushUndoState("distribute hoist weights");
  HoistWeightDistribution::ApplyForImportedSupports(scene, supportUuids, totals);
  RefreshAfterSceneChange();
}

// Auto-assigns layer and fixture colors based on scene state.
void MainWindow::OnAutoColor(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto &scene = cfg.GetScene();
  std::mt19937 rng(std::random_device{}());
  std::uniform_int_distribution<int> dist(0, 255);
  auto randHex = [&]() {
    return wxString::Format("#%02X%02X%02X", dist(rng), dist(rng), dist(rng))
        .ToStdString();
  };
  auto isWhiteColor = [](const std::string &color) {
    if (color.empty())
      return false;
    std::string normalized = color;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    if (normalized.rfind('#', 0) == 0)
      normalized.erase(0, 1);
    return normalized == "fff" || normalized == "ffffff" ||
           normalized == "white";
  };
  const std::string trussColor = "#D3D3D3";

  std::vector<std::pair<std::string, std::string>> layerColors;
  const auto layerNames = cfg.GetLayerNames();
  for (const auto &name : layerNames) {
    auto current = cfg.GetLayerColor(name);
    if (!current || current->empty()) {
      std::string lower = name;
      std::transform(lower.begin(), lower.end(), lower.begin(),
                     [](unsigned char c) { return std::tolower(c); });
      std::string c = lower.rfind("truss", 0) == 0 ? trussColor : randHex();
      layerColors.emplace_back(name, std::move(c));
    }
  }

  const auto selectedFixtureIds = cfg.GetSelectedFixtures();
  const bool hasFixtureSelection = !selectedFixtureIds.empty();
  std::set<std::string> selectedFixtureSet(selectedFixtureIds.begin(),
                                           selectedFixtureIds.end());

  std::map<std::string, std::string> fixtureGroupColors;
  std::vector<std::pair<std::string, std::string>> fixtureColors;
  const auto chooseColor = [&](const Fixture &fixture) {
    if (hasFixtureSelection) {
      const auto color = GdtfDictionary::GetDefaultVisualColorForFixture(
          fixture.typeName, fixture.gdtfSpec, fixture.gdtfMode);
      return color ? *color : randHex();
    }
    return fixture.visualColorHex.empty() || isWhiteColor(fixture.visualColorHex)
               ? randHex() : fixture.visualColorHex;
  };
  using namespace perastage::scene_identity;
  std::vector<ObjectReference> targets;
  for (const auto &[uuid, fixture] : scene.fixtures) {
    if (hasFixtureSelection && !selectedFixtureSet.contains(uuid))
      continue;
    auto [color, inserted] = fixtureGroupColors.try_emplace(BuildFixtureVisualColorGroupKey(fixture));
    if (inserted)
      color->second = chooseColor(fixture);
    if (fixture.visualColorHex != color->second) {
      fixtureColors.emplace_back(uuid, color->second);
      targets.push_back({ObjectKind::Fixture, uuid});
    }
  }
  if ((layerColors.empty() && fixtureColors.empty()) ||
      !gui::organization::CheckTargetsEditable(*this, cfg, targets, false))
    return;
  for (const auto &[name, color] : layerColors) {
    if (!gui::organization::CheckScopeEditable(*this, cfg,
            {perastage::scene_access::OrganizationKind::Layer,
             layerdomain::ResolveLayerReference(scene, name)}))
      return;
  }
  cfg.PushUndoState("auto color");
  for (const auto &[name, color] : layerColors) {
    cfg.SetLayerColor(name, color);
    if (Viewer3DPanel::Instance())
      Viewer3DPanel::Instance()->SetLayerColor(name, color);
  }
  for (auto &[uuid, color] : fixtureColors)
    scene.fixtures.at(uuid).visualColorHex = std::move(color);

  if (layerPanel)
    layerPanel->ReloadLayers();
  RefreshAfterSceneChange();
}

// Runs the fixture symbol generation tool when the feature is enabled.
void MainWindow::OnGenerateFixtureSymbols(wxCommandEvent &WXUNUSED(event)) {
  if (!ui::IsFeatureEnabled(ui::FeatureFlag::GenerateFixtureSymbols))
    return;

  tools::RunFixtureSymbolGeneration(*this);
}

// Runs automatic category assignment for selected fixtures when enabled.
void MainWindow::OnAssignSelectedFixtureCategory(
    wxCommandEvent &WXUNUSED(event)) {
  if (!ui::IsFeatureEnabled(ui::FeatureFlag::AssignSelectedFixtureCategory)) {
    return;
  }

  tools::RunFixtureCategoryAssignment(*this);
}

// Initiates window closing through the standard close flow.
void MainWindow::OnClose(wxCommandEvent &event) {
  // Allow the close event to be vetoed when the user chooses Cancel
  Close(false);
}

// Persists state, stops live workers, and detaches IO callbacks before
// destroying the main window. Finalizes shutdown by saving state and stopping
// runtime services.
void MainWindow::OnCloseWindow(wxCloseEvent &event) {
  diagnostics::DiagnosticLogger::Info("Application close requested; viewport work paused.");
  LockViewportInteraction();
  if (windowTasks) windowTasks->Suspend();
  CancelActiveSceneClipboardPlacement();
  if (!ConfirmSaveIfDirty(_("exiting"), _("Exit"))) {
    UnlockViewportInteraction();
    if (windowTasks) windowTasks->Resume();
    diagnostics::DiagnosticLogger::Info("Application close cancelled; viewport work resumed.");
    event.Veto();
    return;
  }

  diagnostics::DiagnosticLogger::Info("Application close confirmed.");
  StopBackgroundTasks();
  SaveUserConfigWithViewport2DState();
  userConfigPersistedOnClose = true;
  InvalidateSceneClipboard();
  NotifyFixtureSymbolProjectReplaced(false);

  if (viewportPanel)
    viewportPanel->StopRefreshThread();
  viewportPanel = nullptr;
  ioController.reset();

  Destroy();
}

// Toggles visibility of the console panel.
void MainWindow::OnToggleConsole(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleConsole(event);
}

// Toggles visibility of the fixtures panel.
void MainWindow::OnToggleFixtures(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleFixtures(event);
}

// Toggles visibility of the 3D viewport panel.
void MainWindow::OnToggleViewport(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleViewport(event);
}

// Toggles visibility of the 2D viewport panel.
void MainWindow::OnToggleViewport2D(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleViewport2D(event);
}

// Toggles visibility of the 2D render options panel.
void MainWindow::OnToggleRender2D(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleRender2D(event);
}

// Toggles visibility of the layers panel.
void MainWindow::OnToggleLayers(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleLayers(event);
}

// Toggles visibility of the layouts panel.
void MainWindow::OnToggleLayouts(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleLayouts(event);
}

// Toggles visibility of the summary panel.
void MainWindow::OnToggleSummary(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleSummary(event);
}

// Toggles visibility of the rigging panel.
void MainWindow::OnToggleRigging(wxCommandEvent &event) {
  if (viewController)
    viewController->OnToggleRigging(event);
}

// Displays the help dialog from the packaged markdown documentation.
void MainWindow::OnShowHelp(wxCommandEvent &WXUNUSED(event)) {
  auto &services = guiConfigServices ? *guiConfigServices : GetDefaultGuiConfigServices();
  const std::string language = services.Preferences()
      .GetValue(localization::kUiLanguageConfigKey).value_or("en");
  UserManualDialog dialog(this, ProjectUtils::ResolveResourcePath("help"), language);
  dialog.ShowModal();
}

// Opens the public Perastage documentation website in the default browser.
void MainWindow::OnOpenOnlineDocumentation(wxCommandEvent &WXUNUSED(event)) {
  wxLaunchDefaultBrowser(wxString::FromUTF8(user_manual::kOnlineDocumentation));
}

// Opens the local diagnostics folder in the system file explorer.
void MainWindow::OnOpenLogsFolder(wxCommandEvent &WXUNUSED(event)) {
  std::string error;
  const std::filesystem::path logsDirectory =
      diagnostics::DiagnosticPaths::LogsDirectory();
  if (!diagnostics::DiagnosticPaths::EnsureDirectory(logsDirectory, &error)) {
    diagnostics::DiagnosticLogger::Error("Unable to open logs folder: " +
                                         error);
    wxMessageBox(wxString::Format(_("Could not create the logs folder.\n\n%s"),
                                  wxString::FromUTF8(error)),
                 _("Perastage Diagnostics"), wxOK | wxICON_ERROR, this);
    return;
  }

  diagnostics::DiagnosticLogger::Info("Open logs folder requested.");
  const wxString quotedPath =
      "\"" + wxString::FromUTF8(logsDirectory.string()) + "\"";
#if defined(__WXMSW__)
  const wxString command = "explorer " + quotedPath;
#elif defined(__WXOSX__)
  const wxString command = "open " + quotedPath;
#else
  const wxString command = "xdg-open " + quotedPath;
#endif
  const bool launched = wxExecute(command, wxEXEC_ASYNC) != 0;
  if (!launched) {
    wxMessageBox(wxString::Format(_("Could not open the logs folder.\n\n%s"),
                                  wxString::FromUTF8(logsDirectory.string())),
                 _("Perastage Diagnostics"),
                 wxOK | wxICON_WARNING, this);
  }
}

// Exports a local text diagnostic report for manual sharing.
void MainWindow::OnExportDiagnosticReport(wxCommandEvent &WXUNUSED(event)) {
  diagnostics::DiagnosticLogger::Info("Diagnostic report export requested.");
  std::filesystem::path reportPath;
  std::string error;
  if (!diagnostics::DiagnosticReport::ExportToFile(&reportPath, &error)) {
    diagnostics::DiagnosticLogger::Error("Diagnostic report export failed: " +
                                         error);
    wxMessageBox(wxString::Format(
                     _("Could not export the diagnostic report.\n\n%s"),
                     wxString::FromUTF8(error)),
                 _("Perastage Diagnostics"),
                 wxOK | wxICON_ERROR, this);
    return;
  }

  diagnostics::DiagnosticLogger::Info("Diagnostic report exported.");
  wxMessageBox(wxString::Format(
                   _("Diagnostic report exported successfully.\n\n%s"),
                   wxString::FromUTF8(reportPath.string())),
               _("Perastage Diagnostics"), wxOK | wxICON_INFORMATION, this);
}

// Displays the application About dialog.
void MainWindow::OnShowAbout(wxCommandEvent &WXUNUSED(event)) {
  gui::ShowAboutDialog(this);
}

// Switches the notebook to the fixtures tab.
void MainWindow::OnSelectFixtures(wxCommandEvent &WXUNUSED(event)) {
  if (notebook)
    notebook->SetSelection(0);
}

// Switches the notebook to the trusses tab.
void MainWindow::OnSelectTrusses(wxCommandEvent &WXUNUSED(event)) {
  if (notebook)
    notebook->SetSelection(1);
}

// Switches the notebook to the supports tab.
void MainWindow::OnSelectSupports(wxCommandEvent &WXUNUSED(event)) {
  if (notebook)
    notebook->SetSelection(2);
}

// Switches the notebook to the scene objects tab.
void MainWindow::OnSelectObjects(wxCommandEvent &WXUNUSED(event)) {
  if (notebook)
    notebook->SetSelection(3);
}

// Opens the preferences dialog.
void MainWindow::OnPreferences(wxCommandEvent &WXUNUSED(event)) {
  PreferencesDialog dlg(this);
  dlg.ShowModal();
}

// Undoes the last action and refreshes dependent UI panels.
void MainWindow::OnUndo(wxCommandEvent &WXUNUSED(event)) {
  const bool placementUndoHandled =
      (viewport2DPanel && viewport2DPanel->UndoContinuousPlacement()) ||
      (viewportPanel && viewportPanel->UndoContinuousPlacement());
  if (placementUndoHandled) {
    if (consolePanel)
      consolePanel->AppendMessage("Undo continuous placement");
    RefreshSummary();
    return;
  }

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (!cfg.CanUndo())
    return;
  std::string action = cfg.Undo();
  NotifySceneVisualContentChanged();
  if (consolePanel)
    consolePanel->AppendMessage(action.empty() ? "Undo" : "Undo " + action);
  if (fixturePanel) {
    fixturePanel->ReloadData();
    fixturePanel->SelectByUuid(cfg.GetSelectedFixtures(), false);
  }
  if (trussPanel) {
    trussPanel->ReloadData();
    trussPanel->SelectByUuid(cfg.GetSelectedTrusses(), false);
  }
  if (supportPanel) {
    supportPanel->ReloadData();
    supportPanel->SelectByUuid(cfg.GetSelectedSupports(), false);
  }
  if (sceneObjPanel) {
    sceneObjPanel->ReloadData();
    sceneObjPanel->SelectByUuid(cfg.GetSelectedSceneObjects(), false);
  }
  if (layoutPanel)
    layoutPanel->ReloadLayouts();
  if (!activeLayoutName.empty())
    ActivateLayoutView(activeLayoutName);
  if (viewport2DPanel) {
    viewport2DPanel->UpdateScene();
    viewport2DPanel->Refresh();
  }
  if (viewportPanel) {
    std::vector<std::string> mergedSelection;
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedFixtures().begin(),
                           cfg.GetSelectedFixtures().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedTrusses().begin(),
                           cfg.GetSelectedTrusses().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedSupports().begin(),
                           cfg.GetSelectedSupports().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedSceneObjects().begin(),
                           cfg.GetSelectedSceneObjects().end());
    viewportPanel->UpdateScene();
    mergedSelection.insert(mergedSelection.end(), cfg.GetSelectedGroupObjects().begin(),
                           cfg.GetSelectedGroupObjects().end());
    viewportPanel->SetSelectedFixtures(mergedSelection);
    viewportPanel->Refresh();
  }
  RefreshSummary();
}

// Redoes the last undone action and refreshes dependent UI panels.
void MainWindow::OnRedo(wxCommandEvent &WXUNUSED(event)) {
  if ((viewport2DPanel && viewport2DPanel->IsContinuousPlacementActive()) ||
      (viewportPanel && viewportPanel->IsContinuousPlacementActive())) {
    return;
  }

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (!cfg.CanRedo())
    return;
  std::string action = cfg.Redo();
  NotifySceneVisualContentChanged();
  if (consolePanel)
    consolePanel->AppendMessage(action.empty() ? "Redo" : "Redo " + action);
  if (fixturePanel) {
    fixturePanel->ReloadData();
    fixturePanel->SelectByUuid(cfg.GetSelectedFixtures(), false);
  }
  if (trussPanel) {
    trussPanel->ReloadData();
    trussPanel->SelectByUuid(cfg.GetSelectedTrusses(), false);
  }
  if (supportPanel) {
    supportPanel->ReloadData();
    supportPanel->SelectByUuid(cfg.GetSelectedSupports(), false);
  }
  if (sceneObjPanel) {
    sceneObjPanel->ReloadData();
    sceneObjPanel->SelectByUuid(cfg.GetSelectedSceneObjects(), false);
  }
  if (layoutPanel)
    layoutPanel->ReloadLayouts();
  if (!activeLayoutName.empty())
    ActivateLayoutView(activeLayoutName);
  if (viewport2DPanel) {
    viewport2DPanel->UpdateScene();
    viewport2DPanel->Refresh();
  }
  if (viewportPanel) {
    std::vector<std::string> mergedSelection;
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedFixtures().begin(),
                           cfg.GetSelectedFixtures().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedTrusses().begin(),
                           cfg.GetSelectedTrusses().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedSupports().begin(),
                           cfg.GetSelectedSupports().end());
    mergedSelection.insert(mergedSelection.end(),
                           cfg.GetSelectedSceneObjects().begin(),
                           cfg.GetSelectedSceneObjects().end());
    viewportPanel->UpdateScene();
    mergedSelection.insert(mergedSelection.end(), cfg.GetSelectedGroupObjects().begin(),
                           cfg.GetSelectedGroupObjects().end());
    viewportPanel->SetSelectedFixtures(mergedSelection);
    viewportPanel->Refresh();
  }
  RefreshSummary();
}

// Adds fixtures to the scene from existing types or a selected GDTF file.
void MainWindow::OnAddFixture(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto &scene = cfg.GetScene();

  std::string gdtfPath;

  if (!scene.fixtures.empty()) {
    std::map<std::string, std::string> typeToSpec;
    for (const auto &[uuid, f] : scene.fixtures)
      if (!f.typeName.empty() && !f.gdtfSpec.empty())
        typeToSpec.try_emplace(f.typeName, f.gdtfSpec);
    std::vector<std::string> types;
    types.reserve(typeToSpec.size());
    for (const auto &[name, spec] : typeToSpec)
      types.push_back(name);

    SelectFixtureTypeDialog chooseDlg(this, types);
    int dlgRes = chooseDlg.ShowModal();
    if (dlgRes == wxID_CANCEL)
      return;
    if (dlgRes == wxID_OPEN) {
      wxString fixDir =
          wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("fixtures"));
      wxFileDialog fdlg(this, _("Select GDTF file"), fixDir, wxEmptyString,
                        "*.gdtf", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if (fdlg.ShowModal() != wxID_OK)
        return;
      AddFixtureFromGdtfPath(WxToUtf8(fdlg.GetPath()));
      return;
    } else {
      int sel = chooseDlg.GetSelection();
      if (sel < 0 || sel >= static_cast<int>(types.size()))
        return;
      std::string defaultName = types[sel];
      std::string spec = typeToSpec[defaultName];
      namespace fs = std::filesystem;
      if (fs::path(spec).is_absolute())
        gdtfPath = spec;
      else
        gdtfPath = (fs::path(scene.basePath) / spec).string();
      AddFixtureFromGdtfPath(gdtfPath, defaultName);
      return;
    }
  } else {
    wxString fixDir =
        wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("fixtures"));
    wxFileDialog fdlg(this, _("Select GDTF file"), fixDir, wxEmptyString, "*.gdtf",
                      wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() != wxID_OK)
      return;
    AddFixtureFromGdtfPath(WxToUtf8(fdlg.GetPath()));
    return;
  }
}

// Adds one or more trusses to the scene from a selected truss definition.
void MainWindow::OnAddTruss(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto &scene = cfg.GetScene();

  std::string path;
  std::string defaultName;

  if (!scene.trusses.empty()) {
    const std::vector<gui::TrussCreationSource> trussSources =
        gui::CollectTrussCreationSources(scene.trusses, scene.basePath);
    std::vector<std::string> names;
    names.reserve(trussSources.size());
    for (const gui::TrussCreationSource &source : trussSources)
      names.push_back(source.displayName);

    SelectNameDialog chooseDlg(this, names, "Select Truss", "Choose a truss:");
    int dlgRes = chooseDlg.ShowModal();
    if (dlgRes == wxID_CANCEL)
      return;
    if (dlgRes == wxID_OPEN) {
      wxString trussDir =
          wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("trusses"));
      wxFileDialog fdlg(
          this, _("Select Truss file"), trussDir, wxEmptyString,
          wxString::FromUTF8(GetTrussDefinitionFileDialogWildcard()),
          wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if (fdlg.ShowModal() != wxID_OK)
        return;
      wxFileName fn(fdlg.GetPath());
      defaultName = WxToUtf8(fn.GetName());
      path = WxToUtf8(fdlg.GetPath());
    } else {
      int sel = chooseDlg.GetSelection();
      if (sel < 0 || sel >= static_cast<int>(names.size()))
        return;
      defaultName = trussSources[sel].displayName;
      path = trussSources[sel].definitionPath;
    }
  } else {
    wxString trussDir =
        wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("trusses"));
    wxFileDialog fdlg(
        this, _("Select Truss file"), trussDir, wxEmptyString,
        wxString::FromUTF8(GetTrussDefinitionFileDialogWildcard()),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() != wxID_OK)
      return;
    wxFileName fn(fdlg.GetPath());
    defaultName = WxToUtf8(fn.GetName());
    path = WxToUtf8(fdlg.GetPath());
  }

  Truss baseTruss;
  namespace fs = std::filesystem;
  fs::path selectedTrussPath = PathUtils::PathFromUtf8(path);
  std::string selectedExtension = selectedTrussPath.extension().string();
  std::transform(selectedExtension.begin(), selectedExtension.end(),
                 selectedExtension.begin(), [](unsigned char c) {
                   return static_cast<char>(std::tolower(c));
                 });
  Logger::Instance().Log(Logger::Level::Info,
                         "Add truss: selected extension='" + selectedExtension +
                             "' path='" + path + "'.");
  if (!LoadTrussDefinition(path, baseTruss)) {
    Logger::Instance().Log(Logger::Level::Warn,
                           "Add truss validation failed: extension='" +
                               selectedExtension + "' path='" + path + "'.");
    wxMessageBox(_("Unsupported or unreadable truss file. Supported formats are "
                 "GDTF, GTruss, GLB, and 3DS."),
                 _("Error"), wxOK | wxICON_ERROR);
    return;
  }
  if (!baseTruss.name.empty())
    defaultName = baseTruss.name;

  AddTrussDialog addDialog(this);
  if (addDialog.ShowModal() != wxID_OK)
    return;
  const AddTrussRequest addRequest = addDialog.GetRequest();
  const bool continuousPlacement = addRequest.continuousPlacement;
  const long qty = continuousPlacement ? 1 : addRequest.quantity;
  if (qty <= 0)
    return;

  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer, cfg.GetCurrentLayer()}))
    return;
  cfg.CancelScenePreview();
  if (!continuousPlacement ||
      ((!viewport2DPanel || !viewport2DPanel->IsShownOnScreen()) &&
       (!viewportPanel || !viewportPanel->IsShownOnScreen())))
    cfg.PushUndoState("add truss");
  const std::string base = scene.basePath;
  baseTruss.symbolFile = gui::MakeSceneRelativeResourcePathOrOriginal(
      base, baseTruss.symbolFile, "Add truss symbol path");
  if (!baseTruss.modelFile.empty()) {
    baseTruss.modelFile = gui::MakeSceneRelativeResourcePathOrOriginal(
        base, baseTruss.modelFile, "Add truss model path");
  }

  std::string layerName = cfg.GetCurrentLayer();

  std::vector<std::string> addedTrussUuids;
  addedTrussUuids.reserve(static_cast<size_t>(qty));
  const float trussSpacingMm =
      baseTruss.lengthMm > 0.0f ? baseTruss.lengthMm : 0.0f;
  for (long i = 0; i < qty; ++i) {
    Truss t = baseTruss;
    t.uuid = perastage::organization::AllocateSceneUuid(scene);
    if (t.uuid.empty())
      break;
    if (qty > 1)
      t.name = defaultName + " " + std::to_string(i + 1);
    else
      t.name = defaultName;
    layerdomain::AssignLayer(scene, t, layerName);
    t.parentGroupUuid.clear();
    t.hasLocalTransform = false;
    t.transform.o = {addRequest.insertionPointMm[0] + trussSpacingMm * i,
                     addRequest.insertionPointMm[1],
                     addRequest.insertionPointMm[2]};
    t.localTransform = t.transform;
    scene.trusses[t.uuid] = t;
    addedTrussUuids.push_back(t.uuid);
  }

  if (addRequest.createGroup && addedTrussUuids.size() > 1) {
    scene_grouping::ObjectSelection selection;
    selection.trusses = addedTrussUuids;
    scene_grouping::GroupSelection(scene, selection);
  }

  if (trussPanel)
    trussPanel->ReloadData();
  const bool updateSceneRequested = viewportPanel != nullptr;
  Logger::Instance().Log(
      Logger::Level::Info,
      "Add truss complete: extension='" + selectedExtension +
          "' parsingSucceeded=true symbolFile='" + baseTruss.symbolFile +
          "' dimensionsMm=" + std::to_string(baseTruss.lengthMm) + "x" +
          std::to_string(baseTruss.widthMm) + "x" +
          std::to_string(baseTruss.heightMm) + " updateSceneRequested=" +
          (updateSceneRequested ? std::string("true") : std::string("false")) +
          ".");
  if (viewportPanel) {
    viewportPanel->UpdateScene();
    viewportPanel->Refresh();
  }
  if (viewport2DPanel) {
    viewport2DPanel->UpdateScene();
    viewport2DPanel->Refresh();
  }
  if (continuousPlacement && !addedTrussUuids.empty()) {
    if (viewport2DPanel && viewport2DPanel->IsShownOnScreen()) {
      viewport2DPanel->BeginContinuousPlacement(ContinuousPlacementType::Truss,
                                                addedTrussUuids.front());
    } else if (viewportPanel && viewportPanel->IsShownOnScreen()) {
      viewportPanel->BeginContinuousPlacement(ContinuousPlacementType::Truss,
                                              addedTrussUuids.front());
    }
  }
  RefreshSummary();
}

// Converts imported OBJ files into GLB assets so MVR exports always reference
// official GLB resources.
std::string
NormalizeImportedObjectModelPathToGlb(const std::string &selectedPath,
                                      const std::string &sceneBasePath,
                                      std::string &consoleError,
                                      runtime_storage::SceneResourceLeasePtr *outLease = nullptr) {
  namespace fs = std::filesystem;
  fs::path sourcePath = PathUtils::PathFromUtf8(selectedPath);
  std::string ext = sourcePath.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  if (ext != ".obj")
    return selectedPath;

  std::error_code ec;
  runtime_storage::TemporaryWorkspace importWorkspace("obj-import");
  const fs::path importTempDir = importWorkspace.Path();
  if (!importWorkspace.IsValid()) {
    consoleError =
        "Failed preparing temporary directory for OBJ import conversion";
    return selectedPath;
  }

  const std::string uniqueSuffix = std::to_string(static_cast<long long>(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  const std::string targetName =
      sourcePath.stem().string() + "_" + uniqueSuffix + ".glb";
  const fs::path targetPath = importTempDir / targetName;

  std::string conversionError;
  if (!ConvertObjFileToGlb(sourcePath.string(), targetPath.string(),
                           &conversionError)) {
    consoleError = "Failed converting OBJ to GLB: " + conversionError;
    return selectedPath;
  }

  if (!sceneBasePath.empty()) {
    const fs::path absTarget = fs::weakly_canonical(targetPath, ec);
    const fs::path absBase =
        fs::weakly_canonical(PathUtils::PathFromUtf8(sceneBasePath), ec);
    if (!ec && !absTarget.empty() && !absBase.empty() &&
        absTarget.string().rfind(absBase.string(), 0) == 0) {
      return fs::relative(absTarget, absBase, ec).string();
    }
  }

  if (outLease)
    *outLease = importWorkspace.TransferToSceneLease();
  return targetPath.string();
}

// Adds one or more scene objects to the scene from a selected model file.
void MainWindow::OnAddSceneObject(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto &scene = cfg.GetScene();
  const auto epoch = cfg.GetSceneEpoch();

  std::string path;
  std::string defaultName;
  std::string templateUuid;

  if (!scene.sceneObjects.empty()) {
    std::map<std::string, std::string> nameToObject;
    for (const auto &[uuid, o] : scene.sceneObjects)
      if (!o.name.empty() && !o.GetPrimaryModel().empty())
        nameToObject.try_emplace(o.name, uuid);
    std::vector<std::string> names;
    names.reserve(nameToObject.size());
    for (const auto &[n, _] : nameToObject)
      names.push_back(n);

    SelectNameDialog chooseDlg(this, names, "Select Scene Object",
                               "Choose an object:");
    int dlgRes = chooseDlg.ShowModal();
    if (dlgRes == wxID_CANCEL)
      return;
    if (dlgRes == wxID_OPEN) {
      wxString objDir = wxString::FromUTF8(
          ProjectUtils::GetWritableLibraryPath("scene_objects"));
      wxFileDialog fdlg(this, _("Select Object file"), objDir, wxEmptyString,
                        "3D Models (*.3ds;*.glb;*.obj)|*.3ds;*.glb;*.obj",
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if (fdlg.ShowModal() != wxID_OK)
        return;
      wxFileName fn(fdlg.GetPath());
      defaultName = WxToUtf8(fn.GetName());
      path = WxToUtf8(fdlg.GetPath());
    } else {
      int sel = chooseDlg.GetSelection();
      if (sel < 0 || sel >= static_cast<int>(names.size()))
        return;
      defaultName = names[sel];
      auto objectIt = nameToObject.find(defaultName);
      if (objectIt == nameToObject.end())
        return;
      templateUuid = objectIt->second;
    }
  } else {
    wxString objDir = wxString::FromUTF8(
        ProjectUtils::GetWritableLibraryPath("scene_objects"));
    wxFileDialog fdlg(this, _("Select Object file"), objDir, wxEmptyString,
                      "3D Models (*.3ds;*.glb;*.obj)|*.3ds;*.glb;*.obj",
                      wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() != wxID_OK)
      return;
    wxFileName fn(fdlg.GetPath());
    defaultName = WxToUtf8(fn.GetName());
    path = WxToUtf8(fdlg.GetPath());
  }

  AddSceneObjectDialog addDialog(this);
  if (addDialog.ShowModal() != wxID_OK)
    return;
  const AddSceneObjectRequest addRequest = addDialog.GetRequest();
  const bool continuousPlacement = addRequest.continuousPlacement;
  const long qty = continuousPlacement ? 1 : addRequest.quantity;
  if (qty <= 0 || cfg.GetSceneEpoch() != epoch)
    return;

  namespace fs = std::filesystem;
  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer, cfg.GetCurrentLayer()}))
    return;
  cfg.CancelScenePreview();
  const auto templateEntry = scene.sceneObjects.find(templateUuid);
  if (!templateUuid.empty()) {
    if (templateEntry == scene.sceneObjects.end())
      return;
    path = templateEntry->second.GetPrimaryModel();
  }
  const SceneObject *templateObject = templateEntry == scene.sceneObjects.end()
                                          ? nullptr : &templateEntry->second;
  if (!continuousPlacement ||
      ((!viewport2DPanel || !viewport2DPanel->IsShownOnScreen()) &&
       (!viewportPanel || !viewportPanel->IsShownOnScreen())))
    cfg.PushUndoState("add scene object");
  std::string base = scene.basePath;
  const bool useTemplateGeometry =
      templateObject != nullptr && !templateObject->geometries.empty();
  runtime_storage::SceneResourceLeasePtr convertedObjLease;
  if (!useTemplateGeometry) {
    std::string conversionError;
    path = NormalizeImportedObjectModelPathToGlb(path, base, conversionError,
                                                &convertedObjLease);
    if (convertedObjLease)
      scene.runtimeResourceLeases.push_back(convertedObjLease);
    if (!conversionError.empty() && ConsolePanel::Instance())
      ConsolePanel::Instance()->AppendMessage(
          wxString::FromUTF8(conversionError));
    if (!base.empty()) {
      fs::path abs = fs::absolute(path);
      fs::path b = fs::absolute(base);
      if (abs.string().rfind(b.string(), 0) == 0)
        path = fs::relative(abs, b).string();
    }
  }

  std::string layerName = cfg.GetCurrentLayer();


  std::vector<std::string> addedObjectUuids;
  addedObjectUuids.reserve(static_cast<size_t>(qty));
  for (long i = 0; i < qty; ++i) {
    SceneObject obj;
    obj.uuid = perastage::organization::AllocateSceneUuid(scene);
    if (obj.uuid.empty())
      break;
    if (qty > 1)
      obj.name = defaultName + " " + std::to_string(i + 1);
    else
      obj.name = defaultName;
    if (useTemplateGeometry) {
      obj.geometries = templateObject->geometries;
      obj.modelFile = templateObject->modelFile;
    } else {
      obj.modelFile = path;
    }
    layerdomain::AssignLayer(scene, obj, layerName);
    scene.sceneObjects[obj.uuid] = obj;
    addedObjectUuids.push_back(obj.uuid);
  }

  if (sceneObjPanel)
    sceneObjPanel->ReloadData();
  if (viewportPanel) {
    viewportPanel->UpdateScene();
    viewportPanel->Refresh();
  }
  if (viewport2DPanel) {
    viewport2DPanel->UpdateScene();
    viewport2DPanel->Refresh();
  }
  if (continuousPlacement && !addedObjectUuids.empty()) {
    if (viewport2DPanel && viewport2DPanel->IsShownOnScreen()) {
      viewport2DPanel->BeginContinuousPlacement(
          ContinuousPlacementType::SceneObject, addedObjectUuids.front(), convertedObjLease);
    } else if (viewportPanel && viewportPanel->IsShownOnScreen()) {
      viewportPanel->BeginContinuousPlacement(
          ContinuousPlacementType::SceneObject, addedObjectUuids.front(), convertedObjLease);
    }
  }
  RefreshSummary();
}

// Adds sphere primitives to the scene from dialog input.
void MainWindow::OnAddPrimitiveSphere(wxCommandEvent &WXUNUSED(event)) {
  scene_object_primitives::SphereRequest request;
  if (!scene_object_primitives::ShowSphereDialog(this, request))
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer,
           cfg.GetCurrentLayer()}))
    return;
  cfg.PushUndoState("add primitive sphere");
  scene_object_primitives::AddSphereObjects(cfg, request);

  if (sceneObjPanel)
    sceneObjPanel->ReloadData();
  if (viewportPanel) {
    viewportPanel->UpdateScene();
    viewportPanel->Refresh();
  }
  RefreshSummary();
}

// Adds cube primitives to the scene from dialog input.
void MainWindow::OnAddPrimitiveCube(wxCommandEvent &WXUNUSED(event)) {
  scene_object_primitives::CubeRequest request;
  if (!scene_object_primitives::ShowCubeDialog(this, request))
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer,
           cfg.GetCurrentLayer()}))
    return;
  cfg.PushUndoState("add primitive cube");
  scene_object_primitives::AddCubeObjects(cfg, request);

  if (sceneObjPanel)
    sceneObjPanel->ReloadData();
  if (viewportPanel) {
    viewportPanel->UpdateScene();
    viewportPanel->Refresh();
  }
  RefreshSummary();
}

// Adds cylinder primitives to the scene from dialog input.
void MainWindow::OnAddPrimitiveCylinder(wxCommandEvent &WXUNUSED(event)) {
  scene_object_primitives::CylinderRequest request;
  if (!scene_object_primitives::ShowCylinderDialog(this, request))
    return;

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer,
           cfg.GetCurrentLayer()}))
    return;
  cfg.PushUndoState("add primitive cylinder");
  scene_object_primitives::AddCylinderObjects(cfg, request);

  if (sceneObjPanel)
    sceneObjPanel->ReloadData();
  if (viewportPanel) {
    viewportPanel->UpdateScene();
    viewportPanel->Refresh();
  }
  RefreshSummary();
}

// Deletes currently selected layout elements or scene entities.
void MainWindow::OnDelete(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();

  if (layoutModeActive) {
    if (!layout2DViewEditing && layoutViewerPanel) layoutViewerPanel->DeleteSelectedElement();
    return;
  }

  const auto nativeSelection = cfg.GetSelectedDimensions();
  if (!nativeSelection.empty()) {
    if (cfg.GetOrderedSelection().empty()) dimensions::DeleteProject(cfg, nativeSelection);
    return;
  }

  auto ensureFixtureSelection = [&]() {
    if (fixturePanel && fixturePanel->GetSelectedUuids().empty())
      fixturePanel->SelectByUuid(cfg.GetSelectedFixtures(), false);
  };
  auto ensureTrussSelection = [&]() {
    if (trussPanel && trussPanel->GetSelectedUuids().empty())
      trussPanel->SelectByUuid(cfg.GetSelectedTrusses(), false);
  };
  auto ensureSupportSelection = [&]() {
    if (supportPanel && supportPanel->GetSelectedUuids().empty())
      supportPanel->SelectByUuid(cfg.GetSelectedSupports(), false);
  };
  auto ensureObjectSelection = [&]() {
    if (sceneObjPanel && sceneObjPanel->GetSelectedUuids().empty())
      sceneObjPanel->SelectByUuid(cfg.GetSelectedSceneObjects(), false);
  };

  std::vector<scene_grouping::SceneTransformTarget> removals;
  const auto append = [&](const auto *panel, const auto &selection, MvrNodeType type) {
    if (!panel || selection.empty())
      return;
    const auto selectedRows = panel->GetSelectedUuids();
    for (const auto &id : selectedRows.empty() ? selection : selectedRows)
      removals.push_back({type, id});
  };
  append(fixturePanel, cfg.GetSelectedFixtures(), MvrNodeType::Fixture);
  append(trussPanel, cfg.GetSelectedTrusses(), MvrNodeType::Truss);
  append(supportPanel, cfg.GetSelectedSupports(), MvrNodeType::Support);
  for (const auto &uuid : cfg.GetSelectedSceneObjects())
    removals.push_back({MvrNodeType::SceneObject, uuid});
  if (removals.empty() || !gui::organization::CheckRemovalEditable(*this, cfg, removals))
    return;

  if (DeleteStandardSceneSelection(removals)) return;

  const bool hasAnySelection = !cfg.GetSelectedFixtures().empty() ||
                               !cfg.GetSelectedTrusses().empty() ||
                               !cfg.GetSelectedSupports().empty() ||
                               !cfg.GetSelectedSceneObjects().empty();
  if (hasAnySelection)
    cfg.PushUndoState("delete selected elements");

  if (fixturePanel && !cfg.GetSelectedFixtures().empty()) {
    ensureFixtureSelection();
    fixturePanel->DeleteSelected(false);
  }
  if (trussPanel && !cfg.GetSelectedTrusses().empty()) {
    ensureTrussSelection();
    trussPanel->DeleteSelected(false);
  }
  if (supportPanel && !cfg.GetSelectedSupports().empty()) {
    ensureSupportSelection();
    supportPanel->DeleteSelected(false);
  }
  if (sceneObjPanel && !cfg.GetSelectedSceneObjects().empty()) {
    ensureObjectSelection();
    sceneObjPanel->DeleteSelected(false);
  }
  if (hasAnySelection)
    NotifySceneVisualContentChanged();
}
