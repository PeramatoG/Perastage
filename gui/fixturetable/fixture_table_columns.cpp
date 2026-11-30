#include "fixture_table_columns.h"
#include "table_column_indices.h"


namespace FixtureTableColumns {

// Converts a model index to a fixture column when the index is valid.
std::optional<Column> FromIndex(int index) {
  if (index < 0 || index >= ToIndex(Column::Count))
    return std::nullopt;
  return static_cast<Column>(index);
}

// Checks whether a fixture column accepts integer values.
bool IsInteger(Column column) {
  return column == Column::FixtureId || column == Column::Universe ||
         column == Column::Channel;
}

// Checks whether a fixture column accepts numeric values.
bool IsNumeric(Column column) {
  return IsPosition(column) || IsRotation(column) || IsPhysicalProperty(column);
}

// Checks whether a fixture column stores a position coordinate.
bool IsPosition(Column column) {
  return TableColumnIndices::IsPosition(column);
}

// Checks whether a fixture column stores a rotation angle.
bool IsRotation(Column column) {
  return TableColumnIndices::IsRotation(column);
}

// Checks whether a fixture column stores transform data.
bool IsTransform(Column column) {
  return IsPosition(column) || IsRotation(column);
}

// Checks whether a fixture column stores a physical property.
bool IsPhysicalProperty(Column column) {
  return column == Column::Power || column == Column::Weight;
}

// Checks whether edits propagate to fixtures sharing the same type.
bool IsTypeLevelPropagated(Column column) {
  return IsPhysicalProperty(column) || IsCategory(column) ||
         IsVisualColor(column);
}

// Checks whether a fixture column stores the Perastage visual color.
bool IsVisualColor(Column column) { return column == Column::VisualColor; }

// Checks whether a fixture column stores the official MVR Fixture/Color.
bool IsMvrColor(Column column) { return column == Column::MvrColor; }

// Checks whether a fixture column stores the fixture category.
bool IsCategory(Column column) { return column == Column::Category; }

// Checks whether a fixture column contributes to patch data.
bool IsPatch(Column column) {
  return column == Column::Universe || column == Column::Channel ||
         column == Column::ChannelCount;
}

} // namespace FixtureTableColumns
