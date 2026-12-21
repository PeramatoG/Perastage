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
    if (ranked.confidence == MatchConfidence::Ambiguous || (cancel && cancel())) return {};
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

// Console labels can list two models and an explicit mode instead of a
// package name. Never use these alternatives for unattended matching.
inline std::optional<CompoundReview> ReviewConsoleAlternatives(
    const GdtfDownloadRequest &request, CatalogSearch &search,
    const std::function<bool()> &cancel = {}, bool ambiguous = false) {
  if (!request.policy.preselect || !request.policy.infer ||
      request.policy.acceptance == Acceptance::Strict || request.internalComponent ||
      request.authoritativeFixtureNames.size() != 1 || request.authoritativeIdentityIsPlaceholder)
    return {};
  if (auto review = ReviewPackagingSuffix(request, search, cancel)) return review;
  if (const auto variant = search.UniqueModeVariant(request, cancel); !variant.empty()) {
    auto evidence = request;
    evidence.authoritativeFixtureNames = {variant};
    evidence.policy.review = Review::Always;
    // The inferred model consumes the available uncertainty. Require the
    // actual package to confirm the imported mode and footprint exactly.
    evidence.policy.infer = false;
    auto ranked = search.Rank(evidence, cancel);
    if (ranked.candidates.empty() || ranked.confidence == MatchConfidence::Ambiguous ||
        !ranked.candidates.front().automaticSafe || (cancel && cancel()))
      return {};
    ranked.confidence = MatchConfidence::Review;
    ranked.diagnostics += "; review-only family + mode + footprint=" + variant;
    return CompoundReview{std::move(evidence), std::move(ranked)};
  }
  if (ambiguous || !request.requestedMode.empty() || !IsUnknownManufacturer(request.manufacturer) ||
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

  std::optional<CompoundReview> proposal;
  for (const auto &model : {label.substr(0, slash), label.substr(slash + 3, suffix - slash - 3)}) {
    if (model.empty() || IsGenericFixtureIdentity(model)) return {};
    auto evidence = request;
    evidence.authoritativeFixtureNames = {model};
    evidence.requestedMode = mode;
    evidence.policy.review = Review::Always;
    auto ranked = search.Rank(evidence, cancel);
    if (ranked.confidence == MatchConfidence::Ambiguous || (cancel && cancel())) return {};
    const auto match = std::find_if(ranked.candidates.begin(), ranked.candidates.end(),
                                    [](const auto &item) { return item.modelSafe; });
    if (match == ranked.candidates.end()) continue;
    if (proposal) return {};
    evidence.manufacturer = match->manufacturer;
    ranked.diagnostics += "; review-only console alternatives=" + label;
    proposal = CompoundReview{std::move(evidence), std::move(ranked)};
  }
  return proposal;
}
} // namespace mvr::gdtf_catalog_matcher
