#include "gdtf/live_catalog.h"
#include "json.hpp"

namespace perastage::catalog {
namespace {
using Json = nlohmann::ordered_json;

const char *Confidence(matcher::MatchConfidence confidence) {
  using C = matcher::MatchConfidence;
  switch (confidence) {
  case C::Safe: return "safe";
  case C::Review: return "review";
  case C::Ambiguous: return "ambiguous";
  case C::NoMatch: return "no_match";
  }
  return "no_match";
}

Json Modes(const std::vector<matcher::GdtfCatalogModeCandidate> &modes) {
  Json rows = Json::array();
  for (const auto &mode : modes)
    rows.push_back({{"name", mode.name}, {"footprint", mode.footprint > 0 ? Json(mode.footprint) : Json(nullptr)},
                    {"unsupported_breaks", mode.unsupportedBreaks}});
  return rows;
}

template<class T>
Json Identity(const T &entry) {
  Json row{{"manufacturer", entry.manufacturer}, {"model", entry.fixtureName},
           {"revision", entry.revision}, {"uploader", entry.uploader}, {"creator", entry.creator},
           {"modes", Modes(entry.modes)}};
  if (!entry.rid.empty()) row["rid"] = entry.rid;
  return row;
}

Json Ranking(const matcher::CandidateRanking &ranking) {
  Json output{{"confidence", Confidence(ranking.confidence)}, {"candidates", Json::array()},
              {"recommended_rid", nullptr}, {"automatic_download_rid", nullptr}};
  if (ranking.recommendedRid) output["recommended_rid"] = *ranking.recommendedRid;
  if (ranking.downloadRid) output["automatic_download_rid"] = *ranking.downloadRid;
  for (const auto &candidate : ranking.candidates) {
    auto row = Identity(candidate);
    row["confidence"] = Confidence(candidate.confidence);
    row["model_safe"] = candidate.modelSafe;
    row["automatic_safe"] = candidate.automaticSafe;
    row["reasons"] = candidate.reasons;
    row["warnings"] = candidate.warnings;
    row["selected_mode"] = candidate.selectedMode;
    row["manufacturer_match"] = candidate.rank.manufacturerMatch;
    row["footprint_match"] = candidate.rank.footprintMatch;
    output["candidates"].push_back(std::move(row));
  }
  return output;
}

Json Render(const Request &request, const Input &input, const Result &result) {
  Json out{{"catalog_state", result.state}, {"source", result.source},
           {"records", result.records}, {"missing_rid", result.missingRid}};
  if (result.age >= 0) out["age_seconds"] = result.age;
  if (!result.timestamp.empty()) out["catalog_timestamp"] = result.timestamp;
  if (!result.updatedAt.empty()) out["updated_at"] = result.updatedAt;
  if (!result.fingerprint.empty()) out["generation"] = result.fingerprint;
  if (request.operation == kRank) {
    out["dictionary"] = input.dictionaryMode ? Json{{"matched", true}, {"mode", *input.dictionaryMode}}
                                              : Json{{"matched", false}};
    if (!request.fixtureUuid.empty()) out["fixture_uuid"] = request.fixtureUuid;
    if (result.ranking) out["ranking"] = Ranking(*result.ranking);
  }
  if (request.operation == kSearch || request.operation == kRevision) {
    out["entries"] = Json::array();
    if (request.operation == kSearch) {
      out["total"] = result.total;
      out["offset"] = request.offset;
      out["next_offset"] = result.next ? Json(*result.next) : Json(nullptr);
    }
    for (const auto &entry : result.entries) {
      auto row = Identity(entry);
      row["share_uuid"] = entry.uuid;
      row["downloadable"] = entry.downloadable && !entry.rid.empty();
      row["modified"] = entry.lastModifiedText;
      row["version"] = entry.version;
      if (entry.fileSizeBytes) row["bytes"] = *entry.fileSizeBytes;
      if (auto rating = gdtf_catalog_browser::MeaningfulRating(entry.ratingText)) row["rating"] = *rating;
      out["entries"].push_back(std::move(row));
    }
  }
  if (result.asset) {
    const auto &asset = *result.asset;
    const auto &profile = asset.profile;
    out["asset"] = {{"rid", request.rid}, {"sha256", asset.id}, {"filename", asset.filename},
                    {"library_folder", asset.folder},
                    {"manufacturer", profile.manufacturer}, {"model", profile.model},
                    {"fixture_type_id", profile.fixtureTypeId}, {"actual_modes", Modes(profile.modes)}};
  }
  return out;
}

} // namespace

Job MakeJob(std::shared_ptr<Catalog> catalog, Request request, Input input) {
  if (!input.error.empty()) return {input.error, {}};
  return {{}, [catalog = std::move(catalog), request = std::move(request),
               input = std::move(input)](const Cancel &stop) mutable -> JobResult {
    if (input.prepareRank) input.prepareRank(input, stop);
    const auto result = catalog->Run(request, input, stop);
    if (result.error == "cancelled" || (stop() && !result.asset && request.operation != kRefresh))
      return {"cancelled", {}};
    auto payload = Render(request, input, result).dump();
    if (payload.size() > 1024 * 1024) return {"response_too_large", "{}"};
    return {result.error, std::move(payload)};
  }};
}
} // namespace perastage::catalog
