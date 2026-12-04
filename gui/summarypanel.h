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

#include <wx/wx.h>
#include <wx/dataview.h>

class ColorfulDataViewListStore;
class ConfigManager;
class Viewer2DPanel;
class Viewer3DPanel;

// Panel that shows a summary count of items by type/model/name
class SummaryPanel : public wxPanel {
public:
    explicit SummaryPanel(wxWindow* parent, ConfigManager* visibilityConfig = nullptr,
                          ConfigManager* colorConfig = nullptr);

    void RefreshForActiveSceneTable(const wxWindow *changedTable = nullptr);
    // Standalone Layout viewport dialogs own an independent fixture summary.
    void ShowFixtureSummary();
    void RefreshFixtureVisibilityStyles();
    void SetVisibleRefreshTargets(Viewer2DPanel* viewer2D, Viewer3DPanel* viewer3D);

    static SummaryPanel* Instance();
    static void SetInstance(SummaryPanel* panel);

private:
    void ShowTrussSummary();
    void ShowSupportSummary();
    void ShowSceneObjectSummary();
    enum class SummaryMode {
        Fixture,
        Generic
    };

    struct FixtureSummaryRow {
        std::string typeName;
        int count = 0;
        std::string colorHex;
        bool visible = true;
    };

    wxDataViewListCtrl* table = nullptr;
    ColorfulDataViewListStore* store = nullptr;
    ConfigManager* visibilityConfigManager = nullptr;
    ConfigManager* colorConfigManager = nullptr;
    Viewer2DPanel* visibleRefreshViewer2D = nullptr;
    Viewer3DPanel* visibleRefreshViewer3D = nullptr;
    SummaryMode mode = SummaryMode::Generic;
    wxString activeHoverTooltip;

    void ShowSummary(const std::vector<std::pair<std::string,int>>& items,
                     const wxString &emptyLabel = {});
    void UpdatePaneCaption(const wxString& suffix);
    void ShowFixtureSummaryRows(const std::vector<FixtureSummaryRow>& rows);
    void EnsureColumnsForMode(SummaryMode requestedMode);
    void BindTableEvents();
    void ApplyInitialColumnWidths();
    void RecreateTableControl();
    void RefreshVisibleViewers() const;
    void OnVisibilityToggle(wxDataViewEvent& event);
    void OnItemActivated(wxDataViewEvent& event);
    void OnMouseMove(wxMouseEvent& event);
    void OnMouseLeave(wxMouseEvent& event);
};
