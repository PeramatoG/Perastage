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

#include "organization/position_identity.h"

#include <wx/dataview.h>
#include <wx/wx.h>

#include <string>
#include <vector>

class ColorfulDataViewListStore;

// Panel that summarizes rigging information grouped by position
class RiggingPanel : public wxPanel {
public:
  explicit RiggingPanel(wxWindow *parent);

  void RefreshData();

  static RiggingPanel *Instance();
  static void SetInstance(RiggingPanel *panel);

private:
  void OnItemActivated(wxDataViewEvent &event);
  void OnItemContextMenu(wxDataViewEvent &event);
  void OnItemEditingStarted(wxDataViewEvent &event);
  void OnItemEditingDone(wxDataViewEvent &event);
  void OnItemValueChanged(wxDataViewEvent &event);
  void OnMouseMove(wxMouseEvent &event);
  void OnMouseLeave(wxMouseEvent &event);
  void UpdateHoverTooltip(const wxPoint &position);

  wxDataViewListCtrl *table = nullptr;
  ColorfulDataViewListStore *store = nullptr;
  wxString activeHoverTooltip;
  void ResolveExtraWeight();
  std::vector<perastage::organization::PositionKey> rowPositions;
  wxStaticText *positionWarning_ = nullptr;
  wxButton *resolveExtraWeight_ = nullptr;
  bool shortcutsTemporarilyDisabled = false;
};
