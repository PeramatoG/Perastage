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
#include "gdtf_catalog_index.h"
#include "gdtf_mode_identity.h"
#include <algorithm>
#include <sstream>
#include <tuple>
#include <unordered_map>

namespace mvr::gdtf_catalog_matcher {

// Builds the human-readable reason for the currently selected catalog match.
static std::string BuildSelectionReason(const GdtfModeMatchScore &modeScore,
                                        bool footprintMatch,
                                        bool manufacturerMatch,
                                        bool hadPreviousBest,
                                        const GdtfCatalogEntry &entry,
                                        const DownloadCandidateRank &bestRank) {
  std::string selectionReason = "name";
  if (modeScore.tier == GdtfModeMatchTier::ExactNormalized) {
    selectionReason = "name+mode";
  } else if (modeScore.tier == GdtfModeMatchTier::Semantic) {
    selectionReason = "name+semantic-mode";
  } else if (modeScore.tier == GdtfModeMatchTier::DigitSignature) {
    selectionReason = "name+mode-digits";
  } else if (footprintMatch) {
    selectionReason = "name+footprint";
  } else if (manufacturerMatch) {
    selectionReason = "name+manufacturer";
  } else if (hadPreviousBest && entry.lastModifiedUnix > bestRank.recency) {
    selectionReason = "name+recency";
  } else if (hadPreviousBest && entry.rating > bestRank.rating) {
    selectionReason = "name+rating";
  }
  return selectionReason;
}

// Selects the best downloadable catalog entry from structured identity evidence.
static GdtfDownloadMatch CollectCandidates(
    const GdtfDownloadRequest &request,
    const std::vector<GdtfCatalogEntry> &catalogEntries,
    CandidateRanking *ranking, const std::function<bool()> &canceled = {},
    const CatalogIndex *index = nullptr, const std::vector<size_t> &subset = {}) {
  GdtfDownloadMatch bestMatch;
  if (request.internalComponent)
    return {};
  DownloadCandidateRank bestRank;
  std::string bestCanonical;
  std::vector<std::string> evaluated;
  std::vector<std::string> rejectedEvaluated;
  std::vector<std::pair<DownloadCandidateRank, std::string>> eligibleRanks;
  bool hasCanonicalCandidate = false;
  std::size_t canonicalCandidateCount = 0;
  std::size_t downloadableCanonicalCandidateCount = 0;

  // Canonical request identities repeat for every revision of a manufacturer.
  std::unordered_map<std::string, CanonicalFixtureModel> requestedModels;
  auto requestedModelFor = [&](const std::string &identity,
                               const std::string &manufacturer) -> const CanonicalFixtureModel & {
    const auto key = manufacturer + '\n' + identity;
    auto [it, inserted] = requestedModels.try_emplace(key);
    if (inserted)
      it->second = BuildCanonicalFixtureModel(identity, manufacturer,
                                              FixtureIdentitySource::AuthoritativeGdtf);
    return it->second;
  };
  const auto typeId = NormalizeForGdtfMatch(request.fixtureTypeId);
  const bool validId = typeId.size() == 32 &&
      typeId.find_first_not_of("0123456789abcdef") == std::string::npos &&
      typeId.find_first_not_of('0') != std::string::npos &&
      typeId.find_first_not_of('f') != std::string::npos;
  std::size_t filteredByPriority = 0;
  const auto count = subset.empty() ? catalogEntries.size() : subset.size();
  for (size_t n = 0; n < count; ++n) {
    const auto position = subset.empty() ? n : subset[n];
    const auto &entry = catalogEntries[position];
    if (canceled && canceled())
      return {};
    const bool official = entry.uploader == "Manuf.";
    const bool sameId = !typeId.empty() && typeId == NormalizeForGdtfMatch(entry.uuid);
    if (!official && request.policy.priority == RevisionPriority::ManufacturerOnly) {
      ++filteredByPriority;
      if (sameId && rejectedEvaluated.size() < 12)
        rejectedEvaluated.push_back("candidate=" + entry.rid + "; reason=manufacturer-only");
      continue;
    }
    const bool detailed = request.policy.detail == Detail::Detailed;
    FixtureNameMatchTier nameTier = FixtureNameMatchTier::None;
    bool authoritativeName = false;
    bool matchedFromAlias = false;
    CanonicalFixtureModel matchedModel;
    auto catalogModel = index ? index->Model(position) : BuildCanonicalFixtureModel(
        entry.fixtureName, entry.manufacturer, FixtureIdentitySource::Catalog);
    if (!entry.longName.empty()) {
      const auto alternate = BuildCanonicalFixtureModel(entry.longName, entry.manufacturer);
      for (const auto &identity : request.authoritativeFixtureNames) {
        if (alternate.canonicalText == requestedModelFor(identity, entry.manufacturer).canonicalText) {
          catalogModel = alternate;
          break;
        }
      }
    }
    bool canonicalNameCandidate = false;
    for (const auto &identity : request.authoritativeFixtureNames) {
      const auto &requestedModel = requestedModelFor(
          identity, IsUnknownManufacturer(request.manufacturer) ? entry.manufacturer : request.manufacturer);
      if (!catalogModel.canonicalText.empty() &&
          catalogModel.canonicalText == requestedModel.canonicalText) {
        canonicalNameCandidate = true;
        break;
      }
    }
    if (canonicalNameCandidate) {
      ++canonicalCandidateCount;
      if (entry.downloadable)
        ++downloadableCanonicalCandidateCount;
    }
    if (!entry.downloadable || entry.rid.empty()) {
      if (rejectedEvaluated.size() >= 12 || (!detailed && !canonicalNameCandidate && !sameId))
        continue;
      std::ostringstream unavailable;
      unavailable << "candidate=" << (entry.rid.empty() ? "<missing>" : entry.rid)
                  << "; manufacturer='" << entry.manufacturer << "'; model='"
                  << entry.fixtureName << "'; canonical='"
                  << catalogModel.canonicalText << "'; uuid='" << entry.uuid
                  << "'; identity="
                  << (canonicalNameCandidate ? "canonical" : "unrelated")
                  << "; eligible=no; reason=not-downloadable:"
                  << entry.downloadabilityReason;
      if (rejectedEvaluated.size() < 12)
        rejectedEvaluated.push_back(unavailable.str());
      continue;
    }
    for (const auto &identity : request.authoritativeFixtureNames) {
      const auto &requestedModel = requestedModelFor(
          identity, IsUnknownManufacturer(request.manufacturer) ? entry.manufacturer : request.manufacturer);
      auto tier = std::max(
          ComputeFixtureNameMatchTier(entry.fixtureName, identity),
          ComputeFixtureNameMatchTier(entry.manufacturer + " " +
                                          entry.fixtureName,
                                      identity));
      if (tier < FixtureNameMatchTier::CoreName && !catalogModel.canonicalText.empty() &&
          catalogModel.canonicalText == requestedModel.canonicalText)
        tier = FixtureNameMatchTier::CoreName;
      // Console suffixes can suggest a family, but never establish exact identity.
      if (tier == FixtureNameMatchTier::None && catalogModel.canonicalText.size() >= 4 &&
          requestedModel.canonicalText.starts_with(catalogModel.canonicalText)) {
        const auto suffix = requestedModel.canonicalText.substr(catalogModel.canonicalText.size());
        if (suffix.starts_with("extended") || suffix.starts_with("mode") ||
            suffix.starts_with("basic"))
          tier = FixtureNameMatchTier::Partial;
      }
      if (tier > nameTier) {
        nameTier = tier;
        matchedModel = requestedModel;
        authoritativeName = !request.authoritativeIdentityIsPlaceholder;
        matchedFromAlias = false;
      }
    }
    const bool aliasesMayEstablishIdentity =
        request.authoritativeFixtureNames.empty() ||
        request.authoritativeIdentityIsPlaceholder;
    for (const auto &alias : request.secondaryAliases) {
      if (!aliasesMayEstablishIdentity)
        break;
      const auto aliasModel = BuildCanonicalFixtureModel(
          alias, request.manufacturer, FixtureIdentitySource::MvrAlias);
      auto tier = ComputeFixtureNameMatchTier(entry.fixtureName, alias);
      if (tier < FixtureNameMatchTier::CoreName && !catalogModel.canonicalText.empty() &&
          catalogModel.canonicalText == aliasModel.canonicalText)
        tier = FixtureNameMatchTier::CoreName;
      if (tier > nameTier) {
        nameTier = tier;
        matchedModel = aliasModel;
        authoritativeName = false;
        matchedFromAlias = true;
      }
    }
    // A package-declared short name can justify fetching a revision for
    // validation. It cannot authorize applying a different fixture model.
    const bool shortName = ranking && !canonicalNameCandidate && sameId && validId &&
        request.policy.acceptance != Acceptance::Strict && request.policy.infer &&
        !request.embeddedShortName.empty() && !request.authoritativeIdentityIsPlaceholder &&
        request.authoritativeFixtureNames.size() == 1 &&
        !IsGenericFixtureIdentity(request.embeddedShortName) &&
        NormalizeForGdtfMatch(request.embeddedShortName) == NormalizeForGdtfMatch(entry.fixtureName);
    if (shortName && nameTier == FixtureNameMatchTier::None) {
      matchedModel = requestedModelFor(request.authoritativeFixtureNames.front(), request.manufacturer);
      nameTier = FixtureNameMatchTier::Partial;
    }
    const auto numeric =
        ComputeNumericTokenCompatibility(catalogModel, matchedModel);
    if (nameTier == FixtureNameMatchTier::None ||
        (request.policy.acceptance == Acceptance::Strict &&
         catalogModel.canonicalText != matchedModel.canonicalText)) {
      if ((!detailed && !sameId) || rejectedEvaluated.size() >= 12)
        continue;
      std::ostringstream rejected;
      rejected << "candidate=" << entry.rid << "; model='" << entry.fixtureName
               << "'; manufacturer='" << entry.manufacturer << "'; uuid='"
               << entry.uuid
               << "'; canonical='" << catalogModel.canonicalText
               << "'; eligible=no; reason=insufficient-model-identity"
               << "; numeric=" << static_cast<int>(numeric);
      if (rejectedEvaluated.size() < 12)
        rejectedEvaluated.push_back(rejected.str());
      continue;
    }
    hasCanonicalCandidate = hasCanonicalCandidate ||
        nameTier >= FixtureNameMatchTier::CoreName;

    auto modeScore =
        ComputeGdtfModeMatchScore(request.requestedMode, entry.modes,
                                  request.requestedFootprint, index ? &index->Modes(position) : nullptr);
    if (request.policy.infer && request.policy.acceptance != Acceptance::Strict &&
        modeScore.tier != GdtfModeMatchTier::ExactNormalized && !request.requestedMode.empty()) {
      const auto key = ModeIdentity(request.requestedMode);
      const auto matches = [&](const auto &mode) { return !key.empty() && ModeIdentity(mode.name) == key; };
      if (std::count_if(entry.modes.begin(), entry.modes.end(), matches) == 1) {
        modeScore.modeName = std::find_if(entry.modes.begin(), entry.modes.end(), matches)->name;
        modeScore.tier = GdtfModeMatchTier::Semantic;
      }
    }
    const bool footprintMatch = modeScore.footprintMatch;
    const bool manufacturerMatch =
        !IsUnknownManufacturer(request.manufacturer) && !entry.manufacturer.empty() &&
        NormalizeForGdtfMatch(request.manufacturer) ==
            NormalizeForGdtfMatch(entry.manufacturer);
    DownloadCandidateRank candidateRank;
    candidateRank.authoritativeName = authoritativeName;
    candidateRank.nameTier = nameTier;
    candidateRank.footprintMatch = footprintMatch;
    candidateRank.manufacturerMatch = manufacturerMatch;
    candidateRank.uploaderAuthority = official;
    candidateRank.recency = entry.lastModifiedUnix;
    candidateRank.rating = entry.rating;
    candidateRank.modeTier = modeScore.tier;
    candidateRank.numericCompatibility = numeric;
    candidateRank.stableKey = entry.rid;
    eligibleRanks.emplace_back(candidateRank, catalogModel.canonicalText);
    if (ranking) {
      RankedCandidate candidate;
      candidate.rid = entry.rid;
      candidate.manufacturer = entry.manufacturer;
      candidate.fixtureName = entry.fixtureName;
      candidate.revision = entry.revision;
      candidate.creator = entry.creator;
      candidate.uploader = entry.uploader;
      candidate.modified = entry.lastModifiedText;
      candidate.rating = entry.ratingText;
      candidate.modes = entry.modes;
      candidate.selectedMode = modeScore.modeName;
      if (candidate.selectedMode.empty() && request.requestedMode.empty() &&
          entry.modes.size() == 1)
        candidate.selectedMode = entry.modes.front().name;
      for (const auto &mode : entry.modes)
        if (mode.name == candidate.selectedMode)
          candidate.footprint = mode.footprint;
      candidate.rank = candidateRank;
      candidate.canonicalModel = catalogModel.canonicalText;
      const bool exactIdentity = !matchedModel.canonicalText.empty() &&
          matchedModel.canonicalText == catalogModel.canonicalText;
      const bool manufacturerConflict = !IsUnknownManufacturer(request.manufacturer) &&
          !IsUnknownManufacturer(entry.manufacturer) && !manufacturerMatch;
      const bool modeCompatible = !candidate.selectedMode.empty() &&
          (request.requestedMode.empty() ||
           modeScore.tier >= GdtfModeMatchTier::Semantic) &&
          (request.requestedFootprint <= 0 ||
           candidate.footprint == request.requestedFootprint);
      candidate.modelSafe = (request.embeddedMode.empty() ||
          request.policy.acceptance != Acceptance::Strict) && (!request.genericColour ||
          NormalizeForGdtfMatch(entry.manufacturer) == "generic") && exactIdentity && !manufacturerConflict &&
          numeric != NumericTokenCompatibility::Different &&
          !IsGenericFixtureIdentity(matchedModel.rawText);
      candidate.automaticSafe = candidate.modelSafe && modeCompatible &&
          request.patchCapacity >= 0 &&
          request.importedModes.size() <= 1;
      if (shortName && manufacturerMatch && !request.genericColour &&
          !matchedModel.modelIdentityText.empty() &&
          matchedModel.modelIdentityText == catalogModel.modelIdentityText &&
          numeric != NumericTokenCompatibility::Different &&
          modeScore.tier == GdtfModeMatchTier::ExactNormalized && modeCompatible &&
          request.requestedFootprint > 0 && request.importedModes.size() <= 1 &&
          request.patchCapacity >= 0) {
        candidate.modelSafe = true;
        // Full-name revisions of this model must retain precedence.
        candidate.canonicalModel = matchedModel.canonicalText;
        candidate.reasons.push_back("embedded-short-name-for-validation");
      }
      if (request.patchCapacity < 0 ||
          (request.patchCapacity > 0 && candidate.footprint > request.patchCapacity))
        candidate.warnings.push_back("unsafe-patch-capacity");
      if (request.importedModes.size() > 1)
        candidate.warnings.push_back("multiple-imported-modes");
      candidate.reasons.push_back(exactIdentity ? "canonical-model" : "partial-model");
      if (sameId)
        candidate.reasons.push_back("fixture-uuid");
      if (manufacturerMatch)
        candidate.reasons.push_back("manufacturer");
      if (IsUnknownManufacturer(request.manufacturer)) {
        candidate.reasons.push_back("manufacturer-unknown");
        for (const auto &identity : request.authoritativeFixtureNames)
          if (BuildCanonicalFixtureModel(identity).canonicalText !=
              BuildCanonicalFixtureModel(identity, entry.manufacturer).canonicalText)
            candidate.reasons.push_back("manufacturer-inferred-from-prefix");
      }
      if (matchedFromAlias)
        candidate.reasons.push_back("secondary-alias");
      if (manufacturerConflict)
        candidate.warnings.push_back("manufacturer-mismatch");
      if (!exactIdentity)
        candidate.warnings.push_back("model-variant-requires-review");
      if (numeric == NumericTokenCompatibility::Different)
        candidate.warnings.push_back("numeric-model-mismatch");
      if (!modeCompatible)
        candidate.warnings.push_back("mode-requires-review");
      if (footprintMatch)
        candidate.warnings.push_back("footprint-does-not-prove-channel-semantics");
      if (request.requestedFootprint > 0 && candidate.footprint > 0 &&
          candidate.footprint != request.requestedFootprint)
        candidate.warnings.push_back("footprint-mismatch");
      candidate.confidence = candidate.automaticSafe ? MatchConfidence::Safe
                                                    : MatchConfidence::Review;
      ranking->candidates.push_back(std::move(candidate));
    }

    const bool hadPreviousBest = bestMatch.found;
    if (detailed) {
      std::ostringstream candidateDiagnostic;
      candidateDiagnostic << "candidate=" << entry.rid << "; model='"
                          << entry.fixtureName << "'; manufacturer-name='"
                          << entry.manufacturer << "'; canonical='"
                          << catalogModel.canonicalText << "'; model-identity='"
                          << catalogModel.modelIdentityText
                          << "'; eligible=yes; evidence-source="
                          << (matchedFromAlias ? "secondary-alias" : "authoritative")
                          << "; name-tier="
                          << static_cast<int>(nameTier) << "; numeric="
                          << static_cast<int>(numeric) << "; manufacturer="
                          << (manufacturerMatch ? "match" : "none") << "; mode-tier="
                          << static_cast<int>(modeScore.tier) << "; footprint="
                          << (footprintMatch ? "match" : "none") << "; uuid='"
                          << entry.uuid << "'; uploader-authority="
                          << (candidateRank.uploaderAuthority ? "yes" : "no");
      evaluated.push_back(candidateDiagnostic.str());
    }
    if (!IsBetterDownloadCandidate(candidateRank, bestRank)) {
      continue;
    }

    const std::string selectionReason = BuildSelectionReason(
        modeScore, footprintMatch, manufacturerMatch, hadPreviousBest, entry, bestRank);
    bestRank = candidateRank;
    bestCanonical = catalogModel.canonicalText;
    std::ostringstream diagnostics;
    diagnostics << selectionReason
                << (authoritativeName ? "; authoritative" : "; secondary")
                << "; numeric="
                << static_cast<int>(candidateRank.numericCompatibility)
                << "; requested-mode=" << request.requestedMode
                << "; selected-mode=" << modeScore.modeName
                << "; manufacturer=" << (manufacturerMatch ? "match" : "none")
                << "; footprint=" << (footprintMatch ? "match" : "none");
    bestMatch = {true, entry.rid, modeScore.modeName, diagnostics.str()};
  }

  std::ostringstream fullDiagnostics;
  fullDiagnostics << "request-model='";
  if (!request.authoritativeFixtureNames.empty())
    fullDiagnostics << request.authoritativeFixtureNames.front();
  const auto requestCanonical = request.authoritativeFixtureNames.empty()
      ? CanonicalFixtureModel{}
      : BuildCanonicalFixtureModel(request.authoritativeFixtureNames.front(),
                                   request.manufacturer,
                                   FixtureIdentitySource::AuthoritativeGdtf);
  fullDiagnostics << "'; display-type-key='" << request.displayTypeKey
                  << "'; resolved-fixture-name='" << request.resolvedFixtureName
                  << "'; request-canonical='" << requestCanonical.canonicalText
                  << "'; request-model-identity='"
                  << requestCanonical.modelIdentityText
                  << "'; manufacturer='" << request.manufacturer
                  << "'; fixture-type-id='" << request.fixtureTypeId
                  << "'; requested-mode='" << request.requestedMode
                  << "'; footprint=" << request.requestedFootprint
                  << "; snapshot-source='" << request.catalogSnapshotSource
                  << "'; updated-at='" << request.catalogUpdatedAt
                  << "'; payload-bytes=" << request.catalogPayloadBytes
                  << "; payload-fingerprint='" << request.catalogPayloadFingerprint
                  << "'; parsed-entry-count=" << request.catalogParsedEntryCount
                  << "; canonical-candidates=" << canonicalCandidateCount
                  << "; downloadable-canonical-candidates="
                  << downloadableCanonicalCandidateCount;
  fullDiagnostics << "; placeholder-authority="
                  << (request.authoritativeIdentityIsPlaceholder ? "yes" : "no")
                  << "; secondary-aliases='";
  for (std::size_t index = 0; index < request.secondaryAliases.size(); ++index) {
    if (index > 0)
      fullDiagnostics << ", ";
    fullDiagnostics << request.secondaryAliases[index];
  }
  fullDiagnostics << "'; diagnostic-aliases='";
  for (std::size_t index = 0; index < request.diagnosticAliases.size(); ++index) {
    if (index > 0)
      fullDiagnostics << ", ";
    fullDiagnostics << request.diagnosticAliases[index];
  }
  fullDiagnostics << "'";
  if (filteredByPriority)
    fullDiagnostics << "; excluded-manufacturer-only=" << filteredByPriority;
  if (!hasCanonicalCandidate)
    fullDiagnostics << "; no exact/canonical model candidate in catalog";
  for (const auto &diagnostic : evaluated)
    fullDiagnostics << " | " << diagnostic;
  for (const auto &diagnostic : rejectedEvaluated)
    fullDiagnostics << " | rejected: " << diagnostic;
  const bool ambiguous = std::any_of(
      eligibleRanks.begin(), eligibleRanks.end(),
      [&](const auto &evaluatedCandidate) {
        const auto &[rank, canonical] = evaluatedCandidate;
        return canonical != bestCanonical && rank.nameTier == bestRank.nameTier &&
               rank.numericCompatibility == bestRank.numericCompatibility &&
               rank.manufacturerMatch == bestRank.manufacturerMatch;
      });
  if (ambiguous) {
    bestMatch = {};
    bestMatch.selectionReason = fullDiagnostics.str() +
        "; decision=no-match; reason=ambiguous-model-candidates";
  } else if (bestMatch.found) {
    bestMatch.selectionReason += " | " + fullDiagnostics.str() +
        "; decision=winner:" + bestMatch.rid;
  } else {
    bestMatch.selectionReason = fullDiagnostics.str() + "; decision=no-match";
  }

  if (ranking) {
    ranking->diagnostics = fullDiagnostics.str();
    // A literal manufacturer prefix plus exact model evidence can disambiguate
    // generic imported metadata without treating a catalog uploader as a maker.
    std::vector<std::string> inferredManufacturers;
    if (IsUnknownManufacturer(request.manufacturer)) {
      for (const auto &candidate : ranking->candidates) {
        const auto hasReason = [&](const std::string &reason) {
          return std::find(candidate.reasons.begin(), candidate.reasons.end(), reason) !=
              candidate.reasons.end();
        };
        if (hasReason("manufacturer-inferred-from-prefix") && hasReason("canonical-model")) {
          const auto key = NormalizeForGdtfMatch(candidate.manufacturer);
          if (std::find(inferredManufacturers.begin(), inferredManufacturers.end(), key) ==
              inferredManufacturers.end())
            inferredManufacturers.push_back(key);
        }
      }
    }
    for (auto &candidate : ranking->candidates) {
      if (inferredManufacturers.size() == 1 &&
          NormalizeForGdtfMatch(candidate.manufacturer) != inferredManufacturers.front()) {
        candidate.automaticSafe = false;
        candidate.modelSafe = false;
        candidate.confidence = MatchConfidence::Review;
        candidate.warnings.push_back("manufacturer-mismatch");
      } else if (inferredManufacturers.size() > 1) {
        candidate.automaticSafe = false;
        candidate.modelSafe = false;
        candidate.confidence = MatchConfidence::Ambiguous;
        candidate.warnings.push_back("ambiguous-model-candidates");
      }
    }
    const auto evidence = [&](const auto &candidate) {
      const auto has = [&](const char *reason) {
        return std::find(candidate.reasons.begin(), candidate.reasons.end(), reason) !=
               candidate.reasons.end();
      };
      const auto &rank = candidate.rank;
      return std::tuple(candidate.automaticSafe, candidate.modelSafe, has("canonical-model"),
                        rank.manufacturerMatch, rank.modeTier, rank.footprintMatch,
                        has("fixture-uuid"), rank.authoritativeName, rank.numericCompatibility,
                        request.policy.priority == RevisionPriority::ManufacturerFirst &&
                            rank.uploaderAuthority,
                        request.policy.priority == RevisionPriority::Rating ? rank.rating : 0.0f,
                        rank.recency, rank.rating);
    };
    std::stable_sort(ranking->candidates.begin(), ranking->candidates.end(),
        [&](const auto &a, const auto &b) {
          const auto left = evidence(a), right = evidence(b);
          return left == right ? a.rid < b.rid : left > right;
        });
    const auto model = std::find_if(ranking->candidates.begin(), ranking->candidates.end(),
                                     [](const auto &candidate) { return candidate.modelSafe; });
    if (model != ranking->candidates.end() &&
        std::none_of(ranking->candidates.begin(), ranking->candidates.end(),
                     [&](const auto &other) {
          return other.modelSafe && (other.canonicalModel != model->canonicalModel ||
              NormalizeForGdtfMatch(other.manufacturer) != NormalizeForGdtfMatch(model->manufacturer));
        }))
      ranking->downloadRid = model->rid;
    const char *ambiguityReason = "ambiguous-model-candidates";
    if (!ranking->candidates.empty()) {
      const auto &first = ranking->candidates.front();
      // RID orders equally supported revisions for review, without making one safer.
      const bool tiedRevisions = request.policy.preselect && request.policy.infer &&
          request.policy.acceptance != Acceptance::Strict && first.automaticSafe &&
          ranking->candidates.size() > 1 && first.rid != ranking->candidates[1].rid &&
          evidence(first) == evidence(ranking->candidates[1]);
      const bool ambiguousModels = std::any_of(
          ranking->candidates.begin() + 1, ranking->candidates.end(),
          [&](const auto &other) {
            return other.automaticSafe == first.automaticSafe &&
                (other.canonicalModel != first.canonicalModel ||
                 (IsUnknownManufacturer(request.manufacturer) &&
                  NormalizeForGdtfMatch(other.manufacturer) !=
                      NormalizeForGdtfMatch(first.manufacturer) &&
                  std::find(first.reasons.begin(), first.reasons.end(),
                            "manufacturer-inferred-from-prefix") == first.reasons.end())) &&
                other.rank.nameTier == first.rank.nameTier &&
                other.rank.numericCompatibility == first.rank.numericCompatibility &&
                other.rank.manufacturerMatch == first.rank.manufacturerMatch;
          });
      const bool ambiguous = ambiguousModels || tiedRevisions;
      ranking->confidence = ambiguous ? MatchConfidence::Ambiguous : first.confidence;
      if (ambiguous || request.policy.review == Review::Always)
        ranking->downloadRid.reset();
      if (ambiguous) {
        if (!ambiguousModels) ambiguityReason = "tied-revisions";
        for (auto &candidate : ranking->candidates) {
          candidate.automaticSafe = false;
          candidate.confidence = MatchConfidence::Ambiguous;
          candidate.warnings.push_back(ambiguityReason);
        }
      } else if (first.automaticSafe && request.policy.review != Review::Always) {
        ranking->recommendedRid = first.rid;
      }
    }
    ranking->diagnostics += "; evaluated=" + std::to_string(count) +
        "; decision=" + (ranking->recommendedRid ? "winner:" + *ranking->recommendedRid :
                         ranking->downloadRid ? "validate:" + *ranking->downloadRid :
                         ranking->candidates.empty() ? std::string("no-match") : std::string("review"));
    if (request.policy.review == Review::Always)
      ranking->diagnostics += "; reason=always-review";
    else if (!ranking->downloadRid && model != ranking->candidates.end())
      ranking->diagnostics += std::string("; reason=") + ambiguityReason;
    else if (!ranking->downloadRid)
      ranking->diagnostics += "; reason=no-eligible-model";
    if (!ranking->recommendedRid) {
      size_t reported = 0;
      for (const auto &candidate : ranking->candidates) {
        if (reported++ >= 3)
          break;
        ranking->diagnostics += " | candidate=" + candidate.rid;
        for (const auto &reason : candidate.reasons)
          ranking->diagnostics += "; evidence=" + reason;
        for (const auto &warning : candidate.warnings)
          ranking->diagnostics += "; warning=" + warning;
      }
    }
  }
  return bestMatch;
}


bool IsUnknownManufacturer(const std::string &manufacturer) {
  const auto key = NormalizeForGdtfMatch(manufacturer);
  return key.empty() || key == "custom" || key == "generic" ||
         key == "unknown" || key == "nomanufacturer";
}

CandidateRanking RankDownloadCandidates(
    const GdtfDownloadRequest &request,
    const std::vector<GdtfCatalogEntry> &catalogEntries, std::size_t limit,
    std::function<bool()> canceled) {
  CandidateRanking ranking;
  CollectCandidates(request, catalogEntries, &ranking, canceled);
  if (canceled && canceled())
    return {};
  if (ranking.candidates.size() > limit)
    ranking.candidates.resize(limit);
  return ranking;
}

// A console can append the selected mode in place of the optical variant.
// Match the entire family, retaining all numbers and technical qualifiers.
std::vector<std::string> CatalogSearch::ModeVariants(
    const GdtfDownloadRequest &request, const std::function<bool()> &cancel) const {
  if (request.authoritativeFixtureNames.size() != 1 || request.requestedFootprint <= 0 ||
      request.importedModes.size() > 1 || request.patchCapacity < 0 ||
      IsUnknownManufacturer(request.manufacturer))
    return {};
  const auto mode = NormalizeForGdtfMatch(request.requestedMode);
  if (mode.empty() || mode == "dmxmode") return {};
  const auto label = BuildCanonicalFixtureModel(request.authoritativeFixtureNames.front(),
                                                request.manufacturer);
  if (label.modelTerms.empty() || label.modelTerms.back() != mode ||
      !label.canonicalText.ends_with(mode))
    return {};
  const auto family = label.canonicalText.substr(0, label.canonicalText.size() - mode.size());
  if (family.size() < 5 || label.modelTerms.size() + label.numericModelTokens.size() < 3)
    return {};

  std::vector<std::string> names;
  for (const auto i : index.ManufacturerEntries(request.manufacturer)) {
    if (cancel && cancel()) return {};
    const auto &entry = index.entries[i];
    const auto &model = index.Model(i);
    if (!entry.downloadable || entry.rid.empty() || !model.canonicalText.starts_with(family))
      continue;
    const auto suffix = std::string_view(model.canonicalText).substr(family.size());
    if (suffix.empty()) return {}; // A named base model must not be reinterpreted.
    if (suffix != "wash" && suffix != "profile" && suffix != "spot" && suffix != "beam")
      continue;
    const auto &modes = index.Modes(i);
    const auto match = std::find(modes.begin(), modes.end(), mode);
    if (match == modes.end()) continue;
    const auto &actual = entry.modes[match - modes.begin()];
    if (actual.unsupportedBreaks || actual.footprint != request.requestedFootprint ||
        std::count(modes.begin(), modes.end(), mode) != 1)
      continue;
    names.push_back(entry.fixtureName);
  }
  std::sort(names.begin(), names.end());
  names.erase(std::unique(names.begin(), names.end()), names.end());
  return names;
}

CandidateRanking CatalogSearch::Rank(const GdtfDownloadRequest &request,
                                     const std::function<bool()> &cancel) {
  if (cancel && cancel())
    return {};
  for (const auto &[key, value] : recent)
    if (key == request)
      return value;
  CandidateRanking ranking;
  const auto subset = index.Lookup(request);
  if (!subset.empty())
    CollectCandidates(request, index.entries, &ranking, cancel, &index, subset);
  if (!request.internalComponent && !ranking.recommendedRid && !(cancel && cancel())) {
    const auto wider = index.Lookup(request, true);
    if (!wider.empty() && wider != subset && wider.size() <= 1024) {
      ranking = {};
      CollectCandidates(request, index.entries, &ranking, cancel, &index, wider);
    }
    if (ranking.candidates.empty() && index.entries.size() <= 1024)
      CollectCandidates(request, index.entries, &ranking, cancel, &index);
  }
  if (cancel && cancel())
    return {};
  if (ranking.diagnostics.empty())
    ranking.diagnostics = "request-model='" + request.resolvedFixtureName +
        "'; fixture-type-id='" + request.fixtureTypeId + "'; snapshot-source='" +
        request.catalogSnapshotSource + "'; payload-fingerprint='" +
        request.catalogPayloadFingerprint + "'; decision=no-match; reason=" +
        (request.internalComponent ? "internal-component" : "no-index-candidates");
  const size_t limit = request.policy.acceptance == Acceptance::Extended ? 24 : 8;
  if (ranking.candidates.size() > limit)
    ranking.candidates.resize(limit);
  if (recent.size() == 256)
    recent.erase(recent.begin(), recent.begin() + 64);
  recent.emplace_back(request, ranking);
  return ranking;
}

// Retains the legacy best-candidate contract; automatic consumers use ranking.
GdtfDownloadMatch SelectBestDownloadMatch(
    const GdtfDownloadRequest &request,
    const std::vector<GdtfCatalogEntry> &catalogEntries) {
  return CollectCandidates(request, catalogEntries, nullptr);
}

} // namespace mvr::gdtf_catalog_matcher
