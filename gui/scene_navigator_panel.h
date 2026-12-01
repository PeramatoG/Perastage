// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <wx/panel.h>

class ConfigManager;
class IGuiPreferencesService;
class LayerPanel;
class MainWindow;
class wxNotebook;

namespace gui::organization {
class DefinitionTab;
class GroupTab;
} // namespace gui::organization

class SceneNavigatorPanel final : public wxPanel {
public:
  SceneNavigatorPanel(MainWindow &owner, ConfigManager &config,
                      IGuiPreferencesService &preferences);
  ~SceneNavigatorPanel() override;
  LayerPanel *Layers() const { return layers_; }
  void ShowPositions();

private:
  void QueueRefresh();
  void RefreshCurrentPage();

  ConfigManager &config_;
  wxNotebook *notebook_ = nullptr;
  LayerPanel *layers_ = nullptr;
  gui::organization::DefinitionTab *classes_ = nullptr;
  gui::organization::GroupTab *groups_ = nullptr;
  gui::organization::DefinitionTab *positions_ = nullptr;
  std::size_t listener_ = 0;
  std::size_t epoch_ = 0;
  bool pending_ = false;
  bool definitionsDirty_ = true;
  bool groupsDirty_ = true;
};
