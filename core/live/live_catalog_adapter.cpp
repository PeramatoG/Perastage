#include "live/live_catalog_adapter.h"

#include "capability/capability_catalog.h"
#include "json.hpp"

#include <algorithm>
#include <chrono>

namespace perastage::live {
namespace {
using namespace catalog;
using Json = nlohmann::ordered_json;

bool Decode(const local_ipc::Request &wire, Request &out) {
  const auto *descriptor = capability::Find(wire.value);
  if (!descriptor || !wire.value.starts_with("scene.gdtf.") ||
      wire.operation != (descriptor->kind == capability::OperationKind::Query ? "query" : "execute"))
    return false;
  const auto args = wire.argumentsJson.empty() ? Json::object() : Json::parse(wire.argumentsJson);
  out.operation = wire.value;
  std::size_t count = 0;
  for (const auto &field : descriptor->arguments) {
    const std::string key(field.id);
    if (!args.contains(key)) {
      if (field.required) return false;
      continue;
    }
    ++count;
    const auto &v = args.at(key);
    if (field.type == capability::ArgumentType::Int64) {
      const auto maximum = key == "limit" ? 20 : key == "footprint" ? 512 : 100000000;
      if (!v.is_number_integer() || v < (key == "offset" ? 0 : 1) || v > maximum) return false;
      if (key == "offset") out.offset = v.get<std::size_t>();
      else if (key == "limit") out.limit = v.get<std::size_t>();
      else out.footprint = v.get<int>();
      continue;
    }
    if (!v.is_string()) return false;
    const auto value = v.get<std::string>();
    if (value.empty() || value.size() > 256 || value.find_first_not_of(' ') == std::string::npos ||
        std::any_of(value.begin(), value.end(), [](unsigned char ch) { return ch < 32; })) return false;
    if (key == "rid" || key == "job_id") {
      if (value.size() > 20 || value.find_first_not_of("0123456789") != std::string::npos) return false;
      if (key == "rid") out.rid = value;
      else out.jobId = value;
    } else if (key == "general") out.filter.general = value;
    else if (key == "manufacturer") out.filter.manufacturer = value;
    else if (key == "model") out.filter.fixture = value;
    else if (key == "mode") out.mode = value;
    else if (key == "fixture_uuid") out.fixtureUuid = value;
    else return false;
  }
  if (out.operation == kRank) {
    if (out.fixtureUuid.empty() && out.filter.fixture.empty()) return false;
    if (!out.fixtureUuid.empty() && (count != 1 + args.count("limit"))) return false;
  }
  return count == args.size();
}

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

std::string Envelope(const std::string &id, const std::string &operation,
                     const std::string &state, const std::string &error = {}, Json data = Json::object()) {
  data["job_id"] = id;
  data["operation_id"] = operation;
  data["state"] = state;
  data["success"] = error.empty();
  if (!error.empty()) data["error"] = error;
  if (error == "login_required") data["action"] = "Sign in to GDTF Share in Perastage and save credentials.";
  return data.dump();
}
} // namespace

bool CatalogEndpoint::Running() {
  if (!pending_.valid()) return false;
  if (pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return true;
  completed_ = pending_.get();
  return false;
}

void CatalogEndpoint::Stop() {
  cancel_ = true;
  if (pending_.valid()) pending_.wait();
}

std::string CatalogEndpoint::Handle(const local_ipc::Request &wire, const Prepare &prepare) {
  Request request;
  if (!Decode(wire, request))
    return local_ipc::ErrorResponse(wire.requestId, "invalid_arguments", "Invalid catalog operation or arguments.");
  auto reply = [&](const std::string &value) { return local_ipc::SuccessResponse(wire.requestId, value); };
  if (!request.jobId.empty()) {
    if (id_ != request.jobId)
      return local_ipc::ErrorResponse(wire.requestId, "unknown_job", "Unknown or expired catalog job.");
    if (!Running()) return reply(completed_);
    if (request.operation == kCancel) cancel_ = true;
    return reply(Envelope(id_, wire.value, cancel_ ? "cancelling" : "running"));
  }
  if (Running()) return local_ipc::ErrorResponse(wire.requestId, "busy", "A catalog job is already running.");
  auto input = prepare(request);
  if (!input.error.empty()) return reply(Envelope({}, wire.value, "failed", input.error));
  cancel_ = false;
  id_ = std::to_string(++sequence_);
  pending_ = std::async(std::launch::async, [this, request, input = std::move(input), id = id_]() mutable {
    try {
      if (input.prepareRank) input.prepareRank(input, [this] { return cancel_.load(); });
      const auto result = catalog_.Run(request, input, [this] { return cancel_.load(); });
      if (result.error == "cancelled" ||
          (cancel_ && !result.asset && request.operation != kRefresh))
        return Envelope(id, request.operation, "cancelled", "cancelled");
      auto response = Envelope(id, request.operation, result.error.empty() ? "completed" : "failed",
                               result.error, Render(request, input, result));
      if (response.size() > 1024 * 1024)
        return Envelope(id, request.operation, "failed", "response_too_large");
      return response;
    } catch (...) {
      return Envelope(id, request.operation, "failed", "catalog_error");
    }
  });
  return reply(Envelope(id_, wire.value, "running"));
}
} // namespace perastage::live
