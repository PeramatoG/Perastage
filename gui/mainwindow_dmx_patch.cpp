/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "mainwindow.h"
#include "guiconfigservices.h"
#include "configmanager.h"
#include "patch/dmx_patch_panel.h"
#include "patch/viewport_patch_workspace.h"
#include <algorithm>
#include <wx/aui/auibar.h>

void MainWindow::OnInteractivePatch(wxCommandEvent &event) {
  const bool enable = event.IsChecked();
  if (enable && guiConfigServices->Preferences().GetValue("ui_dmx_patch_visible") != "1")
    SaveDmxPatchPreference("ui_dmx_patch_visible", "1");
  SyncDmxPatchWorkspace();
  if (dmxPatchPanel && dmxPatchPanel->IsShown()) dmxPatchPanel->SetInteractive(enable);
  layoutViewsToolBar->ToggleTool(ID_View_InteractivePatch,
      dmxPatchPanel && dmxPatchPanel->Interactive());
}

void MainWindow::OnToggleDmxPatch(wxCommandEvent &) { ToggleDmxPatch(); }
void MainWindow::SaveDmxPatchPreference(const std::string &key, const std::string &value) {
  auto &config = guiConfigServices->LegacyConfigManager();
  const auto dirty = config.CaptureDirtyState();
  guiConfigServices->Preferences().SetValue(key, value);
  config.RestoreDirtyState(dirty);
}
ViewportPatchWorkspace *MainWindow::CreateDmxViewportWorkspace() {
  auto *workspace = new ViewportPatchWorkspace(this, [this] { ToggleDmxPatch(); },
      [this](int height) { SaveDmxPatchPreference("ui_dmx_patch_height", std::to_string(ToDIP(height))); });
  return workspace;
}
void MainWindow::ToggleDmxPatch() {
  auto &preferences = guiConfigServices->Preferences();
  const bool enabled = preferences.GetValue("ui_dmx_patch_visible").value_or("0") == "1";
  SaveDmxPatchPreference("ui_dmx_patch_visible", enabled ? "0" : "1");
  SyncDmxPatchWorkspace();
  UpdateViewMenuChecks();
}
void MainWindow::SyncDmxPatchWorkspace() {
  if (!auiManager || !GetMenuBar()) return;
  auto &two = auiManager->GetPane("2DViewport");
  auto &three = auiManager->GetPane("3DViewport");
  // Legacy saved perspectives may still contain the former 600px minimum.
  if (two.IsOk()) two.MinSize(FromDIP(wxSize(200, 180)));
  if (three.IsOk()) three.MinSize(FromDIP(wxSize(200, 180)));
  auto *target = two.IsOk() && two.IsShown() ? viewport2DWorkspace
      : three.IsOk() && three.IsShown() ? viewport3DWorkspace : nullptr;
  const bool enabled = guiConfigServices->Preferences().GetValue("ui_dmx_patch_visible").value_or("0") == "1";
  const bool active = target && enabled;
  if (dmxPatchPanel && !active) dmxPatchPanel->SetInteractive(false);
  if (layoutViewsToolBar && layoutViewsToolBar->FindTool(ID_View_InteractivePatch)) {
    layoutViewsToolBar->EnableTool(ID_View_InteractivePatch, target != nullptr);
    layoutViewsToolBar->ToggleTool(ID_View_InteractivePatch, active && dmxPatchPanel && dmxPatchPanel->Interactive());
  }
  GetMenuBar()->Enable(ID_View_ToggleDmxPatch, target != nullptr);
  GetMenuBar()->Check(ID_View_ToggleDmxPatch, active);
  if (dmxPatchPanel && dmxPatchPanel->GetParent() != target) {
    dmxPatchPanel->CancelGesture();
    if (auto *old = dynamic_cast<ViewportPatchWorkspace *>(dmxPatchPanel->GetParent())) old->DetachPatch();
    dmxPatchPanel->Hide(); dmxPatchPanel->Reparent(this);
  }
  if (!active) {
    if (dmxPatchPanel) {
      if (auto *old = dynamic_cast<ViewportPatchWorkspace *>(dmxPatchPanel->GetParent())) old->DetachPatch();
      dmxPatchPanel->Hide(); dmxPatchPanel->Reparent(this);
    }
    return;
  }
  if (!dmxPatchPanel)
    dmxPatchPanel = new DmxPatchPanel(this, guiConfigServices->LegacyConfigManager(),
        [this](const scene_grouping::ObjectSelection &selection, bool record) {
          auto &config = guiConfigServices->LegacyConfigManager();
          if (selection.fixtures == config.GetSelectedFixtures() &&
              selection.trusses == config.GetSelectedTrusses() &&
              selection.supports == config.GetSelectedSupports() &&
              selection.sceneObjects == config.GetSelectedSceneObjects() &&
              selection.groupObjects == config.GetSelectedGroupObjects()) return;
          if (record) {
            const auto dirty = config.CaptureDirtyState();
            config.PushUndoState("object selection");
            config.RestoreDirtyState(dirty);
          }
          RefreshAfterToolSelectionUpdate(selection);
        }, [this] { RefreshAfterSceneChange(true, true, false); });
  long height = 240;
  const auto stored = guiConfigServices->Preferences().GetValue("ui_dmx_patch_height");
  if (stored) wxString::FromUTF8(*stored).ToLong(&height);
  target->AttachPatch(dmxPatchPanel, FromDIP(static_cast<int>(std::clamp(height, 100L, 1600L))));
}
