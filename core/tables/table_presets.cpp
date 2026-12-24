// This file is part of Perastage. License: GPL-3.0-or-later.
#include "tables/table_presentation_settings.h"

#include <algorithm>
#include <array>

namespace perastage::tables {
namespace {
using namespace std::literals;
constexpr const char *TableLabel(const char *label) { return label; }

constexpr auto fixtureEssential = std::array{
    "fixture.id"sv, "object.name"sv, "fixture.type"sv, "dmx.universe"sv,
    "dmx.channel"sv, "position.name"sv};
constexpr auto fixturePatch = std::array{
    "fixture.id"sv, "object.name"sv, "fixture.type"sv, "dmx.universe"sv,
    "dmx.channel"sv, "dmx.mode"sv, "dmx.footprint"sv};
constexpr auto transform = std::array{
    "transform.position.x"sv, "transform.position.y"sv, "transform.position.z"sv,
    "transform.rotation.roll"sv, "transform.rotation.pitch"sv, "transform.rotation.yaw"sv};
constexpr auto fixtureGeometry = std::array{
    "fixture.id"sv, "object.name"sv, transform[0], transform[1], transform[2],
    transform[3], transform[4], transform[5]};
constexpr auto fixtureOrganization = std::array{
    "fixture.id"sv, "object.name"sv, "layer.name"sv, "position.name"sv,
    "class.reference"sv, "group.reference"sv, "fixture.category"sv, "fixture.focus.reference"sv};
constexpr auto fixtureTechnical = std::array{
    "fixture.id"sv, "object.name"sv, "fixture.type"sv, "dmx.mode"sv, "dmx.footprint"sv,
    "electrical.power"sv, "physical.weight"sv, "fixture.category"sv};
constexpr auto trussEssential = std::array{
    "object.name"sv, "truss.manufacturer"sv, "truss.model"sv, "physical.length"sv,
    "position.name"sv};
constexpr auto trussGeometry = std::array{
    "object.name"sv, transform[0], transform[1], transform[2], transform[3],
    transform[4], transform[5], "physical.length"sv, "physical.width"sv,
    "physical.height"sv};
constexpr auto trussOrganization = std::array{"object.name"sv, "layer.name"sv, "position.name"sv,
                                                "class.reference"sv, "group.reference"sv};
constexpr auto trussTechnical = std::array{
    "object.name"sv, "truss.manufacturer"sv, "truss.model"sv, "physical.length"sv,
    "physical.width"sv, "physical.height"sv, "physical.weight"sv, "rigging.load"sv};
constexpr auto supportEssential = std::array{
    "support.id"sv, "object.name"sv, "support.type"sv, "position.name"sv,
    "rigging.capacity"sv, "rigging.load"sv};
constexpr auto supportGeometry = std::array{
    "support.id"sv, "object.name"sv, transform[0], transform[1], transform[2],
    transform[3], transform[4], transform[5], "support.chain_length"sv};
constexpr auto supportOrganization = std::array{
    "support.id"sv, "object.name"sv, "layer.name"sv, "position.name"sv, "hoist.function"sv,
    "class.reference"sv, "group.reference"sv};
constexpr auto supportTechnical = std::array{
    "support.id"sv, "object.name"sv, "support.type"sv, "hoist.function"sv,
    "hoist.motor"sv, "hoist.dummy_preset"sv, "support.chain_length"sv,
    "rigging.capacity"sv, "physical.weight"sv, "rigging.load"sv};
constexpr auto objectEssential = std::array{"object.name"sv, "layer.name"sv, "resource.model"sv};
constexpr auto objectGeometry = std::array{
    "object.name"sv, transform[0], transform[1], transform[2], transform[3],
    transform[4], transform[5]};
constexpr auto objectOrganization = std::array{"object.name"sv, "layer.name"sv,
                                                 "class.reference"sv, "group.reference"sv};
constexpr auto layersEssential = std::array{"layer.active"sv, "layer.visible"sv, "layer.editable"sv, "layer.name"sv};

constexpr FactoryPreset fixtures[] = {
    {"essential", TableLabel("Essential"), fixtureEssential},
    {"patch", TableLabel("Patch"), fixturePatch},
    {"geometry", TableLabel("Geometry"), fixtureGeometry},
    {"organization", TableLabel("Organization"), fixtureOrganization},
    {"technical", TableLabel("Technical"), fixtureTechnical},
};
constexpr FactoryPreset trusses[] = {
    {"essential", TableLabel("Essential"), trussEssential},
    {"geometry", TableLabel("Geometry"), trussGeometry},
    {"organization", TableLabel("Organization"), trussOrganization},
    {"technical", TableLabel("Technical / Rigging"), trussTechnical},
};
constexpr FactoryPreset supports[] = {
    {"essential", TableLabel("Essential"), supportEssential},
    {"geometry", TableLabel("Geometry"), supportGeometry},
    {"organization", TableLabel("Organization"), supportOrganization},
    {"technical", TableLabel("Technical / Rigging"), supportTechnical},
};
constexpr FactoryPreset objects[] = {
    {"essential", TableLabel("Essential"), objectEssential},
    {"geometry", TableLabel("Geometry"), objectGeometry},
    {"organization", TableLabel("Organization"), objectOrganization},
};
constexpr auto entityOrganization = std::array{"object.name"sv, "layer.reference"sv,
                                                 "class.reference"sv, "group.reference"sv};
constexpr FactoryPreset entities[] = {
    {"geometry", TableLabel("Geometry"), objectGeometry},
    {"organization", TableLabel("Organization"), entityOrganization},
};
constexpr FactoryPreset layers[] = {
    {"essential", TableLabel("Essential"), layersEssential},
};

std::span<const FactoryPreset> CompactPresets(std::string_view key) {
  if (key == "fixtures") return fixtures;
  if (key == "trusses") return trusses;
  if (key == "supports") return supports;
  if (key == "scene_objects") return objects;
  if (key == "focus_points" || key == "video_devices") return entities;
  if (key == "layers") return layers;
  return {};
}
} // namespace

std::vector<FactoryPreset> FactoryPresets(const Schema &schema) {
  std::vector<FactoryPreset> result{{kDefaultPreset, TableLabel("Default"), {}},
                                    {kAllPreset, TableLabel("All"), {}}};
  if (!schema.essential.empty())
    result.push_back({"essential", TableLabel("Essential"), schema.essential});
  for (const auto &preset : CompactPresets(schema.key)) {
    if (std::all_of(preset.visible.begin(), preset.visible.end(),
                    [&](auto id) { return FindColumn(schema, id); }))
      result.push_back(preset);
  }
  return result;
}

ColumnLayout FactoryLayout(const Schema &schema, const FactoryPreset &preset) {
  if (preset.id == kDefaultPreset)
    return NormalizeLayout(schema, {});
  ColumnLayout columns;
  for (const auto id : preset.visible)
    columns.push_back({std::string(id), true, {}});
  for (const auto &column : schema.columns)
    if (std::find(preset.visible.begin(), preset.visible.end(), column.id) == preset.visible.end())
      columns.push_back({column.id, preset.id == kAllPreset, {}});
  return NormalizeLayout(schema, columns);
}
} // namespace perastage::tables
