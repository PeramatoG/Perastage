// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties/object_property_values.h"

#include "fixture_identifier_values.h"
#include "layer_identity.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>
#include <utility>

namespace perastage::object_properties {
namespace {
using scene_identity::ObjectKind;
using scene_identity::ObjectReference;

bool EditNode(MvrScene &scene, const ObjectReference &target, auto edit) {
  const auto find = [&](auto &nodes) {
    auto entry = nodes.find(target.uuid);
    return entry != nodes.end() && edit(entry->second);
  };
  switch (target.kind) {
  case ObjectKind::Fixture: return find(scene.fixtures);
  case ObjectKind::Truss: return find(scene.trusses);
  case ObjectKind::Support: return find(scene.supports);
  case ObjectKind::SceneObject: return find(scene.sceneObjects);
  case ObjectKind::Group: return false;
  }
  return false;
}
} // namespace

std::optional<FixtureAttribute> GetFixtureAttribute(std::string_view property) {
  if (property == "fixture.type_color") return FixtureAttribute::TypeColor;
  if (property == "fixture.color_filter") return FixtureAttribute::ColorFilter;
  if (property == "electrical.power") return FixtureAttribute::Power;
  if (property == "physical.weight") return FixtureAttribute::Weight;
  return {};
}

std::vector<ObjectReference> FixtureAttributeTargets(
    const MvrScene &scene, const ObjectReference &source, FixtureAttribute attribute) {
  if (source.kind != ObjectKind::Fixture) return {};
  const auto selected = scene.fixtures.find(source.uuid);
  if (selected == scene.fixtures.end()) return {};
  const auto &fixture = selected->second;
  if (attribute == FixtureAttribute::ColorFilter || fixture.typeName.empty()) return {source};
  std::vector<ObjectReference> targets;
  for (const auto &[uuid, candidate] : scene.fixtures) {
    if (candidate.typeName == fixture.typeName &&
        (attribute != FixtureAttribute::TypeColor || candidate.gdtfMode == fixture.gdtfMode))
      targets.push_back({ObjectKind::Fixture, uuid});
  }
  return targets;
}

bool ApplyFixtureAttribute(MvrScene &scene, const scene_access::Index &access,
    std::span<const ObjectReference> targets, FixtureAttribute attribute,
    const query::PropertyValue &value, const std::function<void()> &beforeChange) {
  const bool color = attribute == FixtureAttribute::ColorFilter || attribute == FixtureAttribute::TypeColor;
  const auto *hex = std::get_if<std::string>(&value);
  const auto *number = std::get_if<double>(&value);
  if (color) {
    if (!hex || hex->size() != 7 || hex->front() != '#' ||
        !std::ranges::all_of(std::string_view(*hex).substr(1), [](char c) {
          return std::string_view("0123456789ABCDEFabcdef").find(c) != std::string_view::npos;
        })) return false;
  } else if (!number || !std::isfinite(*number) || *number < 0 ||
             *number > std::numeric_limits<float>::max()) {
    return false;
  }
  if (targets.empty() || access.Validate(targets, false, false) ||
      std::ranges::any_of(targets, [&](const auto &target) {
        return target.kind != ObjectKind::Fixture || !scene.fixtures.contains(target.uuid);
      })) return false;
  const auto update = [&](Fixture &fixture, bool apply) {
    switch (attribute) {
    case FixtureAttribute::TypeColor:
      if (fixture.visualColorHex == *hex && fixture.visualColorState == FixtureProjectColorState::Present)
        return false;
      if (apply) {
        fixture.visualColorHex = *hex;
        fixture.visualColorState = FixtureProjectColorState::Present;
      }
      break;
    case FixtureAttribute::ColorFilter:
      if (fixture.mvrFixtureColorHex == *hex) return false;
      if (apply) fixture.mvrFixtureColorHex = *hex;
      break;
    case FixtureAttribute::Power:
      if (fixture.planningPowerOverrideW == static_cast<float>(*number)) return false;
      if (apply) fixture.SetPlanningPowerOverride(static_cast<float>(*number));
      break;
    case FixtureAttribute::Weight:
      if (fixture.weightKg == static_cast<float>(*number)) return false;
      if (apply) {
        fixture.weightKg = static_cast<float>(*number);
        fixture.physicalPropertiesSource = FixturePhysicalPropertiesSource::Manual;
        fixture.physicalPropertiesDirty = true;
      }
      break;
    }
    return true;
  };
  if (!std::ranges::any_of(targets, [&](const auto &target) {
        return update(scene.fixtures.at(target.uuid), false);
      })) return true;
  beforeChange();
  for (const auto &target : targets) update(scene.fixtures.at(target.uuid), true);
  return true;
}

bool EditFixtureId(MvrScene &scene, const scene_access::Index &access,
    const ObjectReference &target, int value, const std::function<void()> &beforeChange) {
  if (value < 0 || target.kind != ObjectKind::Fixture ||
      access.Validate(std::span(&target, 1), false, false)) return false;
  const auto fixture = scene.fixtures.find(target.uuid);
  if (fixture == scene.fixtures.end()) return false;
  auto &node = fixture->second;
  if (node.fixtureId != value) {
    beforeChange();
    node.fixtureId = value;
    if (value == 0 && !node.identifierSource) {
      node.fixtureIdText = "0";
      node.fixtureIdNumeric = 0;
    }
  }
  return true;
}

bool EditUnitNumber(MvrScene &scene, const scene_access::Index &access,
    const ObjectReference &target, int value, const std::function<void()> &beforeChange) {
  if (value < 0 || access.Validate(std::span(&target, 1), false, false)) return false;
  return EditNode(scene, target, [&](auto &node) {
    if (node.unitNumber == value &&
        (value != 0 || (node.identifierSource && node.identifierSource->unitNumberPresent))) return true;
    beforeChange();
    if (value == 0) {
      if (!node.identifierSource) {
        if constexpr (std::is_same_v<std::decay_t<decltype(node)>, Fixture>) {
          auto identifier = fixture_identity::Resolve(node);
          node.fixtureIdText = std::move(identifier.text);
          node.fixtureIdNumeric = identifier.numeric;
          node.identifierSource = MvrIdentifierSource{node.fixtureId};
        } else {
          node.identifierSource.emplace();
        }
      }
      node.identifierSource->unitNumberPresent = true;
    }
    node.unitNumber = value;
    return true;
  });
}

bool MoveToLayer(MvrScene &scene, const scene_access::Index &access,
    const scene_access::Flags &flags, const ObjectReference &target,
    const std::string &layer, const std::function<void()> &beforeChange) {
  return MoveBatchToLayer(scene, access, flags, std::span(&target, 1), layer, beforeChange);
}

bool MoveBatchToLayer(MvrScene &scene, const scene_access::Index &access,
    const scene_access::Flags &flags, std::span<const ObjectReference> targets,
    const std::string &layer, const std::function<void()> &beforeChange) {
  if (targets.empty() || !layerdomain::FindLayer(scene, layer) ||
      flags.locked.contains({query::OrganizationKind::Layer, layer}) ||
      access.Validate(targets, true, false)) return false;
  bool changed = false;
  for (const auto &target : targets)
    if (!EditNode(scene, target, [&](const auto &node) {
      changed |= node.layerUuid != layer;
      return true;
    })) return false;
  if (!changed) return true;
  beforeChange();
  for (const auto &target : targets)
    EditNode(scene, target, [&](auto &node) {
      if (node.layerUuid == layer) return true;

      const auto previous = node.layerUuid;
      if (auto old = scene.layers.find(previous); old != scene.layers.end())
        std::erase(old->second.childUUIDs, target.uuid);
      node.layerUuid = layer;
      node.layer = layerdomain::PresentationName(scene, layer);
      layerdomain::CommitLayerEdit(scene, node, previous);
      auto &children = scene.layers.at(layer).childUUIDs;
      if (std::ranges::find(children, target.uuid) == children.end()) children.push_back(target.uuid);
      return true;
    });
  return true;
}
} // namespace perastage::object_properties
