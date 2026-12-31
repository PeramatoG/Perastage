#pragma once

#include "gdtf_power_reader.h"

#include <set>
#include <tinyxml2.h>

namespace gdtf {
// Conservative shared write target: never manufactures connector/topology data.
// Multiple authored consumers or instances of an input subtree are unsafe.
template <typename Element>
inline Element *FindPowerWriteTarget(Element *fixtureType, const char *&attribute) {
  attribute = nullptr;
  if (!fixtureType) return nullptr;
  auto *root = fixtureType->Parent() ? fixtureType->Parent()->ToElement() : nullptr;
  const std::string_view version = root && root->Attribute("DataVersion") ? root->Attribute("DataVersion") : "";
  if (root && version != "1.0" && version != "1.1" && version != "1.2") return nullptr;
  std::vector<Element *> consumers;
  std::set<std::string> referenceTargets;
  std::set<std::string> consumerAncestors;
  auto visit = [&](auto &&self, Element *node) -> void {
    if (!node) return;
    if (std::string(node->Name()) == "GeometryReference" && node->Attribute("Geometry"))
      referenceTargets.insert(node->Attribute("Geometry"));
    if (std::string(node->Name()) == "WiringObject" &&
        node->Attribute("ComponentType", "Consumer")) {
      consumers.push_back(node);
      for (auto *ancestor = node; ancestor; ancestor = ancestor->Parent() ? ancestor->Parent()->ToElement() : nullptr)
        if (ancestor->Attribute("Name")) consumerAncestors.insert(ancestor->Attribute("Name"));
    }
    for (auto *child = node->FirstChildElement(); child;
         child = child->NextSiblingElement()) self(self, child);
  };
  auto *geometries = fixtureType->FirstChildElement("Geometries");
  if (geometries && geometries->NextSiblingElement("Geometries")) return nullptr;
  visit(visit, geometries);
  bool instancedConsumer = false;
  for (const auto &name : referenceTargets)
    if (consumerAncestors.count(name)) instancedConsumer = true;
  if (consumers.size() > 1 || instancedConsumer) return nullptr;
  auto *physical = fixtureType->FirstChildElement("PhysicalDescriptions");
  if (physical && physical->NextSiblingElement("PhysicalDescriptions")) return nullptr;
  auto *properties = physical ? physical->FirstChildElement("Properties") : nullptr;
  if (properties && properties->NextSiblingElement("Properties")) return nullptr;
  auto *power = properties ? properties->FirstChildElement("PowerConsumption") : nullptr;
  // Two independent declarations cannot be corrected by one field.
  if (!consumers.empty()) {
    if (power || (root && version != "1.2")) return nullptr;
    attribute = "ElectricalPayLoad";
    return consumers.front();
  }
  if (power && !power->NextSiblingElement("PowerConsumption") &&
      power->Attribute("Connector") && !power->Attribute("value") &&
      !power->Attribute("PowerConsumption")) {
    const std::string_view connector = power->Attribute("Connector");
    if (connector.find_first_not_of(" ") != std::string_view::npos &&
        connector.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789#%()*+-/:;<=>@_` \"'") == std::string_view::npos) {
      attribute = "Value";
      return power;
    }
  }
  attribute = nullptr;
  return nullptr;
}
} // namespace gdtf
