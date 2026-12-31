// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties/scene_properties.h"
#include "fixture_identifier_values.h"

#include "layer_identity.h"
#include "matrixutils.h"
#include "mvrscene.h"

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace perastage::query {
namespace {
using scene_identity::ObjectKind;
constexpr unsigned Mask(ObjectKind kind) { return 1u << static_cast<unsigned>(kind); }
constexpr auto F = Mask(ObjectKind::Fixture), T = Mask(ObjectKind::Truss),
               S = Mask(ObjectKind::Support), O = Mask(ObjectKind::SceneObject),
               G = Mask(ObjectKind::Group), L = 1u << 8, CDef = 1u << 9, PDef = 1u << 10;
constexpr auto sceneRows = F | T | S | O;
using VT = ValueType;
using D = Dimension;
using C = Category;
using P = Origin;
using A = Access;

constexpr PropertyDescriptor Provided(PropertyDescriptor property) {
  property.readSource = ReadSource::Provider;
  return property;
}

constexpr PropertyDescriptor kProperties[] = {
    Provided({"object.uuid", "UUID", VT::Text, D::None, C::Identity, P::Mvr, A::ReadOnly, O}),
    Provided({"video.edit_status", "Status", VT::Text, D::None, C::Identity, P::Computed, A::ReadOnly, O}),
    {"object.name", "Name", VT::Text, D::None, C::Identity, P::Mvr, A::Direct, sceneRows | G, false, {}, true},
    {"truss.function", "Function", VT::Text, D::None, C::Identity, P::Mvr, A::Direct, T, true, {}, true},
    {"fixture.function", "Function", VT::Text, D::None, C::Identity, P::Mvr, A::Direct, F, true, {}, true},
    {"fixture.focus.reference", "Focus Point", VT::Text, D::None,
     C::Organization, P::Mvr, A::Specialized, F, true},
    {"object.standard_type", "Type", VT::Text, D::None,
     C::Identity, P::Mvr, A::ReadOnly, O},
    Provided({"focus.link_count", "Linked fixtures", VT::Integer, D::None,
              C::Organization, P::Computed, A::ReadOnly, O}),
    Provided({"video.record_count", "Sources / Projections", VT::Integer, D::None,
              C::Resource, P::Mvr, A::ReadOnly, O}),
    Provided({"video.function", "Function", VT::Text, D::None,
              C::Resource, P::Mvr, A::ReadOnly, O}),
    Provided({"video.gdtf", "GDTF", VT::Text, D::None, C::Resource, P::Mvr, A::ReadOnly, O}),
    Provided({"video.mode", "Mode", VT::Text, D::None, C::Resource, P::Mvr, A::ReadOnly, O}),
    Provided({"video.addresses", "Addresses (Break / Address)", VT::Text, D::None, C::Patch, P::Mvr, A::ReadOnly, O}),
    Provided({"video.fixture_id", "Fixture ID", VT::Text, D::None, C::Identity, P::Mvr, A::ReadOnly, O}),
    Provided({"video.fixture_id_numeric", "Numeric Fixture ID", VT::Integer, D::None, C::Identity, P::Mvr, A::ReadOnly, O}),
    Provided({"video.unit_number", "Unit Number", VT::Integer, D::None, C::Identity, P::Mvr, A::ReadOnly, O}),
    Provided({"video.network_count", "Network assignments", VT::Integer, D::None, C::Patch, P::Mvr, A::ReadOnly, O}),
    {"fixture.id_text", "FixtureID", VT::Text, D::None, C::Identity, P::Mvr, A::ReadOnly, F},
    {"fixture.id_numeric", "FixtureIDNumeric", VT::Integer, D::None, C::Identity, P::Mvr, A::ReadOnly, F},
    {"fixture.id", "Fixture ID", VT::Integer, D::None, C::Identity, P::Mvr, A::Specialized, F},
    Provided({"fixture.type", "Type", VT::Text, D::None, C::Identity, P::Gdtf | P::Project, A::Specialized, F}),
    Provided({"support.id", "Support ID", VT::Integer, D::None, C::Identity, P::Computed, A::ReadOnly, S}),
    {"support.type", "MVR Function", VT::Text, D::None, C::Identity, P::Mvr, A::Direct, S, true, {}, true},
    Provided({"hoist.function", "Hoist function", VT::Text, D::None, C::Identity, P::Project, A::Specialized, S}),
    Provided({"hoist.motor", "Motor", VT::Text, D::None, C::Identity, P::Project | P::Gdtf, A::Specialized, S}),
    Provided({"hoist.dummy_preset", "Dummy Preset", VT::Text, D::None, C::Identity, P::Project, A::Specialized, S}),
    {"layer.reference", "Layer", VT::Reference, D::None,
     C::Organization, P::Mvr, A::Specialized, sceneRows | G, true, OrganizationKind::Layer},
    {"position.reference", "Hang Pos", VT::Reference, D::None,
     C::Organization, P::Mvr, A::Specialized, F | T | S, true, OrganizationKind::Position},
    {"group.reference", "Parent Group", VT::Reference, D::None,
     C::Organization, P::Mvr, A::Specialized, sceneRows | G, true, OrganizationKind::Group},
    {"class.reference", "Class", VT::Reference, D::None,
     C::Organization, P::Mvr, A::Specialized, sceneRows | G, true, OrganizationKind::Class},
    {"class.name", "Name", VT::Text, D::None, C::Organization, P::Mvr, A::Specialized, CDef, true},
    {"class.uuid", "UUID", VT::Text, D::None, C::Identity, P::Mvr, A::ReadOnly, CDef},
    Provided({"class.visible", "Visible", VT::Boolean, D::None, C::Appearance, P::Project, A::Session, CDef}),
    Provided({"class.editable", "Editable", VT::Boolean, D::None, C::Appearance, P::Project, A::Session, CDef}),
    Provided({"class.member_count", "Members", VT::Integer, D::None, C::Organization, P::Computed, A::ReadOnly, CDef}),
    {"position.name", "Name", VT::Text, D::None, C::Organization, P::Mvr, A::Specialized, PDef, true},
    {"position.uuid", "UUID", VT::Text, D::None, C::Identity, P::Mvr, A::ReadOnly, PDef},
    Provided({"position.visible", "Visible", VT::Boolean, D::None, C::Appearance, P::Project, A::Session, PDef}),
    Provided({"position.editable", "Editable", VT::Boolean, D::None, C::Appearance, P::Project, A::Session, PDef}),
    Provided({"position.member_count", "Members", VT::Integer, D::None, C::Organization, P::Computed, A::ReadOnly, PDef}),
    {"layer.name", "Layer", VT::Text, D::None, C::Organization, P::Mvr, A::Specialized, L},
    {"layer.color", "Color", VT::Color, D::None, C::Appearance, P::Project, A::Specialized, L, true},
    Provided({"layer.visible", "Visible", VT::Boolean, D::None, C::Appearance, P::Session, A::Session, L}),
    Provided({"layer.active", "Active layer", VT::Boolean, D::None, C::Organization, P::Session, A::Session, L}),
    Provided({"layer.editable", "Editable", VT::Boolean, D::None, C::Appearance, P::Session, A::Session, L}),
    Provided({"dmx.universe", "Universe", VT::Integer, D::None, C::Patch, P::Computed, A::Specialized, F, true}),
    Provided({"dmx.channel", "Channel", VT::Integer, D::None, C::Patch, P::Computed, A::Specialized, F, true}),
    {"dmx.mode", "Mode", VT::Text, D::None, C::Patch, P::Mvr, A::Specialized, F | S},
    Provided({"dmx.footprint", "Ch Count", VT::Integer, D::None, C::Patch, P::Gdtf, A::Specialized, F, true}),
    Provided({"resource.gdtf", "Model file", VT::Text, D::None, C::Resource, P::Mvr, A::Specialized, F | S, true}),
    Provided({"resource.model", "Model File", VT::Text, D::None,
              C::Resource, P::Mvr | P::Computed, A::Specialized, T | O, true}),
    {"transform.position.x", "Pos X", VT::Number, D::Distance,
     C::Transform, P::Mvr, A::Direct, sceneRows | G, false, {}, true},
    {"transform.position.y", "Pos Y", VT::Number, D::Distance,
     C::Transform, P::Mvr, A::Direct, sceneRows | G, false, {}, true},
    {"transform.position.z", "Pos Z", VT::Number, D::Distance,
     C::Transform, P::Mvr, A::Direct, sceneRows | G, false, {}, true},
    {"transform.rotation.roll", "Roll (X)", VT::Number, D::Angle,
     C::Transform, P::Computed, A::Specialized, sceneRows | G},
    {"transform.rotation.pitch", "Pitch (Y)", VT::Number, D::Angle,
     C::Transform, P::Computed, A::Specialized, sceneRows | G},
    {"transform.rotation.yaw", "Yaw (Z)", VT::Number, D::Angle,
     C::Transform, P::Computed, A::Specialized, sceneRows | G},
    Provided({"electrical.power", "Power (W)", VT::Number, D::Power,
              C::Physical, P::Gdtf | P::Project, A::Specialized, F, true}),
    Provided({"physical.weight", "Weight", VT::Number, D::Mass,
              C::Physical, P::Gdtf | P::Project, A::Specialized, F | T | S, true}),
    Provided({"physical.length", "Length", VT::Number, D::Distance,
              C::Physical, P::Gdtf | P::Project | P::Computed, A::Specialized, T, true}),
    Provided({"physical.width", "Width", VT::Number, D::Distance,
              C::Physical, P::Gdtf | P::Project | P::Computed, A::Specialized, T, true}),
    Provided({"physical.height", "Height", VT::Number, D::Distance,
              C::Physical, P::Gdtf | P::Project | P::Computed, A::Specialized, T, true}),
    Provided({"rigging.capacity", "Capacity", VT::Number, D::Mass,
              C::Physical, P::Project | P::Gdtf, A::Specialized, S, true}),
    Provided({"rigging.load", "Load", VT::Number, D::Mass,
              C::Physical, P::Project | P::Computed, A::Specialized, T | S, true}),
    Provided({"rigging.load_source", "Load source", VT::Text, D::None,
              C::Physical, P::Project | P::Computed, A::ReadOnly, T | S}),
    Provided({"rigging.capacity_source", "Capacity source", VT::Text, D::None,
              C::Physical, P::Project | P::Gdtf, A::ReadOnly, S}),
    Provided({"dmx.addresses", "Addresses (Break / Address)", VT::Text, D::None,
              C::Patch, P::Mvr, A::ReadOnly, S}),
    {"object.unit_number", "Unit Number", VT::Integer, D::None, C::Identity,
     P::Mvr, A::Specialized, sceneRows, true},
    {"support.chain_length", "Chain Length", VT::Number, D::Distance,
     C::Physical, P::Mvr, A::Specialized, S},
    Provided({"fixture.category", "Category", VT::Text, D::None,
              C::Identity, P::Gdtf | P::Project, A::Specialized, F}),
    Provided({"fixture.type_color", "Type Color", VT::Color, D::None,
              C::Appearance, P::Project | P::Computed, A::Specialized, F}),
    {"fixture.color_filter", "Color Filter", VT::Color, D::None,
     C::Appearance, P::Mvr, A::Specialized, F, true},
    Provided({"truss.manufacturer", "Manufacturer", VT::Text, D::None,
              C::Identity, P::Gdtf | P::Project, A::Specialized, T}),
    Provided({"truss.model", "Model", VT::Text, D::None, C::Identity, P::Gdtf | P::Project, A::Specialized, T}),
};

PropertyResult Number(double value) {
  return std::isfinite(value) ? PropertyResult{PropertyStatus::Value, value}
                              : PropertyResult{PropertyStatus::Invalid};
}

PropertyResult Reference(const MvrScene &scene, OrganizationKind kind,
                         const std::string &uuid, const std::string &legacy = {}) {
  if (kind == OrganizationKind::Layer) {
    if (const auto *layer = layerdomain::FindLayer(scene, uuid))
      return {PropertyStatus::Value, ReferenceValue{{kind, uuid}, layer->name}};
  } else if (kind == OrganizationKind::Position) {
    if (auto it = scene.positions.find(uuid); it != scene.positions.end())
      return {PropertyStatus::Value, ReferenceValue{{kind, uuid}, it->second}};
  } else if (kind == OrganizationKind::Class) {
    if (auto it = scene.classes.find(uuid); it != scene.classes.end())
      return {PropertyStatus::Value, ReferenceValue{{kind, uuid}, it->second.name.value_or("")}};
  } else if (auto it = scene.groupObjects.find(uuid); it != scene.groupObjects.end()) {
    return {PropertyStatus::Value, ReferenceValue{{kind, uuid}, it->second.name}};
  }
  return {PropertyStatus::Missing, {}, legacy};
}

template <class Entity> PropertyResult ReadRow(const MvrScene &scene,
                                              const Entity &row, std::string_view id) {
  if (id == "layer.reference")
    return Reference(scene, OrganizationKind::Layer, row.layerUuid, row.layer);
  if (id == "class.reference")
    return Reference(scene, OrganizationKind::Class, row.classing);
  if (id == "group.reference")
    return Reference(scene, OrganizationKind::Group, row.parentGroupUuid);
  const SceneRow view = [&] {
    if constexpr (std::is_same_v<Entity, GroupObject>) return SceneRow{row.name, row.transform};
    else return ProjectRow(row);
  }();
  if (id == "object.name") return {PropertyStatus::Value, std::string(view.name)};
  if (const auto axis = TranslationAxis(id)) return Number(view.worldTransform.o[*axis]);
  if (const auto component = RotationComponent(id))
    return HasFiniteBasis(view.worldTransform) ? Number(MatrixUtils::MatrixToEuler(view.worldTransform)[*component])
                                              : PropertyResult{PropertyStatus::Invalid};
  if constexpr (!std::is_same_v<Entity, GroupObject>) {
    if (id == "object.unit_number")
      return row.unitNumber || (row.identifierSource && row.identifierSource->unitNumberPresent)
          ? PropertyResult{PropertyStatus::Value, std::int64_t(row.unitNumber)}
          : PropertyResult{PropertyStatus::Missing};
  }
  if constexpr (std::is_same_v<Entity, SceneObject>) {
    if (id == "object.standard_type")
      return {PropertyStatus::Value, std::string(MvrSceneObjectType(row.kind))};
  }
  if constexpr (std::is_same_v<Entity, Fixture>) {
    if (id == "fixture.function") return {PropertyStatus::Value, row.function};
    if (id == "fixture.focus.reference") {
      if (row.focus.empty()) return {PropertyStatus::Missing};
      const auto point = scene.sceneObjects.find(row.focus);
      if (point == scene.sceneObjects.end() || point->second.kind != SceneObjectKind::FocusPoint)
        return {PropertyStatus::Missing, {}, row.focus};
      return {PropertyStatus::Value, row.focus};
    }
    if (id == "fixture.id_text")
      return {PropertyStatus::Value, fixture_identity::Resolve(row).text};
    if (id == "fixture.id_numeric")
      return {PropertyStatus::Value, std::int64_t(fixture_identity::Resolve(row).numeric)};
    if (id == "fixture.id")
      return {PropertyStatus::Value, static_cast<std::int64_t>(row.fixtureId)};
    if (id == "fixture.color_filter")
      return {row.mvrFixtureColorHex.empty() ? PropertyStatus::Missing : PropertyStatus::Value,
              row.mvrFixtureColorHex};
  }
  if constexpr (std::is_same_v<Entity, Fixture> || std::is_same_v<Entity, Truss> ||
                std::is_same_v<Entity, Support>) {
    if (id == "truss.function") return {PropertyStatus::Value, row.function};
    if (id == "position.reference")
      return Reference(scene, OrganizationKind::Position, row.position, row.positionName);
  }
  if constexpr (std::is_same_v<Entity, Support>) {
    if (id == "support.type")
      return {PropertyStatus::Value, row.function};
    if (id == "support.chain_length")
      return Number(row.chainLength);
  }
  if constexpr (std::is_same_v<Entity, Fixture> || std::is_same_v<Entity, Support>) {
    if (id == "dmx.mode")
      return {PropertyStatus::Value, row.gdtfMode};
  }
  return {PropertyStatus::Unsupported};
}
} // namespace

std::span<const PropertyDescriptor> Properties() { return kProperties; }

const PropertyDescriptor *FindProperty(std::string_view id) {
  const auto found = std::find_if(Properties().begin(), Properties().end(),
                                  [id](const auto &p) { return p.id == id; });
  return found == Properties().end() ? nullptr : &*found;
}

std::optional<int> TranslationAxis(std::string_view id) {
  if (id == "transform.position.x") return 0;
  if (id == "transform.position.y") return 1;
  if (id == "transform.position.z") return 2;
  return std::nullopt;
}

std::optional<int> RotationComponent(std::string_view property) {
  if (property == "transform.rotation.yaw") return 0;
  if (property == "transform.rotation.pitch") return 1;
  if (property == "transform.rotation.roll") return 2;
  return std::nullopt;
}

bool HasFiniteBasis(const Matrix &matrix) {
  const auto finite = [](const auto &column) {
    return std::ranges::all_of(column, [](float value) { return std::isfinite(value); });
  };
  return finite(matrix.u) && finite(matrix.v) && finite(matrix.w);
}

bool AppliesTo(const PropertyDescriptor &property, ObjectKind kind) {
  return (property.kinds & Mask(kind)) != 0;
}

SceneRow ProjectRow(const Fixture &row) { return {row.instanceName, row.transform}; }
SceneRow ProjectRow(const Truss &row) { return {row.name, row.transform}; }
SceneRow ProjectRow(const Support &row) { return {row.name, row.transform}; }
SceneRow ProjectRow(const SceneObject &row) { return {row.name, row.transform}; }

PropertyResult ReadProperty(const MvrScene &scene, const EntityReference &entity,
                            std::string_view property) {
  const auto *definition = FindProperty(property);
  return definition ? ReadProperty(scene, entity, *definition)
                    : PropertyResult{PropertyStatus::UnknownProperty};
}

PropertyResult ReadProperty(const MvrScene &scene, const EntityReference &entity,
                            const PropertyDescriptor &definition) {
  const auto property = definition.id;
  if (const auto *ref = std::get_if<OrganizationReference>(&entity)) {
    if (ref->kind == OrganizationKind::Class || ref->kind == OrganizationKind::Position) {
      const bool isClass = ref->kind == OrganizationKind::Class;
      if (!(definition.kinds & (isClass ? CDef : PDef)))
        return {PropertyStatus::NotApplicable};
      const auto resolved = Reference(scene, ref->kind, ref->uuid);
      if (resolved.status != PropertyStatus::Value)
        return {PropertyStatus::EntityNotFound};
      if (definition.readSource == ReadSource::Provider)
        return {PropertyStatus::Unsupported};
      if (property.ends_with(".uuid"))
        return {PropertyStatus::Value, ref->uuid};
      if (isClass && !scene.classes.at(ref->uuid).name)
        return {PropertyStatus::Missing};
      return {PropertyStatus::Value, std::get<ReferenceValue>(resolved.value).name};
    }
    if (ref->kind != OrganizationKind::Layer)
      return {PropertyStatus::NotApplicable};
    const auto it = scene.layers.find(ref->uuid);
    if (it == scene.layers.end())
      return {PropertyStatus::EntityNotFound};
    if (!(definition.kinds & L))
      return {PropertyStatus::NotApplicable};
    if (definition.readSource == ReadSource::Provider)
      return {PropertyStatus::Unsupported};
    if (property == "layer.name")
      return {PropertyStatus::Value, it->second.name};
    if (property == "layer.color")
      return {it->second.color.empty() ? PropertyStatus::Missing : PropertyStatus::Value,
              it->second.color};
    return {PropertyStatus::Unsupported};
  }

  return ReadProperty(scene, std::get<scene_identity::ObjectReference>(entity), definition);
}

PropertyResult ReadProperty(const MvrScene &scene, const scene_identity::ObjectReference &ref,
                            const PropertyDescriptor &definition) {
  const auto property = definition.id;
  const auto read = [&](const auto &rows) -> PropertyResult {
    const auto it = rows.find(ref.uuid);
    if (it == rows.end()) {
      const bool known = scene.fixtures.contains(ref.uuid) || scene.trusses.contains(ref.uuid) ||
                         scene.supports.contains(ref.uuid) || scene.sceneObjects.contains(ref.uuid) ||
                         scene.groupObjects.contains(ref.uuid) || scene.layers.contains(ref.uuid) ||
                         scene.positions.contains(ref.uuid) || scene.classes.contains(ref.uuid);
      return {known ? PropertyStatus::KindMismatch : PropertyStatus::EntityNotFound};
    }
    if (!(definition.kinds & Mask(ref.kind)))
      return {PropertyStatus::NotApplicable};
    if (definition.readSource == ReadSource::Provider)
      return {PropertyStatus::Unsupported};
    return ReadRow(scene, it->second, property);
  };
  switch (ref.kind) {
  case ObjectKind::Fixture: return read(scene.fixtures);
  case ObjectKind::Truss: return read(scene.trusses);
  case ObjectKind::Support: return read(scene.supports);
  case ObjectKind::SceneObject: return read(scene.sceneObjects);
  case ObjectKind::Group: return read(scene.groupObjects);
  }
  return {PropertyStatus::NotApplicable};
}
} // namespace perastage::query
