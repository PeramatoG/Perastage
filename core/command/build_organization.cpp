#include "command/scene_build.h"
#include "layer_identity.h"
#include "layer_names.h"
#include "organization/allocate_scene_uuid.h"
#include "properties/scene_property_edits.h"

#include <algorithm>
namespace perastage::command::build {
namespace {
using namespace organization;
OrganizationKind Scope(const std::string &name) {
  if (name == "class")
    return OrganizationKind::Class;
  if (name == "position")
    return OrganizationKind::Position;
  if (name == "layer")
    return OrganizationKind::Layer;
  throw Failure{"invalid_scope"};
}

void Accept(Plan &p, EditResult r) {
  Require(r.status == Status::Changed || r.status == Status::Unchanged, "invalid_organization");
  p.changed |= r.status == Status::Changed;
  p.definition = r.uuid;
}

void Layer(Plan &p, const Input &in, const scene_access::Index &access) {
  auto &s = p.scene;
  if (in.uuid.empty()) {
    auto result = layerdomain::CreateInScene(s, in.name, [] {});
    Require(result.status != layerdomain::LayerStatus::DuplicateName, "duplicate_layer");
    Require(result.status == layerdomain::LayerStatus::Success, "invalid_layer_name");
    p.definition = result.layerUuid;
  } else {
    std::string name;
    Require(layerdomain::NormalizeLayerName(in.name, name).status ==
                layerdomain::LayerStatus::Success,
            "invalid_layer_name");
    for (auto &[id, layer] : s.layers)
      Require(id == in.uuid || layer.name != name, "duplicate_layer");
    Require(in.uuid != layerdomain::DefaultLayerUuid(), "reserved_layer");
    p.definition = in.uuid;
    auto &layer = s.layers.at(in.uuid);
    if (layer.name == name)
      return;
    auto check = [&](auto &objects, ObjectKind kind) {
      for (auto &[id, item] : objects) {
        if (item.layerUuid != in.uuid)
          continue;
        ObjectReference ref{kind, id};
        Require(!access.Validate(std::span(&ref, 1), true, true), "inaccessible_member");
      }
    };
    check(s.fixtures, ObjectKind::Fixture);
    check(s.trusses, ObjectKind::Truss);
    check(s.sceneObjects, ObjectKind::SceneObject);
    check(s.supports, ObjectKind::Support);
    check(s.groupObjects, ObjectKind::Group);
    layer.name = name;
    layerdomain::RefreshLayerLabels(s);
  }
  p.changed = true;
}

void DefinitionEdit(Plan &p, const Input &in, const scene_access::Flags &flags,
                    const scene_access::Index &access) {
  auto &s = p.scene;
  const auto kind = Scope(in.kind);
  if (in.operation == "definition.rename") {
    CheckScope(s, flags, {kind, in.uuid});
    if (kind != OrganizationKind::Layer) {
      auto index = BuildMembership(s);
      for (const auto &row : kind == OrganizationKind::Class ? index.classes : index.positions) {
        if (row.reference.uuid == in.uuid ||
            (kind == OrganizationKind::Position && row.name == s.positions.at(in.uuid)))
          Require(!row.retainedMembers && !access.Validate(row.members, true, true),
                  "inaccessible_member");
      }
    }
  }
  if (kind == OrganizationKind::Layer)
    return Layer(p, in, access);
  if (in.uuid.empty())
    Accept(p, Create(s, kind, in.name, [] {}));
  else
    Accept(p, Rename(s, {kind, in.uuid}, in.name, [] {}));
}

void AssignScope(Plan &p, const Input &in, const scene_access::Flags &flags) {
  auto &s = p.scene;
  const auto kind = Scope(in.kind);
  if (!in.uuid.empty())
    CheckScope(s, flags, {kind, in.uuid});
  if (kind != OrganizationKind::Layer) {
    Accept(p, Assign(s, {kind, in.uuid}, in.targets, [] {}));
    p.definition = in.uuid;
    return;
  }
  Require(!in.uuid.empty(), "missing_scope");
  p.definition = in.uuid;
  for (const auto &target : in.targets) {
    Visit(s, target, [&](auto &node) {
      if (node.layerUuid == in.uuid)
        return;
      Require(target.kind != ObjectKind::Group && node.parentGroupUuid.empty(), "grouped_target");
      Require(s.layers.contains(node.layerUuid), "missing_scope");
      std::erase(s.layers.at(node.layerUuid).childUUIDs, target.uuid);
      auto &children = s.layers.at(in.uuid).childUUIDs;
      if (std::ranges::find(children, target.uuid) == children.end())
        children.push_back(target.uuid);
      layerdomain::AssignLayer(s, node, in.uuid);
      p.changed = true;
    });
  }
}

void Group(Plan &p, const Input &in, const scene_access::Index &access) {
  auto &s = p.scene;
  GroupAction action;
  if (in.operation == "group.create")
    action = GroupAction::Create;
  else if (in.operation == "group.add")
    action = GroupAction::Add;
  else if (in.operation == "group.remove")
    action = GroupAction::Remove;
  else if (in.operation == "group.ungroup")
    action = GroupAction::Ungroup;
  else
    throw Failure{"invalid_operation"};
  if (action != GroupAction::Create) {
    const ObjectReference group{ObjectKind::Group, in.uuid};
    Require(!access.Validate(std::span(&group, 1), true, true), "inaccessible_group");
  }
  for (auto &ref : in.targets) {
    Visit(s, ref, [&](const auto &object) {
      if (action == GroupAction::Remove)
        Require(object.parentGroupUuid == in.uuid, "not_a_member");
      if (action == GroupAction::Add)
        Require(object.parentGroupUuid.empty() || object.parentGroupUuid == in.uuid,
                "already_grouped");
    });
  }
  Accept(p, EditHierarchy(s, action, in.targets, in.uuid, [] {}));
  if (action == GroupAction::Create) {
    Require(!p.definition.empty(), "invalid_group");
    auto named = Rename(s, {OrganizationKind::Group, p.definition}, in.name, [] {});
    Require(named.status == Status::Changed || named.status == Status::Unchanged, "invalid_name");
  } else
    p.definition = in.uuid;
}

void Names(Plan &p, const Input &in, const scene_access::Index &access) {
  Require(in.names.size() == in.targets.size() &&
              (!in.functions || in.functions->size() == in.targets.size()),
          "invalid_names");
  std::vector<query::PropertyEdit> edits;
  for (size_t i = 0; i < in.targets.size(); ++i) {
    const auto &ref = in.targets[i];
    if (ref.kind == ObjectKind::Group) {
      auto r = Rename(p.scene, {OrganizationKind::Group, ref.uuid}, in.names[i], [] {});
      Require(r.status == Status::Changed || r.status == Status::Unchanged, "invalid_name");
      p.changed |= r.status == Status::Changed;
    } else
      edits.push_back({ref, "object.name", in.names[i]});
    if (in.functions) {
      Require(ref.kind == ObjectKind::Fixture, "unsupported_function");
      edits.push_back({ref, "fixture.function", in.functions->at(i)});
    }
  }
  if (edits.empty())
    return;
  auto result = query::ApplyPropertyEdits(p.scene, edits, std::cref(access), [] {});
  Require(result.status == query::PropertyStatus::Value, "invalid_property");
  p.changed |= !result.affected.empty();
}
} // namespace

void Organize(Plan &p, const Input &in, const scene_access::Flags &flags,
              const scene_access::Index &access) {
  p.affected = in.targets;
  if (in.operation == "rename")
    return Names(p, in, access);
  if (in.operation == "assign")
    return AssignScope(p, in, flags);
  if (in.operation.starts_with("definition."))
    return DefinitionEdit(p, in, flags, access);
  Group(p, in, access);
}
} // namespace perastage::command::build
