#include "live/live_catalog_adapter.h"

#include "capability/capability_catalog.h"
#include "json.hpp"
#include "local_ipc/credential.h"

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
    } else if (key == "general") out.general = value;
    else if (key == "manufacturer") out.manufacturer = value;
    else if (key == "model") out.model = value;
    else if (key == "mode") out.mode = value;
    else if (key == "fixture_uuid") out.fixtureUuid = value;
    else return false;
  }
  if (out.operation == kRank) {
    if (out.fixtureUuid.empty() && out.model.empty()) return false;
    if (!out.fixtureUuid.empty() && (count != 1 + args.count("limit"))) return false;
  }
  return count == args.size();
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
  auto result = pending_.get();
  if (!id_.empty()) completed_ = std::move(result);
  return false;
}

void CatalogEndpoint::Invalidate() {
  ++generation_;
  cancel_ = true;
  id_.clear();
  completed_.clear();
}

void CatalogEndpoint::Stop() {
  Invalidate();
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
  // Native credential prompts may re-enter the event loop during preparation.
  const auto generation = generation_;
  auto input = prepare(request);
  if (generation != generation_)
    return local_ipc::ErrorResponse(wire.requestId, "stale_session", "Authorize this project again.");
  if (!input.error.empty()) return reply(Envelope({}, wire.value, "failed", input.error));
  cancel_ = false;
  const auto nonce = local_ipc::RandomKey();
  if (nonce.empty()) return local_ipc::ErrorResponse(wire.requestId, "unavailable", "Cannot start job.");
  id_ = std::to_string(std::stoull(nonce.substr(0, 16), nullptr, 16));
  pending_ = std::async(std::launch::async, [this, request, input = std::move(input), id = id_]() mutable {
    try {
      if (cancel_) return Envelope(id, request.operation, "cancelled", "cancelled");
      const auto result = input.run([this] { return cancel_.load(); });
      if (result.error == "cancelled")
        return Envelope(id, request.operation, "cancelled", "cancelled");
      auto response = Envelope(id, request.operation, result.error.empty() ? "completed" : "failed",
                               result.error, Json::parse(result.payload));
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
