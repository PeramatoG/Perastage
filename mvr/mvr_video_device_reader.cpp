// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mvr_video_device_reader.h"

#include "archive_entry_path.h"
#include "mvr_fixture_addresses.h"
#include "mvr_identifier_preservation.h"
#include "mvr_source_structure_internal.h"

#include <algorithm>
#include <string_view>
#include <tinyxml2.h>

namespace mvr {
namespace {
using Element = tinyxml2::XMLElement;

bool ReadSources(const Element &parent, std::vector<MvrVideoSource> &sources,
                 const std::function<std::string(const std::string &)> &remap) {
  for (auto *element = parent.FirstChildElement("Source"); element;
       element = element->NextSiblingElement("Source")) {
    const std::string_view type = element->Attribute("type");
    constexpr MvrVideoSourceType types[] = {MvrVideoSourceType::Ndi,
        MvrVideoSourceType::File, MvrVideoSourceType::Citp, MvrVideoSourceType::CaptureDevice};
    const auto match = std::ranges::find_if(types, [type](auto option) {
      return type == MvrVideoSourceName(option);
    });
    if (match == std::end(types)) return false;
    std::string value = element->GetText() ? element->GetText() : "";
    if (*match == MvrVideoSourceType::File) {
      if (perastage::archive::IsUnsafeNormalizedEntryPath(value) || value.empty() ||
          value.find('\\') != std::string::npos) return false;
      value = remap(value);
    }
    sources.push_back({*match, element->Attribute("linkedGeometry"), std::move(value)});
  }
  return true;
}
} // namespace

std::optional<MvrVideoDevice> ReadEditableVideoDevice(Element &node,
    const std::string &uuid, MvrScene &scene,
    const std::function<std::string(const std::string &)> &remap) {
  constexpr std::string_view retained[] = {"ChildList", "Connections", "Alignments",
      "CustomCommands", "Overwrites", "FixtureTypeId"};
  if (node.Attribute("multipatch") || std::ranges::any_of(retained, [&](auto name) {
        return node.FirstChildElement(name.data()) != nullptr;
      })) return {};
  const std::string kind = node.Name();
  if (!source_structure::ValidateType(source_structure::Xml(node), kind, kind)) return {};

  MvrVideoDevice result;
  if (auto *sources = node.FirstChildElement("Sources"))
    if (!ReadSources(*sources, result.sources.emplace(), remap)) return {};
  if (auto *projections = node.FirstChildElement("Projections"))
    for (auto *entry = projections->FirstChildElement("Projection"); entry;
         entry = entry->NextSiblingElement("Projection")) {
      auto &projection = result.projections.emplace_back();
      if (!ReadSources(*entry, projection.sources, remap)) return {};
      for (auto *scale = entry->FirstChildElement("ScaleHandeling"); scale;
           scale = scale->NextSiblingElement("ScaleHandeling")) {
        const auto *value = scale->Attribute("Enum");
        if (!value) projection.scaling.emplace_back();
        else if (std::string_view(value) == "ScaleKeepRatio")
          projection.scaling.emplace_back(MvrProjectionScale::KeepRatio);
        else if (std::string_view(value) == "ScaleIgnoreRatio")
          projection.scaling.emplace_back(MvrProjectionScale::IgnoreRatio);
        else if (std::string_view(value) == "KeepSizeCenter")
          projection.scaling.emplace_back(MvrProjectionScale::KeepSizeCenter);
        else return {};
      }
    }
  for (auto [name, field] : {std::pair{"Function", &result.function},
                            std::pair{"GDTFSpec", &result.gdtfSpec},
                            std::pair{"GDTFMode", &result.gdtfMode}}) {
    if (auto *element = node.FirstChildElement(name)) {
      *field = element->GetText() ? element->GetText() : "";
      if (field == &result.gdtfSpec && !(*field)->empty()) **field = remap(**field);
    }
  }
  if (auto *shadow = node.FirstChildElement("CastShadow")) {
    bool value = false;
    if (shadow->QueryBoolText(&value) != tinyxml2::XML_SUCCESS) return {};
    result.castShadow = value;
  }
  for (auto [name, field] : {std::pair{"FixtureIDNumeric", &result.fixtureIdNumeric},
      std::pair{"UnitNumber", &result.unitNumber}, std::pair{"CustomId", &result.customId},
      std::pair{"CustomIdType", &result.customIdType}}) {
    if (node.FirstChildElement(name)) {
      *field = mvr_identifiers::ReadOptionalInteger(node, name);
      if (!*field) return {};
    }
  }
  Truss addresses;
  addresses.uuid = uuid;
  ReadTrussAddresses(node, addresses, scene);
  result.addresses = std::move(addresses.dmxAddresses);
  return result;
}
} // namespace mvr
