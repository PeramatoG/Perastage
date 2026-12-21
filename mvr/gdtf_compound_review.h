// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "gdtf_catalog_index.h"
#include "gdtf_mode_identity.h"
#include <algorithm>
#include <string_view>

namespace mvr::gdtf_catalog_matcher {
struct CompoundReview {
  GdtfDownloadRequest evidence;
  CandidateRanking ranking;
};

// Only remove complete packaging descriptions. Keep technical variants,
// output ratings and generation numbers as mandatory identity evidence.
inline std::optional<CompoundReview> ReviewPackagingSuffix(
    const GdtfDownloadRequest &request, CatalogSearch &search,
    const std::function<bool()> &cancel) {
  if (request.authoritativeFixtureNames.size() != 1) return {};
  const auto &label = request.authoritativeFixtureNames.front();
  auto end = label.find_last_not_of(" _-.)]");
  if (end == label.npos) return {};
  const auto lower = ToLowerAscii(label.substr(0, end + 1));
  for (std::string_view suffix : {"boxed", "in flightcase", "with flightcase", "in flight case"}) {
    if (!lower.ends_with(suffix)) continue;
    const auto cut = lower.size() - suffix.size();
    if (!cut || lower.find_last_of(" _-.([", cut - 1) != cut - 1) continue;
    const auto last = lower.find_last_not_of(" _-.([", cut - 1);
    if (last == lower.npos) return {};
    auto evidence = request;
    evidence.authoritativeFixtureNames = {label.substr(0, last + 1)};
    evidence.policy.review = Review::Always;
    auto ranked = search.Rank(evidence, cancel);
    if (cancel && cancel()) return {};
    const auto match = std::find_if(ranked.candidates.begin(), ranked.candidates.end(),
                                    [](const auto &item) { return item.modelSafe; });
    if (match == ranked.candidates.end() || IsUnknownManufacturer(match->manufacturer) ||
        (IsUnknownManufacturer(request.manufacturer) &&
         std::find(match->reasons.begin(), match->reasons.end(),
                   "manufacturer-inferred-from-prefix") == match->reasons.end()))
      return {};
    evidence.manufacturer = match->manufacturer;
    ranked.diagnostics += "; review-only packaging suffix=" + std::string(suffix);
    return CompoundReview{std::move(evidence), std::move(ranked)};
  }
  return {};
}

// A console lens annotation can describe fitted optics on a stock fixture.
// Keep the original identity for automatic matching and require independent
// confirmation of the base model, mode and footprint for this review proposal.
inline std::optional<CompoundReview> ReviewLensAnnotation(
    const GdtfDownloadRequest &request, CatalogSearch &search,
    const std::function<bool()> &cancel) {
  if (request.authoritativeFixtureNames.size() != 1 || request.requestedFootprint <= 0 ||
      request.importedModes.size() > 1 ||
      request.patchCapacity < 0 || IsUnknownManufacturer(request.manufacturer))
    return {};
  const auto &label = request.authoritativeFixtureNames.front();
  const auto lower = ToLowerAscii(label);
  const auto at = lower.rfind("(lens=");
  if (at == label.npos || !at || !label.ends_with(')') ||
      lower.find_first_of("()", at + 6) != label.size() - 1 ||
      NormalizeForGdtfMatch(label.substr(at + 6)).empty())
    return {};
  const auto &name = request.importedModes.empty() || request.importedModes.front().empty()
      ? request.requestedMode : request.importedModes.front();
  const auto mode = NormalizeForGdtfMatch(name);
  if (mode.empty() || mode == "dmxmode") return {};
  auto evidence = request;
  evidence.authoritativeFixtureNames = {label.substr(0, at)};
  evidence.policy.review = Review::Always;
  auto ranked = search.Rank(evidence, cancel);
  if (cancel && cancel()) return {};
  for (const auto &candidate : ranked.candidates) {
    if (!candidate.modelSafe || !candidate.rank.manufacturerMatch) continue;
    std::string best;
    bool exact = false;
    for (const auto &available : candidate.modes) {
      if (available.unsupportedBreaks || available.footprint != request.requestedFootprint)
        continue;
      const auto key = NormalizeForGdtfMatch(available.name);
      if (key != mode && ExplicitModeNumber(key) != mode) continue;
      const bool sameName = key == mode;
      if (best.empty() || (sameName && !exact) || (sameName == exact && available.name < best)) {
        best = available.name;
        exact = sameName;
      }
    }
    if (best.empty()) continue;
    // Pin the validation evidence to this exact mode. The original request
    // remains available for presentation and per-instance assignment.
    evidence.policy.infer = false;
    evidence.requestedMode = best;
    evidence.importedModes.clear();
    ranked.confidence = MatchConfidence::Review;
    ranked.diagnostics += "; review-only lens annotation=" + label.substr(at);
    return CompoundReview{std::move(evidence), std::move(ranked)};
  }
  return {};
}

// Console labels can list two models and an explicit mode instead of a
// package name. Never use these alternatives for unattended matching.
inline std::optional<CompoundReview> ReviewConsoleAlternatives(
    const GdtfDownloadRequest &request, CatalogSearch &search,
    const std::function<bool()> &cancel = {}) {
  if (!request.policy.preselect || !request.policy.infer ||
      request.policy.acceptance == Acceptance::Strict || request.internalComponent ||
      request.authoritativeFixtureNames.size() != 1 || request.authoritativeIdentityIsPlaceholder)
    return {};
  if (auto review = ReviewLensAnnotation(request, search, cancel)) return review;
  if (auto review = ReviewPackagingSuffix(request, search, cancel)) return review;
  if (auto variants = search.ModeVariants(request, cancel); !variants.empty()) {
    auto evidence = request;
    evidence.authoritativeFixtureNames = std::move(variants);
    evidence.policy.review = Review::Always;
    // The inferred model consumes the available uncertainty. Require the
    // actual package to confirm the imported mode and footprint exactly.
    evidence.policy.infer = false;
    auto ranked = search.Rank(evidence, cancel);
    if (ranked.candidates.empty() || (cancel && cancel())) return {};
    const auto &best = ranked.candidates.front();
    if (!best.modelSafe || best.rank.modeTier != GdtfModeMatchTier::ExactNormalized ||
        best.footprint != request.requestedFootprint)
      return {};
    evidence.authoritativeFixtureNames = {best.fixtureName};
    ranked.confidence = MatchConfidence::Review;
    ranked.diagnostics += "; review-only family + mode + footprint=" + best.fixtureName;
    return CompoundReview{std::move(evidence), std::move(ranked)};
  }
  if (!request.requestedMode.empty() || !IsUnknownManufacturer(request.manufacturer) ||
      !request.fixtureTypeId.empty())
    return {};
  const auto &label = request.authoritativeFixtureNames.front();
  const auto slash = label.find("_/_");
  const auto suffix = label.rfind("_-_");
  if (slash == label.npos || suffix == label.npos || suffix <= slash + 3 ||
      label.find('/', slash + 2) != label.npos)
    return {};
  const auto mode = NormalizeForGdtfMatch(label.substr(suffix + 3));
  if (ExplicitModeNumber(mode).empty() || mode.find_first_not_of("0123456789", 4) != mode.npos)
    return {};

  auto evidence = request;
  evidence.authoritativeFixtureNames = {label.substr(0, slash),
                                         label.substr(slash + 3, suffix - slash - 3)};
  for (const auto &model : evidence.authoritativeFixtureNames)
    if (model.empty() || IsGenericFixtureIdentity(model)) return {};
  evidence.requestedMode = mode;
  evidence.policy.review = Review::Always;
  auto ranked = search.Rank(evidence, cancel);
  if (ranked.candidates.empty() || !ranked.candidates.front().modelSafe || (cancel && cancel()))
    return {};
  evidence.manufacturer = ranked.candidates.front().manufacturer;
  ranked.diagnostics += "; review-only console alternatives=" + label;
  return CompoundReview{std::move(evidence), std::move(ranked)};
}
} // namespace mvr::gdtf_catalog_matcher
