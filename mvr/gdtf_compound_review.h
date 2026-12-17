// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "gdtf_catalog_index.h"
#include "gdtf_mode_identity.h"
#include <algorithm>

namespace mvr::gdtf_catalog_matcher {
struct CompoundReview {
  GdtfDownloadRequest evidence;
  CandidateRanking ranking;
};

// Console labels can list two models and an explicit mode instead of a
// package name. Never use these alternatives for unattended matching.
inline std::optional<CompoundReview> ReviewConsoleAlternatives(
    const GdtfDownloadRequest &request, CatalogSearch &search,
    const std::function<bool()> &cancel = {}) {
  if (!request.policy.preselect || !request.policy.infer ||
      request.policy.acceptance == Acceptance::Strict || request.internalComponent ||
      !request.requestedMode.empty() || request.authoritativeFixtureNames.size() != 1 ||
      !IsUnknownManufacturer(request.manufacturer) || !request.fixtureTypeId.empty())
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
