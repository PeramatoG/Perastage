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
#include <wx/recguard.h>
#include "mouse_capture_ownership.h"
#include "initial_population_policy.h"

#include <wx/wx.h>
#include <wx/dataview.h>
#include <wx/time.h>
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include "colorstore.h"
#include "stable_dataview_identity_index.h"
#include "dataview_row_drag.h"
#include "positionvalueupdate.h"

namespace gui { class DataViewDeferredSelectionGuard; }

class IGuiConfigServices;

class SceneObjectTablePanel : public wxPanel
{
public:
    explicit SceneObjectTablePanel(
        wxWindow* parent, IGuiConfigServices* services = nullptr,
        gui::InitialPopulationPolicy populationPolicy =
            gui::InitialPopulationPolicy::Immediate);
    ~SceneObjectTablePanel();
    void ReloadData();
    void HighlightObject(const std::string& uuid);
    void HighlightObject(const std::string& uuid,
                         const std::vector<std::string>& relatedUuids);
    void ClearSelection();
    std::vector<std::string> GetSelectedUuids() const;
    void SelectByUuid(const std::vector<std::string>& uuids,
                      bool notifySelectionChanged = true);
    bool IsActivePage() const;
    void DeleteSelected(bool pushUndoState = true);
    void UpdatePositionValues(const std::vector<std::string>& uuids);
    void ApplyPositionValueUpdates(const std::vector<PositionValueUpdate>& updates);
    wxDataViewListCtrl* GetTableCtrl() const { return table; }
    const std::vector<wxString> &GetModelColumnTitles() const { return columnLabels; }

    static SceneObjectTablePanel* Instance();
    static void SetInstance(SceneObjectTablePanel* panel);

    void UpdateSceneData(bool logChanges = true, int editedColumn = -1);

private:
    wxRecursionGuardFlag writingTableEdits{};
    ColorfulDataViewListStore* store;
    wxDataViewListCtrl* table;
    std::vector<wxString> columnLabels;
    std::vector<wxString> modelPaths;
    std::vector<std::string> rowUuids;
    std::vector<std::string> highlightedRelatedUuids;
    gui::StableDataViewIdentityIndex identityIndex;
    wxUIntPtr nextRowKey = 1;
    std::string highlightedUuid;
    bool dragSelecting = false;
    ui::MouseCaptureOwner mouseCapture{*this, "SceneObjectTablePanel"};
    bool modelFileEditCommitPending = false;
    gui::DataViewRowDrag rowDrag;
    IGuiConfigServices *guiConfigServices = nullptr;
    std::unique_ptr<gui::DataViewDeferredSelectionGuard> deferredSelectionGuard;
    void InitializeTable();
    void OnSelectionChanged(wxDataViewEvent& evt);
    void SyncSelectionFromTable();
    void OnContextMenu(wxDataViewEvent& event);
    void OnColumnSorted(wxDataViewEvent& event);
    void RebuildRowCachesFromRowKeys();
    std::string UuidForItem(const wxDataViewItem& item) const;
    void SetModelPathForRow(unsigned int row, const wxString& modelPath);
    void OnItemActivated(wxDataViewEvent& event);
    void RestoreTableSelection(const std::vector<std::string>& selectedUuids);
    void OnLeftDown(wxMouseEvent& evt);
    void OnLeftDClick(wxMouseEvent& evt);
    void OnLeftUp(wxMouseEvent& evt);
    void OnMouseMove(wxMouseEvent& evt);
    void OnCaptureLost(wxMouseCaptureLostEvent& evt);
    void UpdateSelectionHighlight();
};
