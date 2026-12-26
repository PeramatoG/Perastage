#include "live/live_profile_replacement.h"
#include "command/catalog_operation_ids.h"
#include "command/command_json_serializer.h"
#include "command/profile_replacement.h"
#include "json.hpp"

#include <algorithm>

namespace perastage::live {
namespace {
using Json = nlohmann::ordered_json;
bool Text(const Json &value) {
  if (!value.is_string()) return false;
  const auto &s = value.get_ref<const std::string &>();
  return !s.empty() && s.size() <= 256 && s.find('\0') == std::string::npos;
}
} // namespace

ExecutionResult ReplaceProfiles(const local_ipc::Request &wire, command::ExecutionContext &context,
                                const DmxContext &dmx, const command::profiles::Package *asset) {
  const auto fail = [&](const std::string &code, const std::string &detail) {
    return ExecutionResult{local_ipc::ErrorResponse(wire.requestId, code, detail), {}};
  };
  const bool apply = wire.value == catalog::kReplaceApply;
  const auto args = Json::parse(wire.argumentsJson, nullptr, false);
  if (wire.operation != (apply ? "execute" : "query") ||
      (!apply && wire.value != catalog::kReplacePreview) ||
      !args.is_object() || args.size() != (apply ? 4 : 3) ||
      !args.contains("fixture_uuids") || !args.at("fixture_uuids").is_array() ||
      args.at("fixture_uuids").empty() || args.at("fixture_uuids").size() > 256 ||
      !std::ranges::all_of(args.at("fixture_uuids"), Text) ||
      !args.contains("rid") || !Text(args.at("rid")) ||
      !args.contains("mode") || !Text(args.at("mode")) ||
      (apply && (!args.contains("preview_token") || !Text(args.at("preview_token")))))
    return fail("invalid_arguments", "Provide explicit fixture UUIDs, RID and exact mode. Apply also needs a preview token.");
  const auto rid = args.at("rid").get<std::string>();
  if (rid.size() > 20 || rid.find_first_not_of("0123456789") != std::string::npos)
    return fail("invalid_arguments", "Expected a decimal Share revision ID.");
  if (dmx.provisional) return fail("scene_busy", "Finish the current scene edit first.");
  if (!asset || asset->rid != rid)
    return fail("asset_unavailable", "Download this RID in the current live session first.");
  const auto ids = args.at("fixture_uuids").get<std::vector<std::string>>();
  const auto mode = args.at("mode").get<std::string>();
  auto plan = command::profiles::Prepare(context, *asset, mode, ids, dmx.resolve,
                                          dmx.revision, dmx.sceneEpoch);
  if (!plan.error.empty())
    return fail(plan.error, plan.uuid + " " + (plan.detail.empty() ? plan.error : plan.detail));
  if (apply && args.at("preview_token") != plan.token)
    return fail("stale_preview", "Preview this batch again before applying.");
  Json out{{"success", true}, {"rid", asset->rid}, {"sha256", asset->digest},
           {"mode", mode}, {"model", asset->description.fixtureTypeName},
           {"change_count", plan.changes.size()}, {"fixtures", Json::array()}, {"findings", Json::array()}};
  for (const auto &id : ids) {
    const auto &f = context.scene.fixtures.at(id);
    out["fixtures"].push_back({{"uuid", id}, {"previous_model", f.typeName},
        {"previous_mode", f.gdtfMode}, {"address", f.address},
        {"changed", std::ranges::any_of(plan.changes, [&](const auto &item) { return item.first == id; })}});
  }
  for (const auto &f : plan.findings)
    out["findings"].push_back({{"code", f.code}, {"uuid", f.uuid}, {"severity", "warning"},
        {"other_uuid", f.otherUuid}, {"address", f.address}, {"detail", f.detail}});
  if (out.dump().size() > 512 * 1024) return fail("response_too_large", "Use a smaller batch.");
  command::Result result;
  if (apply) {
    result.request = command::Request{wire.value, {{"fixture_uuids", ids}, {"rid", asset->rid},
        {"mode", mode}, {"preview_token", plan.token}}};
    try {
      result.mutation = command::profiles::Publish(context, plan, *asset);
    } catch (...) {
      return fail("publication_failed", "The replacement transaction could not be committed.");
    }
    out["records"] = Json::array({Json::parse(command::serialization::SerializeResultToJson(result))});
    out["parse_diagnostics"] = Json::array();
  } else {
    out["preview_token"] = plan.token;
    out["query_id"] = wire.value;
  }
  return {local_ipc::SuccessResponse(wire.requestId, out.dump()), result.mutation,
          result.mutation.sceneChanged};
}
} // namespace perastage::live
