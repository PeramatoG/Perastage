// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "dataview_sort_utils.h"
#include "tables/table_schema.h"
#include <wx/dataview.h>
#include <vector>
#include <variant>
#include <optional>
#include <cstdint>

namespace gui {
// Numeric sort keys belong to the displayed snapshot and never parse rounded
// cells. Item data is a one-based key, independent of the current view order.
class SceneEntityStore final : public wxDataViewListStore {
public:
  using Numbers = std::vector<std::optional<std::variant<std::int64_t, double>>>;
  explicit SceneEntityStore(perastage::tables::Id id) : schema(perastage::tables::GetSchema(id)) {}
  void ResetRows() {
    DeleteAllItems();
    keys.clear();
  }
  wxUIntPtr Append(const std::string &uuid, const wxVector<wxVariant> &cells, Numbers numbers) {
    keys.push_back({uuid, std::move(numbers)});
    const auto key = keys.size();
    AppendItem(cells, key);
    return key;
  }

  int Compare(const wxDataViewItem &first, const wxDataViewItem &second,
              unsigned column, bool ascending) const override {
    using namespace perastage::tables;
    const auto *binding = FindModelColumn(schema, column);
    if (!binding) return 0;
    const auto &a = keys.at(GetItemData(first) - 1);
    const auto &b = keys.at(GetItemData(second) - 1);
    int order = 0;
    if (binding->sort == Sort::Integer || binding->sort == Sort::Decimal) {
      const auto x = a.numbers.at(column), y = b.numbers.at(column);
      if (x != y) order = x < y ? -1 : 1;
    } else {
      wxVariant x, y;
      GetValue(x, first, column);
      GetValue(y, second, column);
      order = DataViewSort::CompareNaturalText(x.GetString(), y.GetString());
    }
    if (!order) order = a.uuid.compare(b.uuid);
    return ascending ? order : -order;
  }

private:
  struct Key { std::string uuid; Numbers numbers; };
  const perastage::tables::Schema &schema;
  std::vector<Key> keys;
};
} // namespace gui
