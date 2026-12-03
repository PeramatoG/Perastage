// This file is part of Perastage. License: GPL-3.0-or-later.
#include "organization/scene_access_persistence.h"

#include "uuidutils.h"
#include <json.hpp>

#include <algorithm>
#include <array>
#include <vector>

namespace perastage::scene_access {
namespace {

using Json = nlohmann::json;
constexpr unsigned kVersion = 1;
constexpr std::array kKinds{
    std::pair{OrganizationKind::Layer, "layer"},
    std::pair{OrganizationKind::Class, "class"},
    std::pair{OrganizationKind::Group, "group"},
    std::pair{OrganizationKind::Position, "position"},
};

Json EncodeScopes(const Scopes &scopes, bool visibility) {
  std::vector<std::pair<std::string_view, std::string_view>> values;
  for (const auto &scope : scopes) {
    if (visibility && scope.kind == OrganizationKind::Layer)
      continue;
    const auto kind = std::ranges::find_if(kKinds, [&](const auto &item) {
      return item.first == scope.kind;
    });
    if (kind != kKinds.end() && IsValidUuid(scope.uuid))
      values.emplace_back(kind->second, scope.uuid);
  }
  std::sort(values.begin(), values.end());
  auto array = Json::array();
  for (const auto &[kind, uuid] : values)
    array.push_back({{"kind", std::string(kind)}, {"uuid", std::string(uuid)}});
  return array;
}

MetadataStatus DecodeScopes(const Json &array, Scopes &scopes, bool visibility) {
  if (!array.is_array())
    return MetadataStatus::Malformed;
  for (const auto &entry : array) {
    if (!entry.is_object() || !entry.contains("kind") || !entry.contains("uuid") ||
        !entry.at("kind").is_string() || !entry.at("uuid").is_string())
      return MetadataStatus::Malformed;
    const auto &kindName = entry.at("kind").get_ref<const std::string &>();
    const auto &uuid = entry.at("uuid").get_ref<const std::string &>();
    const auto kind = std::ranges::find_if(kKinds, [&](const auto &item) {
      return kindName == item.second;
    });
    if (kind == kKinds.end())
      return MetadataStatus::Unsupported;
    if (!IsValidUuid(uuid) || (visibility && kind->first == OrganizationKind::Layer))
      return MetadataStatus::Malformed;
    scopes.insert({kind->first, uuid});
  }
  return MetadataStatus::Ok;
}

} // namespace

std::string EncodeProjectFlags(const Flags &flags) {
  return Json{{"version", kVersion},
              {"hidden", EncodeScopes(flags.hidden, true)},
              {"locked", EncodeScopes(flags.locked, false)}}.dump();
}

DecodedMetadata DecodeProjectFlags(std::string_view metadata) {
  const auto json = Json::parse(metadata, nullptr, false);
  if (!json.is_object() || !json.contains("version") ||
      !json.at("version").is_number_integer())
    return {MetadataStatus::Malformed, {}};
  if (json.at("version") != kVersion)
    return {MetadataStatus::Unsupported, {}};
  if (!json.contains("hidden") || !json.contains("locked"))
    return {MetadataStatus::Malformed, {}};
  Flags flags;
  const auto hidden = DecodeScopes(json.at("hidden"), flags.hidden, true);
  if (hidden != MetadataStatus::Ok)
    return {hidden, {}};
  const auto locked = DecodeScopes(json.at("locked"), flags.locked, false);
  if (locked != MetadataStatus::Ok)
    return {locked, {}};
  return {MetadataStatus::Ok, std::move(flags)};
}

} // namespace perastage::scene_access
