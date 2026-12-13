// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <array>
#include <optional>
#include <string_view>

namespace fixture_labels {
enum class Field {
  Name, Id, Address, CanonicalId, Unit, Type, Manufacturer, Category, Mode,
  Footprint, Layer, Class, Group, Position, Focus, Function, Color, Weight, Power
};
enum class Section { Identity, Dmx, Organization, Technical };
struct Definition {
  Field field;
  std::string_view key;
  const char *label;
  Section section;
};
// Names are translated by the editor. Keys alone are persisted.
constexpr const char *FixtureLabelTitle(const char *name) { return name; }
inline constexpr Definition registry[] = {
  {Field::Name, "name", FixtureLabelTitle("Fixture Name"), Section::Identity},
  {Field::Id, "fixtureId", FixtureLabelTitle("Fixture ID"), Section::Identity},
  {Field::Address, "address", FixtureLabelTitle("DMX Address"), Section::Dmx},
  {Field::CanonicalId, "mvrFixtureId", FixtureLabelTitle("MVR Fixture ID"), Section::Identity},
  {Field::Unit, "unitNumber", FixtureLabelTitle("Unit Number"), Section::Identity},
  {Field::Type, "fixtureType", FixtureLabelTitle("Fixture Type"), Section::Identity},
  {Field::Manufacturer, "manufacturer", FixtureLabelTitle("Manufacturer"), Section::Identity},
  {Field::Category, "category", FixtureLabelTitle("Category"), Section::Identity},
  {Field::Mode, "mode", FixtureLabelTitle("DMX Mode"), Section::Dmx},
  {Field::Footprint, "footprint", FixtureLabelTitle("DMX Footprint"), Section::Dmx},
  {Field::Layer, "layer", FixtureLabelTitle("Layer"), Section::Organization},
  {Field::Class, "class", FixtureLabelTitle("Class"), Section::Organization},
  {Field::Group, "group", FixtureLabelTitle("Group"), Section::Organization},
  {Field::Position, "position", FixtureLabelTitle("Hang Position"), Section::Organization},
  {Field::Focus, "focus", FixtureLabelTitle("Focus Point"), Section::Organization},
  {Field::Function, "function", FixtureLabelTitle("Function"), Section::Technical},
  {Field::Color, "colorFilter", FixtureLabelTitle("Color Filter"), Section::Technical},
  {Field::Weight, "weight", FixtureLabelTitle("Weight"), Section::Technical},
  {Field::Power, "power", FixtureLabelTitle("Power Consumption"), Section::Technical},
};
inline constexpr int count = std::size(registry);
inline constexpr std::array legacy{Field::Name, Field::Id, Field::Address};
constexpr int Index(Field field) { return static_cast<int>(field); }
constexpr const Definition &Describe(int index) {
  for (const auto &entry : registry)
    if (Index(entry.field) == index) return entry;
  throw "Invalid fixture label field";
}
constexpr std::optional<int> Find(std::string_view key) {
  for (const auto &entry : registry)
    if (entry.key == key) return Index(entry.field);
  return {};
}
} // namespace fixture_labels
