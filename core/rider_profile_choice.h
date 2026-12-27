// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "../mvr/gdtf_catalog_matcher.h"
#include <algorithm>
#include <cctype>
#include <string_view>

namespace rider_fixture_resolution {
// Only collapse an explicit lens angle, never a missing angle.
inline std::string ModelKey(const std::string &name) {
  auto key = mvr::gdtf_catalog_matcher::NormalizeForGdtfMatch(name);
  for (const std::string_view suffix : {"degrees", "degree", "deg", "\xC2\xB0"}) {
    if (key.size() > suffix.size() && key.ends_with(suffix) &&
        std::isdigit(static_cast<unsigned char>(key[key.size() - suffix.size() - 1]))) {
      key.erase(key.size() - suffix.size());
      break;
    }
  }
  return key;
}

// The shared ranker has already applied catalog availability and revision
// policy. Text has no authoritative imported mode, patch or package UUID.
inline int TextEvidence(const std::string &alias,
                        const mvr::gdtf_catalog_matcher::RankedCandidate &candidate,
                        mvr::gdtf_catalog_matcher::MatchingPolicy policy) {
  using namespace mvr::gdtf_catalog_matcher;
  auto requested = ModelKey(alias);
  const auto maker = NormalizeForGdtfMatch(candidate.manufacturer);
  auto model = ModelKey(candidate.fixtureName);
  if (candidate.rid.empty() || model.empty() || requested.empty())
    return 0;
  const auto numeric = ComputeNumericTokenCompatibility(
      BuildCanonicalFixtureModel(candidate.fixtureName, candidate.manufacturer),
      BuildCanonicalFixtureModel(alias));
  if (numeric == NumericTokenCompatibility::Different)
    return 0;
  if (policy.acceptance == Acceptance::Strict || !policy.preselect)
    return candidate.modelSafe ? 1 : 0;
  if (model == requested || maker + model == requested)
    return 4;
  if (!maker.empty() && requested.starts_with(maker)) {
    requested.erase(0, maker.size());
    if (model.starts_with(maker))
      model.erase(0, maker.size());
    // Accept a single alphabetic product-family prefix only before a
    // distinctive, otherwise complete model, never a partial word.
    const auto split = candidate.fixtureName.find(' ');
    if (split != std::string::npos && requested.size() >= 6) {
      const auto family = NormalizeForGdtfMatch(candidate.fixtureName.substr(0, split));
      if (family.size() >= 4 && family.find_first_not_of("abcdefghijklmnopqrstuvwxyz") == family.npos &&
          family != "mini" && family != "micro" && family != "super" &&
          NormalizeForGdtfMatch(candidate.fixtureName.substr(split + 1)).starts_with(requested))
        model = NormalizeForGdtfMatch(candidate.fixtureName.substr(split + 1));
    }
    for (const auto *variant : {"rgbw", "rgba", "mkii", "mkiii", "mkiv"})
      if (requested.ends_with(variant) && !model.ends_with(variant))
        return 0;
    if (requested.size() >= 5 && model.starts_with(requested)) {
      const auto suffix = model.substr(requested.size());
      if (suffix.empty()) return 4;
      if (suffix == "mkii" || suffix == "rgbw" || suffix == "rgba") return 2;
      if (suffix == "fwrgbw" || suffix == "fwrgba") return 1;
      return 0;
    }
  }
  return candidate.modelSafe ? 3 : 0;
}

inline std::string PreferredMode(
    const std::vector<mvr::gdtf_catalog_matcher::GdtfCatalogModeCandidate> &modes,
    bool requireFootprint = false) {
  std::string selected;
  int best = 0;
  for (const auto &mode : modes) {
    if (mode.name.empty() || mode.unsupportedBreaks || mode.footprint < (requireFootprint ? 1 : 0) || mode.footprint > 512)
      continue;
    const auto name = mvr::gdtf_catalog_matcher::NormalizeForGdtfMatch(mode.name);
    const int score = (mode.footprint > 0 ? 8 : 0) +
        (name == "standard" || name == "default" ? 4 :
         name.find("standard") != name.npos || name.find("default") != name.npos ? 3 :
         name.ends_with("basic") || name.ends_with("normal") ? 2 : 1);
    if (score > best) {
      best = score;
      selected = mode.name;
    }
  }
  return selected;
}

// Only an implicit choice may be repaired when catalog and archive disagree.
inline bool ResolvePackageMode(
    const std::vector<mvr::gdtf_catalog_matcher::GdtfCatalogModeCandidate> &modes,
    bool automatic, std::string &selected) {
  const auto usable = [&](const auto &mode) {
    return mode.name == selected && !mode.unsupportedBreaks &&
           mode.footprint > 0 && mode.footprint <= 512;
  };
  if (std::any_of(modes.begin(), modes.end(), usable))
    return true;
  if (!automatic && !selected.empty())
    return false;
  const auto fallback = PreferredMode(modes, true);
  if (fallback.empty())
    return false;
  selected = fallback;
  return true;
}
} // namespace rider_fixture_resolution
