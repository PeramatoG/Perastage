#pragma once

#include "tables/model_columns.h"

#include <cstddef>
#include <optional>

namespace FixtureTableColumns {

constexpr int ToIndex(Column column) { return static_cast<int>(column); }
constexpr size_t Count() { return static_cast<size_t>(Column::Count); }

std::optional<Column> FromIndex(int index);
constexpr bool IsReadOnly(Column column) {
  return column == Column::Power || column == Column::FocusPoint || column == Column::FixtureIdText ||
         column == Column::FixtureIdNumeric;
}
bool IsInteger(Column column);
bool IsNumeric(Column column);
bool IsPosition(Column column);
bool IsRotation(Column column);
bool IsTransform(Column column);
bool IsPhysicalProperty(Column column);
bool IsTypeLevelPropagated(Column column);
bool IsVisualColor(Column column);
bool IsMvrColor(Column column);
bool IsCategory(Column column);
bool IsPatch(Column column);

} // namespace FixtureTableColumns
