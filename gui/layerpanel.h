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
#pragma once
#include "stable_dataview_identity_index.h"

#include <wx/wx.h>
#include <wx/dataview.h>
#include <wx/colordlg.h>
#include <string>
#include <vector>
#include "initial_population_policy.h"
#include "scene_navigator_actions.h"

class ConfigManager;
class ColorfulDataViewListStore;

class LayerPanel : public wxPanel
{
public:
    explicit LayerPanel(
        wxWindow* parent, bool showButtons = true, ConfigManager* config = nullptr,
        gui::InitialPopulationPolicy populationPolicy =
            gui::InitialPopulationPolicy::Immediate,
        bool configurable = false);
    void ReloadLayers();
    void RefreshAccessFlags();

    static LayerPanel* Instance();
    static void SetInstance(LayerPanel* p);

private:
    wxChoice *activeLayer = nullptr;
    std::vector<std::string> activeIds;
    void SyncActiveLayer();
    void OnAccessToggle(wxDataViewEvent &event);
    void OnAccessHover(wxMouseEvent &event);
    void OnSelect(wxDataViewEvent& evt);
    void OnContext(wxDataViewEvent& evt);
    void OnAddLayer(wxCommandEvent& evt);
    void OnDeleteLayer(wxCommandEvent& evt);
    void OnRenameLayer(wxDataViewEvent& evt);
    void RenameLayer(int row);
    void EditLayerColor(int row);
    void ShowActions(int row, bool fromButton = false);
    void UpdateActions();
    void SetLayerVisible(const std::string &uuid, bool visible);
    void SetLayerEditable(const std::string &uuid, bool editable);
    std::vector<std::string> SelectedLayers() const;
    bool IsLayerLocked(const std::string &uuid) const;
    std::string LayerUuidForRow(int row) const;
    wxDataViewListCtrl* list = nullptr;
    ColorfulDataViewListStore* store = nullptr;
    gui::organization::ActionBar actions;
    gui::StableDataViewIdentityIndex identityIndex;
    wxUIntPtr nextRowKey = 1;
    static LayerPanel* s_instance;
    ConfigManager* configManager = nullptr;
};
