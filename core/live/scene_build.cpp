#include "capability/capability_catalog.h"
#include "command/command_json_serializer.h"
#include "live/build_internal.h"
#include "matrixutils.h"
#include "uuidutils.h"

#include <algorithm>
#include <set>

namespace perastage::live {
namespace {
using namespace building;
using Type = capability::ArgumentType;

bool Text(const Json &v) {
  if (!v.is_string())
    return false;
  auto &s = v.get_ref<const std::string &>();
  return s.size() <= 256 && std::ranges::none_of(s, [](unsigned char ch) { return ch < 32; });
}

bool Number(const Json &v) { return v.is_number() && std::abs(v.get<double>()) <= 10000000; }

bool Integer(const Json &v) {
  return v.is_number_integer() && v.get<double>() >= 0 && v.get<double>() <= 2147483647;
}

command::ArgumentValue Decode(Type type, const Json &v) {
  switch (type) {
  case Type::Boolean:
    if (v.is_boolean())
      return v.get<bool>();
    break;
  case Type::String:
    if (Text(v))
      return v.get<std::string>();
    break;
  case Type::Float64:
    if (Number(v))
      return v.get<double>();
    break;
  case Type::Int64:
    if (Integer(v))
      return v.get<int64_t>();
    break;
  case Type::StringList:
    if (v.is_array() && v.size() <= 64 && std::ranges::all_of(v, Text))
      return v.get<std::vector<std::string>>();
    break;
  case Type::Float64List:
    if (v.is_array() && v.size() <= 384 && std::ranges::all_of(v, Number))
      return v.get<std::vector<double>>();
    break;
  case Type::Int64List:
    if (v.is_array() && v.size() <= 64 && std::ranges::all_of(v, Integer))
      return v.get<std::vector<int64_t>>();
    break;
  }
  throw Failure{"invalid_argument"};
}

command::Request Request(const local_ipc::Request &wire, const Json &args) {
  auto *d = capability::Find(wire.value);
  Require(d && wire.value.starts_with("scene.build.") &&
              wire.operation == (d->kind == capability::OperationKind::Query ? "query" : "execute"),
          "unsupported_operation");
  Require(args.is_object(), "invalid_arguments");
  command::Request request{wire.value, {}};
  for (auto &a : d->arguments) {
    if (!args.contains(a.id)) {
      Require(!a.required, "missing_argument");
      continue;
    }
    const auto &v = args.at(a.id);
    auto value = Decode(a.type, v);
    if (a.type == Type::String && !(a.id == "uuid" && wire.value == "scene.build.assign"))
      Require(!v.get_ref<const std::string &>().empty(), "empty_argument");
    request.arguments.push_back({std::string(a.id), std::move(value)});
  }
  Require(args.size() == request.arguments.size(), "unknown_argument");
  return request;
}

std::vector<ObjectReference> Targets(const Json &a) {
  std::vector<ObjectReference> result;
  if (!a.contains("uuids"))
    return result;
  const auto &ids = a.at("uuids");
  Require(!ids.empty() && (!a.contains("kinds") || a.at("kinds").size() == ids.size()),
          "invalid_targets");
  std::set<std::string> seen;
  for (size_t i = 0; i < ids.size(); ++i) {
    std::string id = ids[i];
    Require(IsValidUuid(id) && seen.insert(id).second, "invalid_target_uuid");
    std::string kind = a.contains("kinds") ? a.at("kinds")[i].get<std::string>() : "truss";
    constexpr ObjectKind kinds[]{ObjectKind::Fixture, ObjectKind::Truss, ObjectKind::Support,
                                 ObjectKind::SceneObject, ObjectKind::Group};
    auto it =
        std::ranges::find_if(kinds, [&](auto k) { return kind == scene_identity::KindToken(k); });
    Require(it != std::end(kinds), "invalid_kind");
    result.push_back({*it, id});
  }
  return result;
}

Input Parse(const Json &a, std::string op, const BuildSession &session, const MvrScene &s) {
  Input in;
  in.operation = op;
  in.kind = a.value("kind", "");
  in.uuid = a.value("uuid", a.value("group_uuid", ""));
  in.name = a.value("name", "");
  in.layer = a.value("layer_uuid", "");
  in.position = a.value("position_uuid", "");
  in.classId = a.value("class_uuid", "");
  for (auto &id : {in.uuid, in.layer, in.position, in.classId})
    Require(id.empty() || IsValidUuid(id), "invalid_uuid");
  in.targets = Targets(a);
  if (a.contains("names")) {
    in.names = a.at("names").get<std::vector<std::string>>();
    Require(!in.names.empty(), "missing_names");
    for (auto &name : in.names)
      Require(name.find_first_not_of(' ') != std::string::npos, "empty_name");
  }
  if (a.contains("functions"))
    in.functions = a.at("functions").get<std::vector<std::string>>();
  if (a.contains("fixture_ids"))
    in.ids = a.at("fixture_ids").get<std::vector<int64_t>>();
  if (a.contains("poses")) {
    const auto &values = a.at("poses");
    Require(values.size() == 6 * in.names.size(), "invalid_placements");
    for (size_t i = 0; i < values.size(); i += 6) {
      auto pose = MatrixUtils::EulerToMatrix(values[i + 3].get<float>(), values[i + 4].get<float>(),
                                             values[i + 5].get<float>());
      for (size_t j = 0; j < 3; ++j)
        pose.o[j] = values[i + j].get<float>();
      in.poses.push_back(pose);
    }
  }
  in.length = a.value("length_mm", 0.f);
  in.width = a.value("width_mm", 0.f);
  in.height = a.value("height_mm", 0.f);
  in.depth = a.value("depth_mm", 100.f);
  in.diameter = a.value("diameter_mm", 0.f);
  if (a.contains("wall_mm"))
    in.wall = a.at("wall_mm").get<float>();
  in.mode = a.value("mode", "");
  if (a.contains("asset_id"))
    in.assets = scene_assets::Resolve(session.libraries, s, op == "fixtures" ? "fixture" : "truss",
                                      {a.at("asset_id").get<std::string>()});
  if (a.contains("asset_ids"))
    in.assets = scene_assets::Resolve(session.libraries, s, "truss",
                                      a.at("asset_ids").get<std::vector<std::string>>());
  return in;
}

Json Describe(const Plan &plan, const Input &in, bool preview) {
  Json out{{"objects", Properties(plan.scene, plan.affected)}, {"warnings", plan.warnings}};
  if (preview)
    for (auto &row : out["objects"])
      row.erase("uuid");
  if (!plan.definition.empty()) {
    out["uuid"] = plan.definition;
    if (plan.scene.groupObjects.contains(plan.definition))
      out["group"] = Properties(plan.scene, {{ObjectKind::Group, plan.definition}})[0];
  }
  if (in.operation == "run") {
    out["span_mm"] = plan.span;
    out["unfulfilled_mm"] = 0;
    out["requires_generic_consent"] = plan.generic;
    for (auto &piece : plan.segments)
      out["segments"].push_back({{"offset_mm", piece.offset},
                                 {"length_mm", piece.length},
                                 {"residual", piece.residual},
                                 {"asset_id", piece.asset},
                                 {"resolved", !piece.asset.empty()}});
  }
  if (in.operation == "fixtures" || in.operation == "trusses") {
    auto &a = in.assets.front();
    out["asset_id"] = a.id;
    for (auto &mode : a.modes)
      if (mode.name == in.mode)
        out["footprint"] = mode.footprint;
  }
  return out;
}

void Bound(const Json &out) { Require(out.dump().size() < 384 * 1024, "response_too_large"); }

Json Edit(const Json &a, std::string op, command::ExecutionContext &ctx, BuildSession &session,
          const scene_access::Flags &flags, command::Result &result, bool preview) {
  Require(!session.busy(), "scene_busy");
  const auto current = [&] { return !session.busy() && a.at("context") == session.revision(); };
  Require(current(), "stale_context");
  const auto family = op.substr(0, op.find('.'));
  const bool staged = family == "fixtures" || family == "trusses" || family == "run";
  if (staged)
    op = family;
  auto normalized = a;
  normalized.erase("preview_token");
  normalized.erase("accept_generic");
  // CLI integer literals and floating point values emitted by MCP denote the same pose.
  if (staged) {
    normalized["poses"] = a.at("poses").get<std::vector<double>>();
    if (a.contains("length_mm"))
      normalized["length_mm"] = a.at("length_mm").get<double>();
  }
  auto key = op + normalized.dump();
  if (staged && !preview)
    Require(session.preview == a.at("preview_token").get<std::string>() &&
                session.normalized == key,
            "stale_preview");
  auto input = Parse(a, op, session, ctx.scene);
  if (op.starts_with("group.") && !a.value("group_uuid", "").empty())
    CheckScope(ctx.scene, flags, {OrganizationKind::Group, input.uuid});
  if (op == "group.ungroup")
    Require(std::ranges::find(ctx.selection.groupObjects, input.uuid) ==
                ctx.selection.groupObjects.end(),
            "selected_group");
  auto plan = Prepare(ctx.scene, input, flags);
  Json out = Describe(plan, input, preview);
  if (op == "group.ungroup") {
    out["released_uuids"] = Json::array();
    auto &children = ctx.scene.groupObjects.at(input.uuid).children;
    out["released_count"] = children.size();
    for (auto &child : children) {
      if (out["released_uuids"].size() == 64)
        break;
      out["released_uuids"].push_back(child.uuid);
    }
  }
  if (!input.name.empty() && op.starts_with("definition.")) {
    out["name"] = input.kind == "layer" ? plan.scene.layers.at(plan.definition).name : input.name;
    out["kind"] = input.kind;
  }
  Bound(out);
  for (auto &asset : input.assets)
    Require(asset.verify(), "stale_asset");
  Require(current(), "stale_context");
  if (preview) {
    session.preview = GenerateUuid();
    session.normalized = key;
    out["preview_token"] = session.preview;
    return out;
  }
  Require(!plan.generic || a.value("accept_generic", false), "generic_consent_required");
  result.mutation = Publish(ctx, std::move(plan), current);
  if (result.mutation.sceneChanged) {
    session.preview.clear();
    session.normalized.clear();
  }
  out["records"] =
      Json::array({Json::parse(command::serialization::SerializeResultToJson(result))});
  out["parse_diagnostics"] = Json::array();
  return out;
}
} // namespace

ExecutionResult BuildScene(const local_ipc::Request &wire, command::ExecutionContext &ctx,
                           BuildSession &session, const scene_access::Flags &flags) {
  try {
    auto args = wire.argumentsJson.empty() ? Json::object()
                                           : Json::parse(wire.argumentsJson, nullptr, false);
    command::Result result;
    result.request = Request(wire, args);
    auto op = wire.value.substr(std::string_view("scene.build.").size());
    Json out;
    if (op == "context")
      out = {{"context", session.revision()}, {"busy", session.busy()}};
    else if (op == "assets" || op == "asset")
      out = Assets(session, ctx.scene, args);
    else if (op == "membership")
      out = Membership(ctx.scene, args);
    else if (op == "properties")
      out = {{"objects", Properties(ctx.scene, Targets(args))}};
    else
      out = Edit(args, op, ctx, session, flags, result, wire.operation == "query");
    if (wire.operation == "query")
      out["query_id"] = wire.value;
    out["success"] = true;
    if (wire.operation == "query")
      Bound(out);
    return {local_ipc::SuccessResponse(wire.requestId, out.dump()), result.mutation,
            result.mutation.sceneChanged};
  } catch (const Failure &f) {
    return {local_ipc::ErrorResponse(wire.requestId, f.code, "Scene request rejected: " + f.code),
            {}};
  } catch (const std::exception &) {
    return {local_ipc::ErrorResponse(wire.requestId, "build_failed",
                                     "Scene operation could not be completed."),
            {}};
  }
}
} // namespace perastage::live
