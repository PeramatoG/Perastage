// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "fixture_label_fields.h"
#include "fixture_identifier_values.h"
#include "mvrscene.h"
#include "units/units.h"
#include "uuidutils.h"
#include <charconv>
#include <cmath>

namespace fixture_labels {
struct Metadata {
  std::string manufacturer;
  int footprint = 0;
};

inline std::string Value(Field field, const Fixture &f, const MvrScene &scene,
                         Units::WeightUnitSystem units, const Metadata &metadata = {}) {
  switch (field) {
  case Field::Name: return f.instanceName.empty() ? f.uuid : f.instanceName;
  case Field::Id: return "ID: " + std::to_string(f.fixtureId);
  case Field::Address: return f.address;
  case Field::CanonicalId: return fixture_identity::Resolve(f).text;
  case Field::Unit:
    if (f.unitNumber || (f.identifierSource && f.identifierSource->unitNumberPresent))
      return std::to_string(f.unitNumber);
    break;
  case Field::Type: return f.typeName;
  case Field::Manufacturer: return metadata.manufacturer;
  case Field::Category: return f.category;
  case Field::Mode: return f.gdtfMode;
  case Field::Footprint:
    if (metadata.footprint > 0) return std::to_string(metadata.footprint);
    break;
  case Field::Layer:
    if (f.layerUuid.empty()) return f.layer;
    if (auto it = scene.layers.find(f.layerUuid); it != scene.layers.end()) return it->second.name;
    break;
  case Field::Class:
    if (auto it = scene.classes.find(f.classing); it != scene.classes.end()) return it->second.name.value_or("");
    break;
  case Field::Group:
    if (auto it = scene.groupObjects.find(f.parentGroupUuid); it != scene.groupObjects.end()) return it->second.name;
    break;
  case Field::Position:
    if (auto it = scene.positions.find(f.position); it != scene.positions.end()) return it->second;
    if (f.position.empty() || (f.position == f.positionName && !IsValidUuid(f.position))) return f.positionName;
    break;
  case Field::Focus:
    if (auto it = scene.sceneObjects.find(f.focus); it != scene.sceneObjects.end() &&
        it->second.kind == SceneObjectKind::FocusPoint) return it->second.name;
    break;
  case Field::Function: return f.function;
  case Field::Color: return f.mvrFixtureColorHex;
  case Field::Weight:
    if (std::isfinite(f.weightKg) && f.weightKg > 0)
      return Units::FormatWeightFromKilograms(f.weightKg, units, Units::ValueFormatContext::Label)
             + " " + Units::WeightUnitSuffix(units);
    break;
  case Field::Power:
    if (f.HasPlanningPower() && std::isfinite(f.powerConsumptionW) && f.powerConsumptionW >= 0) {
      char buffer[64];
      const auto number = std::to_chars(buffer, buffer + sizeof(buffer), f.powerConsumptionW);
      if (number.ec == std::errc{}) return std::string(buffer, number.ptr) + " W";
    }
    break;
  }
  return {};
}
} // namespace fixture_labels
