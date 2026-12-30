// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <vector>
#include <wx/dataview.h>

namespace gui {
// Selection ranges follow the current sort order. Resolve it once, on the
// first movement of the gesture, then visit only the selected range.
class DataViewRowDrag {
public:
  void Begin(unsigned row, std::uint64_t modelGeneration, const wxDataViewListCtrl &table,
             bool additive) {
    retained.clear();
    if (additive) table.GetSelections(retained);
    anchor = row;
    generation = modelGeneration;
    lastRow = wxNOT_FOUND;
    orderedRows.clear();
    positions.clear();
  }

  bool GetSelection(const wxDataViewListCtrl &table, unsigned row,
                    std::uint64_t modelGeneration, wxDataViewItemArray &items) {
    const auto count = table.GetItemCount();
    if (generation != modelGeneration || anchor >= count || row >= count)
      return false;

    const auto *sort = table.GetSortingColumn();
    const int column = sort ? static_cast<int>(sort->GetModelColumn()) : wxNOT_FOUND;
    const bool ascending = !sort || sort->IsSortOrderAscending();
    if (lastRow != wxNOT_FOUND &&
        (column != sortColumn || ascending != sortAscending))
      return false;
    if (lastRow != wxNOT_FOUND && row == static_cast<unsigned>(lastRow))
      return false;

    if (lastRow == wxNOT_FOUND) {
      sortColumn = column;
      sortAscending = ascending;
      if (sort) {
        orderedRows.resize(count);
        std::iota(orderedRows.begin(), orderedRows.end(), 0u);
        const auto &model = *table.GetModel();
        std::stable_sort(orderedRows.begin(), orderedRows.end(), [&](unsigned a, unsigned b) {
          return model.Compare(table.RowToItem(a), table.RowToItem(b), column, ascending) < 0;
        });
        positions.resize(count);
        for (unsigned i = 0; i < count; ++i)
          positions[orderedRows[i]] = i;
      }
    }

    lastRow = static_cast<int>(row);
    const auto first = positions.empty() ? anchor : positions[anchor];
    const auto last = positions.empty() ? row : positions[row];
    items.clear();
    items.reserve(std::max(first, last) - std::min(first, last) + 1);
    for (auto i = std::min(first, last); i <= std::max(first, last); ++i)
      items.push_back(table.RowToItem(orderedRows.empty() ? i : orderedRows[i]));
    if (first > last) std::reverse(items.begin(), items.end());
    for (const auto &item : retained)
      if (std::find(items.begin(), items.end(), item) == items.end()) items.push_back(item);
    return true;
  }

private:
  std::vector<unsigned> orderedRows;
  std::vector<unsigned> positions;
  std::uint64_t generation = 0;
  wxDataViewItemArray retained;
  unsigned anchor = 0;
  int lastRow = wxNOT_FOUND;
  int sortColumn = wxNOT_FOUND;
  bool sortAscending = true;
};
} // namespace gui
