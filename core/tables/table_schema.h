// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace perastage::tables {
enum class Id { Fixtures, Trusses, Supports, SceneObjects, Layers, Classes, Positions, FocusPoints, VideoDevices, Dimensions };
enum class Row { Fixture, Truss, Support, SceneObject, Layer, Class, Position, Dimension };
enum class Sort { Default, Integer, Decimal, NaturalText };
enum class Suffix { None, Distance, Mass };
enum class Role { Text, IconText, Toggle };
enum class Alignment { Left, Center };
enum class Edit { Direct, Specialized, ReadOnly };
enum class Source { Property, Ordinal, Session };

struct Column {
  const char *id;
  const char *property;
  const char *label;
  int modelIndex;
  int width;
  Sort sort;
  Suffix suffix;
  Role role;
  Edit edit;
  Source source;
  bool localize;
  bool visible = true;
  Alignment alignment = Alignment::Left;
  bool exportable = true;
  bool required = false;
};
struct Schema {
  Id id;
  const char *key;
  const char *label;
  Row row;
  std::span<const Column> columns;
  bool exportable;
  std::span<const std::string_view> essential{};
};

std::span<const Schema> Registry();
const Schema &GetSchema(Id id);
const Schema *FindSchema(std::string_view id);
const Column *FindColumn(const Schema &schema, std::string_view id);
const Column *FindModelColumn(const Schema &schema, int index);

inline constexpr int kMinWidth = 32;
inline constexpr int kMaxWidth = 1200;
struct ColumnPreference {
  std::string_view id;
  std::optional<bool> visible;
  std::optional<int> width;
};
struct PresentedColumn {
  const Column *column;
  int width;
  bool visible;
};
// Returned bindings refer to the supplied schema and retain its lifetime.
std::vector<PresentedColumn> ResolvePresentation(
    const Schema &schema, std::span<const ColumnPreference> preferences = {});
} // namespace perastage::tables
