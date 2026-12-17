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
#include "gdtf_matching_policy.h"

#include <string>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace mvr {
namespace gdtf_catalog_matcher {

struct GdtfCatalogModeCandidate {
  std::string name;
  int footprint = 0;
  bool unsupportedBreaks = false;
};

struct GdtfCatalogEntry {
  // Creates an empty catalog entry for parser population.
  GdtfCatalogEntry() = default;
  // Creates a catalog entry while preserving the established test call shape.
  GdtfCatalogEntry(std::string revisionId, std::string manufacturerName,
                   std::string modelName,
                   std::vector<GdtfCatalogModeCandidate> catalogModes,
                   long long modified, float catalogRating)
      : rid(std::move(revisionId)), manufacturer(std::move(manufacturerName)),
        fixtureName(std::move(modelName)), modes(std::move(catalogModes)),
        lastModifiedUnix(modified), rating(catalogRating), downloadable(true) {}

  std::string rid;
  std::string manufacturer;
  std::string fixtureName;
  std::vector<GdtfCatalogModeCandidate> modes;
  long long lastModifiedUnix = 0;
  float rating = 0.0f;
  std::string longName;
  std::string uuid;
  std::string uploader;
  std::string url;
  std::string creator;
  std::string creationDate;
  std::string revision;
  std::string version;
  std::string ratingText;
  std::optional<long long> fileSizeBytes;
  std::string lastModifiedText;
  bool downloadable = false;
  std::string downloadabilityReason;
};

struct GdtfDownloadMatch {
  bool found = false;
  std::string rid;
  std::string modeName;
  std::string selectionReason;
};

struct GdtfDownloadRequest {
  std::vector<std::string> authoritativeFixtureNames;
  std::vector<std::string> secondaryAliases;
  std::vector<std::string> diagnosticAliases;
  std::string requestedMode;
  std::vector<std::string> importedModes;
  std::string manufacturer;
  int requestedFootprint = 0;
  bool authoritativeIdentityIsPlaceholder = false;
  std::string fixtureTypeId;
  std::string catalogSnapshotSource;
  std::string catalogUpdatedAt;
  std::string catalogPayloadFingerprint;
  std::size_t catalogPayloadBytes = 0;
  std::size_t catalogParsedEntryCount = 0;
  std::string displayTypeKey;
  std::string resolvedFixtureName;
  MatchingPolicy policy;
  std::string embeddedMode;
  bool internalComponent = false;
  bool genericColour = false;
  int patchCapacity = 0; // Zero means no patch data. Negative means unsafe.
  std::string embeddedShortName;
  bool operator==(const GdtfDownloadRequest &) const = default;
};

enum class FixtureIdentitySource {
  Catalog,
  AuthoritativeGdtf,
  MvrAlias
};

struct CanonicalFixtureModel {
  std::string rawText;
  std::string normalizedFullText;
  std::string canonicalText;
  std::string modelIdentityText;
  std::vector<std::string> modelTerms;
  std::vector<std::string> numericModelTokens;
  std::vector<std::string> descriptiveTerms;
  FixtureIdentitySource source = FixtureIdentitySource::Catalog;
};

enum class FixtureNameMatchTier {
  None = 0,
  Partial = 1,
  CoreName = 2,
  ParenthesisStripped = 3,
  ExactNormalized = 4
};

enum class GdtfModeMatchTier {
  None = 0,
  Footprint = 1,
  DigitSignature = 2,
  Semantic = 3,
  ExactNormalized = 4
};

enum class NumericTokenCompatibility {
  Different = -1,
  Missing = 0,
  Exact = 1
};

struct GdtfModeMatchScore {
  GdtfModeMatchTier tier = GdtfModeMatchTier::None;
  bool footprintMatch = false;
  std::string modeName;
};

struct DownloadCandidateRank {
  bool authoritativeName = false;
  FixtureNameMatchTier nameTier = FixtureNameMatchTier::None;
  bool footprintMatch = false;
  bool manufacturerMatch = false;
  bool uploaderAuthority = false;
  long long recency = 0;
  float rating = 0.0f;
  GdtfModeMatchTier modeTier = GdtfModeMatchTier::None;
  NumericTokenCompatibility numericCompatibility =
      NumericTokenCompatibility::Missing;
  std::string stableKey;
};

// Ranking evidence is independent of presentation and safe-selection policy.
enum class MatchConfidence { NoMatch, Review, Ambiguous, Safe };

struct RankedCandidate {
  std::string rid;
  std::string manufacturer;
  std::string fixtureName;
  std::string revision;
  std::vector<GdtfCatalogModeCandidate> modes;
  std::string selectedMode;
  int footprint = 0;
  DownloadCandidateRank rank;
  std::string uploader, creator, modified, rating;
  std::string canonicalModel;
  MatchConfidence confidence = MatchConfidence::Review;
  bool automaticSafe = false;
  bool modelSafe = false;
  std::vector<std::string> reasons;
  std::vector<std::string> warnings;
};

struct CandidateRanking {
  std::vector<RankedCandidate> candidates;
  std::optional<std::string> recommendedRid;
  std::optional<std::string> downloadRid;
  MatchConfidence confidence = MatchConfidence::NoMatch;
  std::string diagnostics;
};

bool IsUnknownManufacturer(const std::string &manufacturer);
CandidateRanking RankDownloadCandidates(
    const GdtfDownloadRequest &request,
    const std::vector<GdtfCatalogEntry> &catalogEntries,
    std::size_t limit = 8, std::function<bool()> canceled = {});

std::string TrimFixtureIdentity(const std::string &value);
std::string ToLowerAscii(std::string text);
std::string ExtractDigitSignature(const std::string &text);
std::string NormalizeForGdtfMatch(const std::string &text);
std::string StripParenthesizedSections(const std::string &text);
bool IsLikelyVersionToken(const std::string &token);
bool IsGenericFixtureIdentity(const std::string &identity);
std::string BuildCoreFixtureNameKey(const std::string &text);
CanonicalFixtureModel BuildCanonicalFixtureModel(
    const std::string &text, const std::string &structuredManufacturer = {},
    FixtureIdentitySource source = FixtureIdentitySource::Catalog);
NumericTokenCompatibility ComputeNumericTokenCompatibility(
    const CanonicalFixtureModel &catalog,
    const CanonicalFixtureModel &requested);
FixtureNameMatchTier ComputeFixtureNameMatchTier(
    const std::string &catalogFixtureName,
    const std::string &requestedFixtureName);
GdtfModeMatchScore ComputeGdtfModeMatchScore(
    const std::string &requestedMode,
    const std::vector<GdtfCatalogModeCandidate> &catalogModes,
    int requestedFootprint = 0,
    const std::vector<std::string> *normalizedModes = nullptr);
bool IsBetterDownloadCandidate(const DownloadCandidateRank &candidate,
                               const DownloadCandidateRank &currentBest);
std::string SelectDownloadSearchFixtureName(const std::string &requestedFixtureName,
                                            const std::string &fixtureTypeName);
GdtfDownloadMatch SelectBestDownloadMatch(
    const GdtfDownloadRequest &request,
    const std::vector<GdtfCatalogEntry> &catalogEntries);
GdtfDownloadMatch SelectBestDownloadMatch(
    const std::string &requestedFixtureName,
    const std::string &fixtureTypeName,
    const std::string &requestedMode,
    const std::string &manufacturer,
    int requestedFootprint,
    const std::vector<GdtfCatalogEntry> &catalogEntries);

} // namespace gdtf_catalog_matcher
} // namespace mvr
