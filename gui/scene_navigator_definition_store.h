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

  static wxUIntPtr RowData(std::size_t index, bool realDefinition) {
    return static_cast<wxUIntPtr>(2 * index + realDefinition);
  }

  static std::size_t DefinitionIndex(wxUIntPtr data) { return data / 2; }

  bool HasValue(const wxDataViewItem &item, unsigned column) const override {
    return !IsAccessColumn(column) || (GetItemData(item) & 1u) != 0;
  }

  bool IsEnabled(const wxDataViewItem &item, unsigned column) const override {
    return HasValue(item, column) && ColorfulDataViewListStore::IsEnabled(item, column);
  }
};

} // namespace gui::organization
