// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "colorstore.h"
#include "tables/model_columns.h"

namespace gui::organization {

class DefinitionStore final : public ColorfulDataViewListStore {
public:
  static bool IsAccessColumn(unsigned column) {
    using Field = OrganizationTableColumns::Column;
    return column == static_cast<unsigned>(Field::Visible) ||
           column == static_cast<unsigned>(Field::Editable);
  }

  static wxUIntPtr RowData(std::size_t index, bool realDefinition, bool pinned = false) {
    return static_cast<wxUIntPtr>(4 * index + 2 * pinned + realDefinition);
  }

  static std::size_t DefinitionIndex(wxUIntPtr data) { return data / 4; }

  int Compare(const wxDataViewItem &first, const wxDataViewItem &second,
              unsigned column, bool ascending) const override {
    if (FindOwnedRow(first) && FindOwnedRow(second)) {
      const bool firstPinned = (GetItemData(first) & 2u) != 0;
      const bool secondPinned = (GetItemData(second) & 2u) != 0;
      if (firstPinned != secondPinned)
        return firstPinned ? -1 : 1;
    }
    return ColorfulDataViewListStore::Compare(first, second, column, ascending);
  }

  bool IsEnabled(const wxDataViewItem &item, unsigned column) const override {
    const bool applicable = !IsAccessColumn(column) || (GetItemData(item) & 1u) != 0;
    return applicable && ColorfulDataViewListStore::IsEnabled(item, column);
  }
};

} // namespace gui::organization
