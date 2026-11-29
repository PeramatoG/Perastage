// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "stable_dataview_identity_index.h"
#include <wx/dataview.h>

namespace gui {
// Native item handles are valid only in the current model generation.
inline wxUIntPtr StableItemKey(const wxDataViewListCtrl &table, const wxDataViewItem &item) {
  if (!item.IsOk()) return 0;
  const auto row = table.ItemToRow(item);
  if (row == wxNOT_FOUND || static_cast<unsigned>(row) >= table.GetItemCount() ||
      table.RowToItem(row) != item)
    return 0;
  return table.GetStore()->GetItemData(item);
}

inline wxDataViewItem ItemForUuid(const wxDataViewListCtrl &table,
                                const StableDataViewIdentityIndex &index,
                                const std::string &uuid) {
  const auto row = index.ModelRowForUuid(uuid);
  return row && *row < table.GetItemCount() ? table.RowToItem(*row) : wxDataViewItem{};
}
inline void RestoreTableSelection(wxDataViewListCtrl &table,
                                  const StableDataViewIdentityIndex &index,
                                  const std::vector<std::string> &uuids) {
  wxDataViewItemArray items;
  items.reserve(uuids.size());
  for (const auto &uuid : uuids) {
    if (const auto item = ItemForUuid(table, index, uuid); item.IsOk())
      items.push_back(item);
  }
  wxEventBlocker blocker(&table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  table.SetSelections(items);
}
} // namespace gui
