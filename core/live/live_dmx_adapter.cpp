#include "live/live_dmx_adapter.h"

#include "capability/capability_catalog.h"
#include "command/command_dmx.h"
#include "command/command_json_serializer.h"
#include "json.hpp"

#include <algorithm>
#include <limits>

namespace perastage::live {
namespace {
using Json = nlohmann::ordered_json;
using namespace command::dmx;

bool Decode(const local_ipc::Request &request, Options &o, command::Request &typed) {
  const auto args = request.argumentsJson.empty() ? Json::object() : Json::parse(request.argumentsJson);
  const auto *descriptor = capability::Find(request.value);
  if (!descriptor || args.size() > descriptor->arguments.size()) return false;
  typed.commandId = o.operation = request.value;
  for (const auto &field : descriptor->arguments) {
    const std::string key(field.id);
    if (!args.contains(key)) {
      if (field.required) return false;
      continue;
    }
    const auto &v = args.at(key);
    if (field.type == capability::ArgumentType::StringList) {
      if (!v.is_array() || v.empty() || !std::all_of(v.begin(), v.end(),
          [](const Json &entry) { return entry.is_string(); })) return false;
      auto &values = key == "fixture_uuids" ? o.uuids : o.values;
      values = v.get<std::vector<std::string>>();
      typed.arguments.push_back({key, values});
    } else if (field.type == capability::ArgumentType::Int64) {
      if (!v.is_number_integer() || v < 1 || v > std::numeric_limits<int>::max()) return false;
      const int value = v.get<int>();
      if (key == "universe") o.universe = value;
      else if (key == "start_channel") o.startChannel = value;
      else o.startUniverse = value;
      typed.arguments.push_back({key, std::int64_t(value)});
    } else {
      if (!v.is_string()) return false;
      auto &value = key == "scope" ? o.scope : o.token;
      value = v.get<std::string>();
      typed.arguments.push_back({key, value});
    }
  }
  return typed.arguments.size() == args.size() &&
      !(o.scope == "selection" && (args.contains("start_channel") || args.contains("start_universe")));
}

Json Rows(const Report &report, const std::string &operation) {
  Json rows = Json::array();
  for (const auto &r : report.rows) {
    Json row{{"uuid", r.uuid}, {"mode", r.mode}};
    if (operation == kModes) {
      auto &modes = row["modes"] = Json::array();
      for (const auto &m : r.modes) {
        Json footprints = Json::object();
        for (auto [key, width] : m.footprints) footprints[std::to_string(key)] = width;
        modes.push_back({{"name", m.name}, {"resolved", m.resolved},
                         {"footprints_by_gdtf_break", footprints}});
      }
    } else {
      row["address"] = r.address;
      if (operation == kPatch) {
        auto &starts = row["mvr_breaks"] = Json::object();
        for (const auto &[key, start] : r.starts)
          starts[key] = std::to_string(start.universe) + "." + std::to_string(start.channel);
        auto &ranges = row["occupancy"] = Json::array();
        for (const auto &range : r.occupancy)
          ranges.push_back({range.mvrBreak, range.universe, range.first, range.last});
      } else {
        row["previous_address"] = r.previousAddress;
        row["previous_mode"] = r.previousMode;
      }
    }
    rows.push_back(std::move(row));
  }
  return rows;
}
} // namespace

std::optional<ExecutionResult> TryDmx(const local_ipc::Request &request,
    command::ExecutionContext &context, const DmxContext &dmx) {
  const auto &id = request.value;
  const bool query = request.operation == "query";
  if (!(query && (id == kPatch || id == kValidate || id == kModes || id == kPreview)) &&
      !(request.operation == "execute" && (id == kUpdate || id == kMode || id == kApply)))
    return std::nullopt;

  Options options;
  command::Request typed;
  if (!Decode(request, options, typed))
    return ExecutionResult{local_ipc::ErrorResponse(request.requestId, "invalid_arguments",
        "Invalid fields, types or range for " + id + "."), {}};
  // Preparing a mutation cancels a desktop gesture and restores its original
  // scene. Never validate a plan against the provisional gesture coordinates.
  if (dmx.provisional && (!query || id == kPreview))
    return ExecutionResult{local_ipc::ErrorResponse(request.requestId, "scene_busy",
        "Finish the current scene edit and retry."), {}};
  auto report = Execute(options, context, dmx.resolve, dmx.revision, dmx.sceneEpoch);
  auto &result = report.result;
  if (query && !result.Success())
    return ExecutionResult{local_ipc::ErrorResponse(request.requestId,
        result.diagnostics.front().code, result.diagnostics.front().message), {}};
  Json output{{"success", result.Success()}, {"fixtures", Rows(report, id)},
              {"findings", Json::array()}};
  if (!report.token.empty()) output["preview_token"] = report.token;
  for (const auto &f : report.findings) {
    Json finding{{"uuid", f.uuid}, {"code", f.code},
                 {"severity", result.Success() ? "warning" : "error"}};
    if (!f.detail.empty()) finding["detail"] = f.detail;
    if (!f.otherUuid.empty()) {
      finding["other_uuid"] = f.otherUuid;
      finding["address"] = f.address;
    }
    output["findings"].push_back(std::move(finding));
  }
  if (query) output["query_id"] = id;
  else {
    result.request = std::move(typed);
    output["records"] = Json::array({Json::parse(
        command::serialization::SerializeResultToJson(result))});
    output["parse_diagnostics"] = Json::array();
  }
  return ExecutionResult{local_ipc::SuccessResponse(request.requestId, output.dump()),
                         result.mutation, result.mutation.sceneChanged};
}
} // namespace perastage::live
