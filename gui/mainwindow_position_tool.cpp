/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 * License: GNU General Public License version 3 or later
 */
#include "mainwindow.h"
#include "layoutviewpresets.h"

#include "guiconfigservices.h"
#include "configmanager.h"
#include "positiontoolpanel.h"
#include <wx/sizer.h>

namespace {
void SizePositionPane(wxAuiPaneInfo &pane, PositionToolPanel &panel) {
  const int height = panel.GetSizer()->GetMinSize().y;
  panel.SetMaxSize(wxSize(-1, height));
  pane.MinSize(panel.FromDIP(280), height).BestSize(panel.FromDIP(295), height)
      .MaxSize(-1, height);
}
} // namespace

void MainWindow::CreatePositionTool() {
  positionToolPanel = new PositionToolPanel(
      this, guiConfigServices->LegacyConfigManager(),
      [this](const scene_grouping::ObjectSelection &selection, bool sceneChanged) {
        if (sceneChanged) RefreshAfterToolSceneUpdate(selection);
        else RefreshAfterToolSelectionUpdate(selection);
      });
  auiManager->AddPane(positionToolPanel, wxAuiPaneInfo()
      .Name("PositionTool").Caption(_("Position Tool"))
      .Right().Layer(1).Row(0).Position(2).CloseButton(true));
  SizePositionPane(auiManager->GetPane(positionToolPanel), *positionToolPanel);
  positionToolPanel->Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent &event) {
    event.Skip();
    positionToolPanel->CallAfter([this] {
      SizePositionPane(auiManager->GetPane(positionToolPanel), *positionToolPanel);
      auiManager->Update();
    });
  });
}

void MainWindow::OnTogglePositionTool(wxCommandEvent &) {
  if (!auiManager) return;
  auto &pane = auiManager->GetPane("PositionTool");
  pane.Show(!pane.IsShown());
  auiManager->Update();
  UpdateViewMenuChecks();
}

void MainWindow::FocusPositionTool() {
  if (!auiManager || !positionToolPanel) return;
  auiManager->GetPane("PositionTool").Show();
  auiManager->Update();
  UpdateViewMenuChecks();
  positionToolPanel->SetFocus();
}

// Migrate the original bottom/hidden default once, retaining later user layouts.
void MainWindow::InitializePositionToolSidebar(bool sceneWorkspace) {
  auto &preferences = guiConfigServices->Preferences();
  if (sceneWorkspace) SizePositionPane(auiManager->GetPane(positionToolPanel), *positionToolPanel);
  if (sceneWorkspace && !preferences.GetValue("ui_position_tool_compact_height")) {
    auto &pane = auiManager->GetPane("PositionTool");
    pane.dock_proportion = 25000;
    auto &config = guiConfigServices->LegacyConfigManager();
    const auto dirty = config.CaptureDirtyState();
    preferences.SetValue("ui_position_tool_compact_height", "1");
    preferences.SetValue("layout_perspective", NormalizeAuiPerspective(auiManager->SavePerspective().ToStdString()));
    config.RestoreDirtyState(dirty);
  }
  if (!sceneWorkspace || preferences.GetValue("ui_position_tool_sidebar_initialized"))
    return;
  auto &pane = auiManager->GetPane("PositionTool");
  pane.Dock().Right().Layer(1).Row(0).Position(2).Show();
  auto &config = guiConfigServices->LegacyConfigManager();
  const auto dirty = config.CaptureDirtyState();
  preferences.SetValue("ui_position_tool_sidebar_initialized", "1");
  preferences.SetValue("layout_perspective", NormalizeAuiPerspective(auiManager->SavePerspective().ToStdString()));
  config.RestoreDirtyState(dirty);
}
