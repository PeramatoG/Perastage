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

#include <wx/dataview.h>
#include <vector>
#include <limits>

namespace ColumnUtils {
// A native control column describes the model field, regardless of placement.
inline int ModelIndex(const wxDataViewCtrl &table, const wxDataViewColumn *column) {
  if (!column || !table.GetModel() || column->GetOwner() != &table ||
      column->GetModelColumn() > static_cast<unsigned>(std::numeric_limits<int>::max()))
    return wxNOT_FOUND;
  return static_cast<int>(column->GetModelColumn());
}

inline int ModelIndex(const wxDataViewEvent &event) {
  const auto *table = dynamic_cast<const wxDataViewCtrl *>(event.GetEventObject());
  if (!table || (event.GetModel() && event.GetModel() != table->GetModel()))
    return wxNOT_FOUND;
  if (const auto *column = event.GetDataViewColumn())
    return ModelIndex(*table, column);
#if defined(__WXOSX_COCOA__) && !defined(wxHAS_GENERIC_DATAVIEWCTRL)
  // Cocoa's mouse activation uses NSTableView::clickedColumn. Keyboard
  // activation has no column. Other event types have no positional fallback.
  const int position = event.GetColumn();
  if (event.GetEventType() == wxEVT_DATAVIEW_ITEM_ACTIVATED && position >= 0 &&
      static_cast<unsigned>(position) < table->GetColumnCount())
    return ModelIndex(*table, table->GetColumn(position));
#endif
  return wxNOT_FOUND;
}

inline wxDataViewColumn *FindModelColumn(const wxDataViewCtrl &table, int modelIndex) {
  if (modelIndex < 0) return nullptr;
  for (unsigned i = 0; i < table.GetColumnCount(); ++i)
    if (auto *column = table.GetColumn(i); ModelIndex(table, column) == modelIndex)
      return column;
  return nullptr;
}

inline void SetModelTitles(const wxDataViewCtrl &table,
                          const std::vector<wxString> &labels) {
  for (unsigned i = 0; i < table.GetColumnCount(); ++i) {
    auto *column = table.GetColumn(i);
    const int modelIndex = ModelIndex(table, column);
    if (modelIndex >= 0 && static_cast<std::size_t>(modelIndex) < labels.size())
      column->SetTitle(labels[modelIndex]);
  }
}

inline void EnforceMinColumnWidth(wxDataViewListCtrl *table,
                                  int minWidth = 50) {
  if (!table)
    return;

  const unsigned int count = table->GetColumnCount();
  for (unsigned int i = 0; i < count; ++i) {
    if (auto *col = table->GetColumn(i)) {
      col->SetMinWidth(minWidth);
    }
  }
}
} // namespace ColumnUtils
