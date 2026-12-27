#include "live/build_internal.h"
#include "matrixutils.h"

namespace perastage::live::building {
namespace {
Json Reference(const MvrScene &scene, const ObjectReference &target, const std::string &key) {
  auto value = query::ReadProperty(scene, target, key + ".reference");
  if (auto ref = std::get_if<query::ReferenceValue>(&value.value))
    return {{"status", "value"}, {"uuid", ref->reference.uuid}, {"name", ref->name}};
  if (!value.legacyLabel.empty())
    return {{"status", "legacy"}, {"label", value.legacyLabel}};
  return {{"status",
           value.status == query::PropertyStatus::NotApplicable ? "not_applicable" : "missing"}};
}

void Details(Json &out, const Fixture &f) {
  out["fixture_id"] = f.fixtureId;
  out["fixture_id_text"] = f.fixtureIdText;
  out["mode"] = f.gdtfMode;
  out["model"] = f.typeName;
  out["function"] = f.function;
  out["address"] = f.address;
}

void Details(Json &out, const Truss &t) {
  out["model"] = t.model;
  out["dimensions_mm"] = {t.lengthMm, t.widthMm, t.heightMm};
  if (auto pipe = t.nativePipe) {
    out["pipe"] = {{"length_mm", pipe->lengthMm},
                   {"diameter_mm", pipe->diameterMm},
                   {"wall_mm", pipe->wallMm ? Json(*pipe->wallMm) : Json(nullptr)}};
  }
}

void Details(Json &out, const SceneObject &object) {
  if (object.kind != SceneObjectKind::VideoScreen)
    return;
  out["type"] = "video_screen";
  if (object.geometries.size() != 1 || object.geometries.front().modelFile != "primitive:cube")
    return;
  const auto &m = object.geometries.front().localTransform;
  out["dimensions_mm"] = {1000 * m.u[0], 1000 * m.v[1], 1000 * m.w[2]};
}
void Details(Json &, const Support &) {}
void Details(Json &out, const GroupObject &g) {
  out["member_count"] = g.children.size();
  for (auto &ref : g.children) {
    if (out["members"].size() >= 64)
      break;
    out["members"].push_back(ref.uuid);
  }
}
} // namespace

Json Properties(const MvrScene &scene, const std::vector<ObjectReference> &targets) {
  Json rows = Json::array();
  for (auto &ref : targets) {
    Json out{{"kind", scene_identity::KindToken(ref.kind)}, {"uuid", ref.uuid}};
    Visit(scene, ref, [&](const auto &node) {
      if constexpr (requires { node.instanceName; })
        out["name"] = node.instanceName;
      else
        out["name"] = node.name;
      out["xyz_mm"] = node.transform.o;
      out["rotation_degrees"] = MatrixUtils::MatrixToEuler(node.transform);
      Details(out, node);
    });
    for (auto key : {"layer", "group", "position", "class"})
      out[key] = Reference(scene, ref, key);
    rows.push_back(std::move(out));
  }
  return rows;
}

Json Membership(const MvrScene &scene, const Json &args) {
  const auto kind = args.at("kind");
  Require(kind == "position" || kind == "class", "invalid_kind");
  auto index = organization::BuildMembership(scene);
  auto &list = kind == "position" ? index.positions : index.classes;
  auto offset = args.value("offset", 0u);
  auto limit = args.value("limit", 16u);
  Require(limit && limit <= 32, "invalid_page");
  auto first = args.value("member_offset", 0u);
  Json rows = Json::array();
  constexpr const char *states[]{"definition", "unassigned", "missing", "legacy", "ambiguous"};
  for (size_t i = offset; i < list.size() && i < offset + limit; ++i) {
    auto &def = list[i];
    Json row{{"uuid", def.reference.uuid},
             {"name", def.name.value_or("")},
             {"status", states[static_cast<int>(def.membership)]},
             {"duplicate_name", def.duplicateName},
             {"retained", def.retainedMembers},
             {"member_count", def.members.size()},
             {"members", Json::array()}};
    for (size_t j = first; j < def.members.size() && j < first + 64; ++j) {
      const auto &ref = def.members[j];
      row["members"].push_back({{"kind", scene_identity::KindToken(ref.kind)}, {"uuid", ref.uuid}});
    }
    rows.push_back(std::move(row));
  }
  return {{"definitions", rows}, {"total", list.size()}};
}
} // namespace perastage::live::building
