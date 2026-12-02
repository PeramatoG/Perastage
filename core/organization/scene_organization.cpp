// This file is part of Perastage. License: GPL-3.0-or-later.
#include "organization/scene_organization.h"

#include "organization/allocate_scene_uuid.h"

#include "utf8_utils.h"
#include "uuidutils.h"

#include <tinyxml2.h>

#include <algorithm>
#include <array>
#include <unordered_set>

namespace perastage::organization {
namespace {
using scene_identity::ObjectKind;

template <class Scene, class Visit>
bool VisitObject(Scene &scene, const ObjectReference &target, Visit visit) {
  auto lookup = [&](auto &objects) {
    const auto found = objects.find(target.uuid);
    if (found == objects.end() || target.uuid.empty() || found->second.uuid != target.uuid)
      return false;
    visit(found->second);
    return true;
  };
  switch (target.kind) {
  case ObjectKind::Fixture: return lookup(scene.fixtures);
  case ObjectKind::Truss: return lookup(scene.trusses);
  case ObjectKind::Support: return lookup(scene.supports);
  case ObjectKind::SceneObject: return lookup(scene.sceneObjects);
  case ObjectKind::Group: return lookup(scene.groupObjects);
  }
  return false;
}

template <class Visit> void VisitObjects(const MvrScene &scene, Visit visit) {
  auto scan = [&](const auto &objects, ObjectKind kind) {
    for (const auto &[uuid, object] : objects)
      visit(ObjectReference{kind, uuid}, object);
  };
  scan(scene.fixtures, ObjectKind::Fixture);
  scan(scene.trusses, ObjectKind::Truss);
  scan(scene.supports, ObjectKind::Support);
  scan(scene.sceneObjects, ObjectKind::SceneObject);
  scan(scene.groupObjects, ObjectKind::Group);
}

bool SupportsAssignment(OrganizationKind kind, ObjectKind object) {
  return kind == OrganizationKind::Class ||
      (kind == OrganizationKind::Position && object != ObjectKind::Group &&
       object != ObjectKind::SceneObject);
}

bool DefinitionExists(const MvrScene &scene, const OrganizationReference &ref) {
  if (ref.kind == OrganizationKind::Class)
    return scene.classes.contains(ref.uuid);
  if (ref.kind == OrganizationKind::Position)
    return scene.positions.contains(ref.uuid);
  if (ref.kind == OrganizationKind::Group)
    return scene.groupObjects.contains(ref.uuid);
  return false;
}

bool ValidName(const std::string &name) {
  return IsValidUtf8(name) && name.find_first_not_of(' ') != std::string::npos &&
         std::none_of(name.begin(), name.end(), [](unsigned char ch) {
           return ch < 0x20 || ch == 0x7f;
         });
}

template <class Visit> void VisitRetained(const MvrScene &scene, Visit visit) {
  for (const auto &source : scene.sourceStructures)
    if (source)
      for (const auto &node : source->nodes)
        if (!node.modeled)
          visit(node);
}

void CountRetained(const MvrScene &scene, auto classReference, auto positionReference) {
  VisitRetained(scene, [&](const MvrSourceNode &node) {
    tinyxml2::XMLDocument xml;
    xml.Parse(node.xml.c_str());
    const auto *root = xml.RootElement();
    if (!root)
      return;
    for (auto *child = root->FirstChildElement(); child; child = child->NextSiblingElement()) {
      const auto name = std::string_view(child->Name());
      if (child->GetText() && name == "Classing")
        classReference(CanonicalizeUuid(child->GetText()));
      if (child->GetText() && name == "Position")
        positionReference(CanonicalizeUuid(child->GetText()));
    }
  });
}

constexpr auto kMembershipStates = static_cast<std::size_t>(Membership::Ambiguous) + 1;
using Rows = std::array<std::unordered_map<std::string, Definition>, kMembershipStates>;

Definition &Ensure(Rows &rows, OrganizationKind kind, Membership state,
                   const std::string &id, std::optional<std::string> name = {}) {
  auto &bucket = rows[static_cast<std::size_t>(state)];
  if (const auto found = bucket.find(id); found != bucket.end())
    return found->second;
  return bucket.emplace(id, Definition{{kind, id}, std::move(name), state}).first->second;
}

void Finish(Rows &rows, std::vector<Definition> &output) {
  DefinitionIdentityLabels labels;
  for (const auto state : {Membership::Definition, Membership::Missing})
    for (const auto &[id, row] : rows[static_cast<std::size_t>(state)])
      labels.Add(id, row.name.value_or(""));
  for (auto &bucket : rows) {
    const auto first = output.size();
    for (auto &[id, row] : bucket) {
      std::ranges::sort(row.members, [](const auto &lhs, const auto &rhs) {
        return lhs.kind == rhs.kind ? lhs.uuid < rhs.uuid : lhs.kind < rhs.kind;
      });
      row.duplicateName = row.name && labels.NameIsDuplicate(*row.name);
      row.disambiguator = labels.Disambiguator(id);
      output.push_back(std::move(row));
    }
    std::ranges::sort(output.begin() + first, output.end(), {}, [](const auto &row) {
      return std::string_view(row.reference.uuid);
    });
  }
}

} // namespace

MembershipIndex BuildMembership(const MvrScene &scene) {
  Rows classes, positions;
  for (const auto &[id, def] : scene.classes)
    Ensure(classes, OrganizationKind::Class, Membership::Definition, id, def.name);
  for (const auto &[id, name] : scene.positions)
    Ensure(positions, OrganizationKind::Position, Membership::Definition, id, name);
  Ensure(classes, OrganizationKind::Class, Membership::Unassigned, {});
  Ensure(positions, OrganizationKind::Position, Membership::Unassigned, {});
  auto classRow = [&](const std::string &id) -> Definition & {
    const auto state = id.empty() ? Membership::Unassigned :
        scene.classes.contains(id) ? Membership::Definition : Membership::Missing;
    return Ensure(classes, OrganizationKind::Class, state, id);
  };
  auto positionRow = [&](const PositionKey &key) -> Definition & {
    using enum PositionState;
    switch (key.state) {
    case Resolved: return Ensure(positions, OrganizationKind::Position, Membership::Definition, key.value);
    case LegacyLabel: return Ensure(positions, OrganizationKind::Position, Membership::Legacy, key.value, key.value);
    case AmbiguousLabel: return Ensure(positions, OrganizationKind::Position, Membership::Ambiguous, key.value, key.value);
    case MissingReference: return Ensure(positions, OrganizationKind::Position, Membership::Missing, key.value);
    case Unassigned: return Ensure(positions, OrganizationKind::Position, Membership::Unassigned, {});
    }
    return Ensure(positions, OrganizationKind::Position, Membership::Missing, key.value);
  };
  const PositionIndex index(scene);
  VisitObjects(scene, [&](const ObjectReference &target, const auto &object) {
    classRow(object.classing).members.push_back(target);
    if constexpr (requires { object.position; }) {
      // A label-only owner is kept separate even if it can be resolved for rigging.
      const auto key = index.HasLabelOnly(object.position, object.positionName)
          ? PositionKey{index.IsAmbiguousName(object.positionName) ? PositionState::AmbiguousLabel
                                                                 : PositionState::LegacyLabel,
                        object.positionName}
          : index.For(object);
      positionRow(key).members.push_back(target);
    }
  });
  CountRetained(scene,
      [&](const auto &id) { if (!id.empty()) ++classRow(id).retainedMembers; },
      [&](const auto &id) { if (!id.empty()) ++positionRow(index.Resolve(id, {})).retainedMembers; });
  MembershipIndex result;
  Finish(classes, result.classes);
  Finish(positions, result.positions);
  return result;
}

std::vector<ObjectReference> SelectedObjects(const scene_grouping::ObjectSelection &selection) {
  std::vector<ObjectReference> result;
  auto add = [&](ObjectKind kind, const auto &ids) {
    for (const auto &id : ids)
      result.push_back({kind, id});
  };
  add(ObjectKind::Fixture, selection.fixtures);
  add(ObjectKind::Truss, selection.trusses);
  add(ObjectKind::Support, selection.supports);
  add(ObjectKind::SceneObject, selection.sceneObjects);
  add(ObjectKind::Group, selection.groupObjects);
  return result;
}

scene_grouping::ObjectSelection MakeSelection(std::span<const ObjectReference> objects) {
  scene_grouping::ObjectSelection selection;
  for (const auto &object : objects) {
    switch (object.kind) {
    case ObjectKind::Fixture: selection.fixtures.push_back(object.uuid); break;
    case ObjectKind::Truss: selection.trusses.push_back(object.uuid); break;
    case ObjectKind::Support: selection.supports.push_back(object.uuid); break;
    case ObjectKind::SceneObject: selection.sceneObjects.push_back(object.uuid); break;
    case ObjectKind::Group: selection.groupObjects.push_back(object.uuid); break;
    }
  }
  return selection;
}

EditResult Create(MvrScene &scene, OrganizationKind kind, const std::string &name,
                  const BeforeChange &before) {
  if (!ValidName(name))
    return {Status::InvalidName};
  if (kind != OrganizationKind::Class && kind != OrganizationKind::Position)
    return {Status::Unsupported};
  if (kind == OrganizationKind::Position &&
      std::ranges::any_of(scene.positions, [&](const auto &entry) { return entry.second == name; }))
    return {Status::InvalidName};
  auto id = AllocateSceneUuid(scene);
  if (id.empty())
    return {Status::InvalidTarget};
  before();
  if (kind == OrganizationKind::Class)
    scene.classes.emplace(id, MvrClass{name});
  else
    scene.positions.emplace(id, name);
  return {Status::Changed, std::move(id)};
}

EditResult Rename(MvrScene &scene, const OrganizationReference &ref,
                  const std::string &name, const BeforeChange &before) {
  if (!DefinitionExists(scene, ref))
    return {Status::InvalidTarget};
  if (!ValidName(name))
    return {Status::InvalidName};
  if (ref.kind == OrganizationKind::Class) {
    auto &value = scene.classes.at(ref.uuid).name;
    if (value == name)
      return {Status::Unchanged};
    before();
    value = name;
  } else {
    auto &value = ref.kind == OrganizationKind::Position
        ? scene.positions.at(ref.uuid) : scene.groupObjects.at(ref.uuid).name;
    if (value == name)
      return {Status::Unchanged};
    const PositionIndex positions(scene);
    if (ref.kind == OrganizationKind::Position) {
      const auto duplicates = std::ranges::count_if(scene.positions, [&](const auto &entry) {
        return entry.second == value;
      });
      if (std::ranges::any_of(scene.positions, [&](const auto &entry) {
            return entry.first != ref.uuid && entry.second == name;
          }))
        return {Status::InvalidName};
      if (!value.empty() && duplicates > 1) {
        bool ambiguous = false;
        VisitObjects(scene, [&](const ObjectReference &, const auto &object) {
          if constexpr (requires { object.position; })
            ambiguous |= positions.HasLabelOnly(object.position, object.positionName) && object.positionName == value;
        });
        if (ambiguous)
          return {Status::Referenced};
      }
    }
    const auto previous = value;
    before();
    value = name;
    if (ref.kind == OrganizationKind::Position) {
      const auto update = [&](auto &objects) {
        for (auto &[id, object] : objects)
          if (object.position == ref.uuid ||
              (positions.HasLabelOnly(object.position, object.positionName) && object.positionName == previous)) {
            object.position = ref.uuid;
            object.positionName = name;
          }
      };
      update(scene.fixtures);
      update(scene.trusses);
      update(scene.supports);
    }
  }
  return {Status::Changed, ref.uuid};
}

EditResult EraseUnused(MvrScene &scene, const OrganizationReference &ref,
                       const BeforeChange &before) {
  if (!DefinitionExists(scene, ref))
    return {Status::InvalidTarget};
  if (ref.kind != OrganizationKind::Class && ref.kind != OrganizationKind::Position)
    return {Status::Unsupported};
  bool retained = false;
  const auto match = [&](const std::string &id) { retained |= id == ref.uuid; };
  const auto ignore = [](const std::string &) {};
  if (ref.kind == OrganizationKind::Class)
    CountRetained(scene, match, ignore);
  else
    CountRetained(scene, ignore, match);
  for (const auto &issue : scene.preservationIssues)
    if (issue.kind == MvrPreservationIssueKind::StandardData &&
        (issue.node == "Classing" || issue.node == "Position") &&
        issue.originalInformation.find(ref.uuid) != std::string::npos)
      retained = true;
  if (retained)
    return {Status::Retained};
  const PositionIndex positions(scene);
  bool referenced = false;
  VisitObjects(scene, [&](const ObjectReference &, const auto &object) {
    if (ref.kind == OrganizationKind::Class)
      referenced |= object.classing == ref.uuid;
    else if constexpr (requires { object.position; })
      referenced |= object.position == ref.uuid ||
          (positions.HasLabelOnly(object.position, object.positionName) &&
           object.positionName == scene.positions.at(ref.uuid));
  });
  if (referenced)
    return {Status::Referenced};
  before();
  if (ref.kind == OrganizationKind::Class)
    scene.classes.erase(ref.uuid);
  else
    scene.positions.erase(ref.uuid);
  return {Status::Changed, ref.uuid};
}

EditResult Assign(MvrScene &scene, const OrganizationReference &ref,
                  std::span<const ObjectReference> targets, const BeforeChange &before) {
  if (ref.kind != OrganizationKind::Class && ref.kind != OrganizationKind::Position)
    return {Status::Unsupported};
  if (!ref.uuid.empty() && !DefinitionExists(scene, ref))
    return {Status::InvalidTarget};
  if (targets.empty())
    return {Status::InvalidTarget};
  const std::string label = ref.kind == OrganizationKind::Position && !ref.uuid.empty()
      ? scene.positions.at(ref.uuid) : std::string{};
  bool changed = false;
  for (const auto &target : targets) {
    if (!SupportsAssignment(ref.kind, target.kind))
      return {Status::Unsupported};
    const bool found = VisitObject(scene, target, [&](const auto &object) {
      if (ref.kind == OrganizationKind::Class)
        changed |= object.classing != ref.uuid;
      else if constexpr (requires { object.position; })
        changed |= object.position != ref.uuid || object.positionName != label;
    });
    if (!found)
      return {Status::InvalidTarget};
  }
  if (!changed)
    return {Status::Unchanged};
  before();
  for (const auto &target : targets)
    VisitObject(scene, target, [&](auto &object) {
      if (ref.kind == OrganizationKind::Class)
        object.classing = ref.uuid;
      else if constexpr (requires { object.position; }) {
        object.position = ref.uuid;
        object.positionName = label;
      }
    });
  return {Status::Changed, ref.uuid};
}

EditResult CreateAndAssign(MvrScene &scene, OrganizationKind kind, const std::string &name,
                           std::span<const ObjectReference> targets, const BeforeChange &before) {
  if (targets.empty())
    return {Status::InvalidTarget};
  for (const auto &target : targets) {
    if (!SupportsAssignment(kind, target.kind))
      return {Status::Unsupported};
    if (!VisitObject(scene, target, [](const auto &) {}))
      return {Status::InvalidTarget};
  }
  const auto created = Create(scene, kind, name, before);
  if (created.status != Status::Changed)
    return created;
  return Assign(scene, {kind, created.uuid}, targets, [] {});
}

EditResult EditHierarchy(MvrScene &scene, GroupAction action,
                         std::span<const ObjectReference> targets,
                         const std::string &groupUuid, const BeforeChange &before) {
  const auto group = scene.groupObjects.find(groupUuid);
  if (action == GroupAction::Add || action == GroupAction::Ungroup) {
    if (group == scene.groupObjects.end())
      return {Status::InvalidTarget};
  }
  std::vector<ObjectReference> moving(targets.begin(), targets.end());
  if (action == GroupAction::Ungroup)
    moving = {{ObjectKind::Group, groupUuid}};
  if (moving.empty() || (action == GroupAction::Create && moving.size() < 2))
    return {Status::InvalidTarget};

  std::unordered_set<std::string> seen;
  for (const auto &object : moving)
    if (!seen.insert(object.uuid).second)
      return {Status::Hierarchy};

  // Check all parent links and child lists before calling the transform service.
  std::unordered_map<std::string, const MvrSourceNode *> retainedByParent;
  VisitRetained(scene, [&](const MvrSourceNode &node) {
    retainedByParent.try_emplace(node.parentUuid, &node);
    retainedByParent.try_emplace(node.projectedParentUuid, &node);
  });
  const auto validLayer = [&](const std::string &uuid) {
    return !uuid.empty() && scene.layers.contains(uuid) && CanonicalizeUuid(uuid) == uuid;
  };
  std::unordered_set<std::string> active, validated, affectedChildren;
  const auto validateGroup = [&](auto &&self, const GroupObject &node) -> Status {
    if (validated.contains(node.uuid))
      return Status::Unchanged;
    if (!active.insert(node.uuid).second)
      return Status::Hierarchy;
    if (retainedByParent.contains(node.uuid))
      return Status::Retained;
    if (!validLayer(node.layerUuid))
      return Status::DifferentLayer;
    std::unordered_set<std::string> childIds;
    for (const auto &child : node.children) {
      if (!childIds.insert(child.uuid).second)
        return Status::Hierarchy;
      affectedChildren.insert(child.uuid);
      ObjectKind kind;
      switch (child.type) {
      case MvrNodeType::Fixture: kind = ObjectKind::Fixture; break;
      case MvrNodeType::Truss: kind = ObjectKind::Truss; break;
      case MvrNodeType::Support: kind = ObjectKind::Support; break;
      case MvrNodeType::SceneObject: kind = ObjectKind::SceneObject; break;
      case MvrNodeType::GroupObject: kind = ObjectKind::Group; break;
      default: return Status::Hierarchy;
      }
      Status result = Status::Hierarchy;
      VisitObject(scene, {kind, child.uuid}, [&](const auto &object) {
        if (object.parentGroupUuid != node.uuid)
          return;
        if (object.layerUuid != node.layerUuid) {
          result = Status::DifferentLayer;
          return;
        }
        if constexpr (requires { object.children; })
          result = self(self, object);
        else
          result = Status::Unchanged;
      });
      if (result != Status::Unchanged)
        return result;
    }
    active.erase(node.uuid);
    validated.insert(node.uuid);
    return Status::Unchanged;
  };

  if (action == GroupAction::Add) {
    const auto result = validateGroup(validateGroup, group->second);
    if (result != Status::Unchanged)
      return {result};
    std::unordered_set<std::string> ancestors;
    for (auto it = group; it != scene.groupObjects.end();) {
      if (seen.contains(it->first) || !ancestors.insert(it->first).second)
        return {Status::Hierarchy};
      const auto &parent = it->second.parentGroupUuid;
      if (parent.empty())
        break;
      it = scene.groupObjects.find(parent);
      if (it == scene.groupObjects.end())
        return {Status::Hierarchy};
    }
  }

  std::optional<std::string> commonLayer, commonParent;
  bool changed = false;
  for (const auto &target : moving) {
    Status status = Status::InvalidTarget;
    VisitObject(scene, target, [&](const auto &object) {
      if constexpr (requires { object.children; }) {
        status = validateGroup(validateGroup, object);
        if (status != Status::Unchanged)
          return;
      }
      if (!object.parentGroupUuid.empty()) {
        std::unordered_set<std::string> ancestors;
        for (auto id = object.parentGroupUuid; !id.empty();) {
          const auto ancestor = scene.groupObjects.find(id);
          if (seen.contains(id) || !ancestors.insert(id).second ||
              ancestor == scene.groupObjects.end()) {
            status = Status::Hierarchy;
            return;
          }
          id = ancestor->second.parentGroupUuid;
        }
        const auto parent = scene.groupObjects.find(object.parentGroupUuid);
        if (seen.contains(object.parentGroupUuid) || parent == scene.groupObjects.end() ||
            std::ranges::count(parent->second.children, target.uuid,
                               &GroupObjectChildRef::uuid) != 1) {
          status = Status::Hierarchy;
          return;
        }
        status = validateGroup(validateGroup, parent->second);
        if (status != Status::Unchanged)
          return;
      }
      if (!validLayer(object.layerUuid)) {
        status = Status::DifferentLayer;
        return;
      }
      if (!commonLayer) {
        commonLayer = object.layerUuid;
        commonParent = object.parentGroupUuid;
      }
      if ((action == GroupAction::Create && object.layerUuid != *commonLayer) ||
          (action == GroupAction::Add && object.layerUuid != group->second.layerUuid)) {
        status = Status::DifferentLayer;
        return;
      }
      if (action == GroupAction::Create && object.parentGroupUuid != *commonParent) {
        status = Status::Hierarchy;
        return;
      }
      changed |= action == GroupAction::Create || action == GroupAction::Ungroup ||
                 (action == GroupAction::Add && object.parentGroupUuid != groupUuid) ||
                 (action == GroupAction::Remove && !object.parentGroupUuid.empty());
      status = Status::Unchanged;
    });
    if (status != Status::Unchanged)
      return {status};
  }

  std::unordered_map<std::string, std::string> owners;
  bool validOwnership = true;
  for (const auto &[id, owner] : scene.groupObjects)
    for (const auto &child : owner.children)
      if (seen.contains(child.uuid) || affectedChildren.contains(child.uuid))
        if (!owners.try_emplace(child.uuid, id).second)
          validOwnership = false;
  VisitObjects(scene, [&](const ObjectReference &target, const auto &object) {
    if (!validated.contains(object.parentGroupUuid) && !seen.contains(target.uuid))
      return;
    const auto owner = owners.find(target.uuid);
    validOwnership &= object.parentGroupUuid.empty() ? owner == owners.end()
        : owner != owners.end() && owner->second == object.parentGroupUuid;
  });
  if (!validOwnership)
    return {Status::Hierarchy};

  if (!changed)
    return {Status::Unchanged};
  before();
  const auto selection = MakeSelection(moving);
  scene_grouping::OperationResult result;
  switch (action) {
  case GroupAction::Create: result = scene_grouping::GroupSelection(scene, selection); break;
  case GroupAction::Add: result = scene_grouping::AddSelectionToGroup(scene, selection, groupUuid); break;
  case GroupAction::Remove: result = scene_grouping::RemoveSelectionFromGroup(scene, selection); break;
  case GroupAction::Ungroup: result = scene_grouping::UngroupExact(scene, groupUuid); break;
  }
  return {result.changed ? Status::Changed : Status::Unchanged, result.groupUuid};
}

} // namespace perastage::organization
