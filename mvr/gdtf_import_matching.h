/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include "gdtf_catalog_matcher.h"

#include <algorithm>
#include "gdtf_mode_identity.h"
#include <string>

namespace mvr {
namespace gdtf_import_matching {

struct AutomaticMatchEvidence {
  std::string displayTypeKey;
  std::string resolvedFixtureName;
  std::string requestedFixtureName;
  std::string manufacturer;
  std::string fixtureTypeId;
  std::string modeName;
  int footprint = 0;
};

// Identifies an explicit catalog replacement independently of imported labels.
inline std::string BuildSelectedReplacementIdentity(
    const std::string &catalogRevisionId, const std::string &modeName) {
  if (catalogRevisionId.empty())
    return {};
  return std::to_string(catalogRevisionId.size()) + ":" + catalogRevisionId +
         std::to_string(modeName.size()) + ":" + modeName;
}

// Normalizes path separators before deriving a fixture identity from GDTFSpec.
inline std::string NormalizeGdtfSpecSeparators(std::string gdtfSpec) {
  std::replace(gdtfSpec.begin(), gdtfSpec.end(), '\\', '/');
  return gdtfSpec;
}

// Extracts the most useful fixture name candidate from an MVR GDTFSpec value.
inline std::string ExtractFixtureNameFromGdtfSpec(const std::string &gdtfSpec) {
  const std::string normalized =
      gdtf_catalog_matcher::TrimFixtureIdentity(NormalizeGdtfSpecSeparators(gdtfSpec));
  if (normalized.empty())
    return {};
  auto stem = normalized;
  const auto separator = stem.find('@');
  if (gdtf_catalog_matcher::ToLowerAscii(stem).ends_with(".gdtf"))
    stem.resize(stem.size() - 5);
  const auto slash = stem.rfind('/', separator);
  if (slash != std::string::npos && (separator != std::string::npos ||
      gdtf_catalog_matcher::ToLowerAscii(normalized).ends_with(".gdtf")))
    stem.erase(0, slash + 1);
  return gdtf_catalog_matcher::TrimFixtureIdentity(stem);
}

// Selects the original MVR fixture identity to use for automatic GDTF matching.
inline std::string SelectRequestedFixtureName(const std::string &rawFixtureNodeName,
                                              const std::string &rawGdtfSpec) {
  const std::string fixtureNodeName =
      gdtf_catalog_matcher::TrimFixtureIdentity(rawFixtureNodeName);
  if (!fixtureNodeName.empty())
    return fixtureNodeName;
  return ExtractFixtureNameFromGdtfSpec(rawGdtfSpec);
}

// Selects a stable fixture type name when the referenced GDTF file is unavailable.
inline std::string SelectFallbackFixtureTypeName(const std::string &rawFixtureNodeName,
                                                 const std::string &rawGdtfSpec) {
  const std::string specFixtureName = ExtractFixtureNameFromGdtfSpec(rawGdtfSpec);
  if (!specFixtureName.empty())
    return specFixtureName;
  return gdtf_catalog_matcher::TrimFixtureIdentity(rawFixtureNodeName);
}

// Builds catalog evidence with the resolved GDTF identity as authoritative.
inline gdtf_catalog_matcher::GdtfDownloadRequest BuildDownloadRequest(
    const std::string &fixtureNodeAlias, const std::string &resolvedFixtureTypeName,
    const std::string &requestedMode, const std::string &resolvedManufacturer,
    int requestedFootprint, const std::string &fixtureTypeId = {}) {
  gdtf_catalog_matcher::GdtfDownloadRequest request;
  const std::string authoritative =
      gdtf_catalog_matcher::TrimFixtureIdentity(resolvedFixtureTypeName);
  if (!authoritative.empty())
    request.authoritativeFixtureNames.push_back(authoritative);
  const std::string alias =
      gdtf_catalog_matcher::TrimFixtureIdentity(fixtureNodeAlias);
  request.authoritativeIdentityIsPlaceholder =
      gdtf_catalog_matcher::IsGenericFixtureIdentity(authoritative);
  if (!alias.empty() && alias != authoritative) {
    request.diagnosticAliases.push_back(alias);
    if (authoritative.empty()) {
      request.authoritativeFixtureNames.push_back(alias);
    } else if (request.authoritativeIdentityIsPlaceholder) {
      request.secondaryAliases.push_back(alias);
    }
  }
  request.requestedMode = requestedMode;
  request.manufacturer =
      gdtf_catalog_matcher::TrimFixtureIdentity(resolvedManufacturer);
  // Console references can encode both product and mode without a package.
  const auto at = authoritative.find('@');
  if (at != std::string::npos && at > 0 && at + 1 < authoritative.size()) {
    const auto maker = authoritative.substr(0, at);
    auto model = authoritative.substr(at + 1, authoritative.find('@', at + 1) - at - 1);
    const auto makerKey = gdtf_catalog_matcher::NormalizeForGdtfMatch(maker);
    request.internalComponent = makerKey == "fixtureinternalparts" ||
        gdtf_catalog_matcher::ToLowerAscii(model).ends_with("_mc");
    if (gdtf_catalog_matcher::IsUnknownManufacturer(request.manufacturer))
      request.manufacturer = makerKey == "etcfixtures" ? "ETC" : maker;
    const auto lower = gdtf_catalog_matcher::ToLowerAscii(model);
    for (const auto suffix : {"_extended_rgbw_16b", "_rgb_pro", "_extended"}) {
      if (!lower.ends_with(suffix))
        continue;
      const auto cut = lower.size() - std::string(suffix).size();
      request.embeddedMode = model.substr(cut + 1);
      model.resize(cut);
      break;
    }
    if (makerKey == "generic" && (lower == "led_rgb_8b" || lower == "led_rgbw_16b")) {
      request.embeddedMode = model.substr(4);
      model = lower == "led_rgb_8b" ? "LED RGB8" : "RGBW 16bit";
      request.genericColour = true;
    }
    if (makerKey == "showtec" && lower.starts_with("infinity_") && lower.ends_with("_profile_rgb_pro"))
      model.resize(model.size() - std::string("_Profile").size());
    request.authoritativeFixtureNames = {model};
    if (request.requestedMode.empty())
      request.requestedMode = request.embeddedMode;
  }
  request.requestedFootprint = requestedFootprint;
  request.fixtureTypeId = fixtureTypeId;
  return request;
}

// Builds the exact domain request used by automatic MVR catalog matching.
inline gdtf_catalog_matcher::GdtfDownloadRequest BuildDownloadRequest(
    const AutomaticMatchEvidence &evidence) {
  auto request = BuildDownloadRequest(
      evidence.requestedFixtureName, evidence.resolvedFixtureName,
      evidence.modeName, evidence.manufacturer, evidence.footprint,
      evidence.fixtureTypeId);
  request.displayTypeKey = evidence.displayTypeKey;
  request.resolvedFixtureName = evidence.resolvedFixtureName;
  return request;
}

} // namespace gdtf_import_matching
} // namespace mvr
