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

#include <wx/dataview.h>
#include <wx/wx.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include "colorstore.h"
#include "stable_dataview_identity_index.h"
#include "dataview_row_drag.h"
#include "hoist_load_limit_utils.h"
#include "positionvalueupdate.h"

namespace gui { class DataViewDeferredSelectionGuard; }

class IGuiConfigServices;

class SupportTablePanel : public wxPanel {
public:
  explicit SupportTablePanel(
      wxWindow *parent, IGuiConfigServices *services = nullptr,
      gui::InitialPopulationPolicy populationPolicy =
          gui::InitialPopulationPolicy::Immediate);
  ~SupportTablePanel();

  void ReloadData();
  void HighlightSupport(const std::string &uuid);
  void HighlightSupport(const std::string &uuid,
                      const std::vector<std::string> &relatedUuids);
  void ClearSelection();
  std::vector<std::string> GetSelectedUuids() const;
  void SelectByUuid(const std::vector<std::string> &uuids,
                    bool notifySelectionChanged = true);
  bool IsActivePage() const;
  void DeleteSelected(bool pushUndoState = true);
  void ApplyPositionValueUpdates(const std::vector<PositionValueUpdate> &updates);
  wxDataViewListCtrl *GetTableCtrl() const { return table; }
    const std::vector<wxString> &GetModelColumnTitles() const { return columnLabels; }

  static SupportTablePanel *Instance();
  static void SetInstance(SupportTablePanel *panel);

  void UpdateSceneData(bool logChanges = true, int editedColumn = -1);

private:
    wxRecursionGuardFlag writingTableEdits{};
  ColorfulDataViewListStore *store;
  wxDataViewListCtrl *table;
  std::vector<wxString> columnLabels;
  std::unordered_set<std::string> unavailableAutomaticLoads;
  std::vector<std::string> rowUuids;
  std::vector<HoistLoadLimitUtils::LoadLimitState> rowLoadStates;
  gui::StableDataViewIdentityIndex identityIndex;
  std::unordered_map<wxUIntPtr, HoistLoadLimitUtils::LoadLimitState> loadStateByKey;
  std::unordered_map<std::string, float> pendingAutomaticLoadByUuid;
  wxUIntPtr nextRowKey = 1;
  wxString activeHoverTooltip;
  bool dragSelecting = false;
  ui::MouseCaptureOwner mouseCapture{*this, "SupportTablePanel"};
  gui::DataViewRowDrag rowDrag;
  IGuiConfigServices *guiConfigServices = nullptr;
    std::unique_ptr<gui::DataViewDeferredSelectionGuard> deferredSelectionGuard;

  void InitializeTable();
  void OnSelectionChanged(wxDataViewEvent &evt);
  void SyncSelectionFromTable();
  void OnContextMenu(wxDataViewEvent &event);
  void OnColumnSorted(wxDataViewEvent &event);
  void RebuildRowCachesFromRowKeys();
  std::string UuidForItem(const wxDataViewItem &item) const;
  void SetLoadStateForRow(unsigned int row,
                          const HoistLoadLimitUtils::LoadLimitState &state);
  void RestoreTableSelection(const std::vector<std::string>& selectedUuids);
  void OnLeftDown(wxMouseEvent &evt);
  void OnLeftUp(wxMouseEvent &evt);
  void OnMouseMove(wxMouseEvent &evt);
  void OnMouseLeave(wxMouseEvent &evt);
  void OnCaptureLost(wxMouseCaptureLostEvent &evt);
  void UpdateHoverTooltip(const wxPoint &position);
  void UpdateSelectionHighlight();
};
