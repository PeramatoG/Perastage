// This file is part of Perastage. License: GPL-3.0-or-later.
#include "organization/scene_access.h"

#include "layer_identity.h"
#include "organization/position_identity.h"
#include "scene_grouping.h"

#include <tuple>
#include <vector>

namespace perastage::scene_access {
namespace {

using scene_identity::ObjectKind;

ObjectKind KindFor(MvrNodeType type) {
  switch (type) {
  case MvrNodeType::Fixture: return ObjectKind::Fixture;
  case MvrNodeType::Truss: return ObjectKind::Truss;
  case MvrNodeType::Support: return ObjectKind::Support;
  case MvrNodeType::SceneObject: return ObjectKind::SceneObject;
  case MvrNodeType::GroupObject: return ObjectKind::Group;
  }
  return ObjectKind::SceneObject;
}

void ApplyScope(ObjectAccess &access, const Flags &flags,
                const OrganizationReference &scope) {
  if (!access.hiddenBy && flags.hidden.contains(scope))
    access.hiddenBy = scope;
  if (!access.lockedBy && flags.locked.contains(scope))
    access.lockedBy = scope;
}

void Accumulate(ObjectAccess &access, const ObjectAccess &other) {
  if (!access.hiddenBy) access.hiddenBy = other.hiddenBy;
  if (!access.lockedBy) access.lockedBy = other.lockedBy;
  access.unresolvedOwnership |= other.unresolvedOwnership;
  access.provisional |= other.provisional;
}

void Aggregate(ObjectAccess &access, const ObjectAccess &other) {
  const auto merge = [](auto &current, const auto &candidate) {
    if (candidate &&
        (!current || std::tie(candidate->kind, candidate->uuid) <
                         std::tie(current->kind, current->uuid)))
      current = candidate;
  };
  merge(access.hiddenBy, other.hiddenBy);
  merge(access.lockedBy, other.lockedBy);
  access.unresolvedOwnership |= other.unresolvedOwnership;
  access.provisional |= other.provisional;
  access.retainedDescendants |= other.retainedDescendants;
}

} // namespace

bool ScopeExists(const MvrScene &scene, const OrganizationReference &scope) {
  if (!IsValidUuid(scope.uuid))
    return false;
  switch (scope.kind) {
  case OrganizationKind::Layer: return scene.layers.contains(scope.uuid);
  case OrganizationKind::Class: return scene.classes.contains(scope.uuid);
  case OrganizationKind::Group: return scene.groupObjects.contains(scope.uuid);
  case OrganizationKind::Position: return scene.positions.contains(scope.uuid);
  }
  return false;
}

ChangeResult SetScopes(const MvrScene &scene, Flags &flags,
                       std::span<const OrganizationReference> scopes, Action action) {
  for (const auto &scope : scopes) {
    if (!ScopeExists(scene, scope))
      return ChangeResult::InvalidScope;
  }
  auto &set = action == Action::Show || action == Action::Hide ? flags.hidden : flags.locked;
  const bool restrict = action == Action::Hide || action == Action::Lock;
  bool changed = false;
  for (const auto &scope : scopes)
    changed |= restrict ? set.insert(scope).second : set.erase(scope) != 0;
  return changed ? ChangeResult::Changed : ChangeResult::Unchanged;
}

ChangeResult SetDimension(const MvrScene &scene, Flags &flags,
                          OrganizationKind kind, Action action) {
  std::vector<OrganizationReference> scopes;
  auto append = [&](const auto &definitions) {
    scopes.reserve(definitions.size());
    for (const auto &[uuid, value] : definitions) {
      if (IsValidUuid(uuid))
        scopes.push_back({kind, uuid});
    }
  };
  switch (kind) {
  case OrganizationKind::Layer: append(scene.layers); break;
  case OrganizationKind::Class: append(scene.classes); break;
  case OrganizationKind::Group: append(scene.groupObjects); break;
  case OrganizationKind::Position: append(scene.positions); break;
  }
  return SetScopes(scene, flags, scopes, action);
}

ChangeResult SetEntireScene(const MvrScene &scene, Flags &flags,
                            std::unordered_set<std::string> &hiddenFixtureTypes,
                            Action action) {
  switch (action) {
  case Action::Hide:
  case Action::Lock:
    return SetDimension(scene, flags, OrganizationKind::Layer, action);
  case Action::Show:
    if (flags.hidden.empty() && hiddenFixtureTypes.empty())
      return ChangeResult::Unchanged;
    flags.hidden.clear();
    hiddenFixtureTypes.clear();
    return ChangeResult::Changed;
  case Action::Unlock:
    if (flags.locked.empty())
      return ChangeResult::Unchanged;
    flags.locked.clear();
    return ChangeResult::Changed;
  }
  return ChangeResult::Unchanged;
}

Index::Index(const MvrScene &scene, const Flags &flags,
             std::span<const scene_grouping::SceneTransformTarget> provisional)
    : hasLocks_(!flags.locked.empty() || !provisional.empty()),
      hasRestrictions_(hasLocks_ || !flags.hidden.empty()) {
  std::unordered_set<ObjectReference, ReferenceHash> drafts;
  for (const auto &node : provisional)
    drafts.insert({KindFor(node.type), node.uuid});
  struct Node {
    ObjectReference reference;
    std::string parent;
    std::vector<std::size_t> children;
    bool visited = false;
  };
  std::vector<Node> nodes;
  std::unordered_map<ObjectReference, std::size_t, ReferenceHash> indices;
  const auto defaultLayer = layerdomain::DefaultLayerUuid();
  const organization::PositionIndex positions(scene);
  auto add = [&](ObjectKind kind, const auto &objects) {
    for (const auto &[uuid, object] : objects) {
      const ObjectReference target{kind, uuid};
      const auto &layer = object.layerUuid.empty() && object.layer.empty()
                              ? defaultLayer : object.layerUuid;
      auto &access = objects_[target].access;
      access.provisional = drafts.contains(target);
      access.unresolvedOwnership = !scene.layers.contains(layer) || object.uuid != uuid;
      ApplyScope(access, flags, {OrganizationKind::Layer, layer});
      if (!object.classing.empty() && scene.classes.contains(object.classing))
        ApplyScope(access, flags, {OrganizationKind::Class, object.classing});
      if constexpr (requires { object.positionName; }) {
        const auto position = positions.For(object);
        if (position.state == organization::PositionState::Resolved)
          ApplyScope(access, flags, {OrganizationKind::Position, position.value});
      }
      if (kind == ObjectKind::Group)
        ApplyScope(access, flags, {OrganizationKind::Group, uuid});
      indices.emplace(target, nodes.size());
      nodes.push_back({target, object.parentGroupUuid, {}, false});
    }
  };
  add(ObjectKind::Fixture, scene.fixtures);
  add(ObjectKind::Truss, scene.trusses);
  add(ObjectKind::Support, scene.supports);
  add(ObjectKind::SceneObject, scene.sceneObjects);
  add(ObjectKind::Group, scene.groupObjects);

  std::vector<std::size_t> order;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const auto &node = nodes[i];
    if (node.parent.empty()) {
      order.push_back(i);
    } else if (const auto parent = indices.find({ObjectKind::Group, node.parent});
               parent != indices.end()) {
      nodes[parent->second].children.push_back(i);
    } else {
      objects_.at(node.reference).access.unresolvedOwnership = true;
      order.push_back(i);
    }
  }

  std::vector<unsigned> authoredLinks(nodes.size());
  for (const auto &[uuid, group] : scene.groupObjects) {
    auto &access = objects_.at({ObjectKind::Group, uuid}).access;
    for (const auto &child : group.children) {
      const auto found = indices.find({KindFor(child.type), child.uuid});
      if (found == indices.end() || nodes[found->second].parent != uuid) {
        access.unresolvedOwnership = true;
      } else {
        ++authoredLinks[found->second];
      }
    }
  }
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    if (!nodes[i].parent.empty() && authoredLinks[i] != 1)
      objects_.at(nodes[i].reference).access.unresolvedOwnership = true;
  }
  for (const auto &source : scene.sourceStructures) {
    if (!source) continue;
    const auto find = [&](const std::string &uuid) -> const MvrSourceNode * {
      const auto index = source->nodeIndex.find(uuid);
      return index == source->nodeIndex.end() ? nullptr : &source->nodes[index->second];
    };
    const auto isRetainedVideo = [](const MvrSourceNode &node) {
      return !node.modeled && node.valid && (node.kind == "VideoScreen" || node.kind == "Projector");
    };
    const auto modeledReference = [](const MvrSourceNode &node) -> ObjectReference {
      if (node.kind == "Fixture") return {ObjectKind::Fixture, node.uuid};
      if (node.kind == "Truss") return {ObjectKind::Truss, node.uuid};
      if (node.kind == "Support") return {ObjectKind::Support, node.uuid};
      if (node.kind == "GroupObject") return {ObjectKind::Group, node.uuid};
      return {ObjectKind::SceneObject, node.uuid};
    };
    for (const auto &node : source->nodes) {
      if (!node.modeled) {
        const auto &parent = node.projectedParentUuid.empty() ? node.parentUuid : node.projectedParentUuid;
        if (const auto owner = objects_.find({ObjectKind::Group, parent}); owner != objects_.end())
          owner->second.access.retainedDescendants = true;
        if (isRetainedVideo(node))
          if (const auto *authoredOwner = find(node.parentUuid); authoredOwner && authoredOwner->modeled)
            if (const auto owner = objects_.find(modeledReference(*authoredOwner)); owner != objects_.end())
              owner->second.access.retainedDescendants = true;
        continue;
      }
      if (auto modeled = objects_.find(modeledReference(node)); modeled != objects_.end()) {
        std::unordered_set<std::string> seen;
        for (auto *parent = find(node.parentUuid); parent && seen.insert(parent->uuid).second;
             parent = find(parent->parentUuid)) {
          if (!isRetainedVideo(*parent)) continue;
          modeled->second.access.unresolvedOwnership = true;
          break;
        }
      }
    }
  }

  for (std::size_t cursor = 0; cursor < order.size(); ++cursor) {
    auto &node = nodes[order[cursor]];
    node.visited = true;
    const auto &access = objects_.at(node.reference).access;
    for (const auto child : node.children) {
      Accumulate(objects_.at(nodes[child].reference).access, access);
      order.push_back(child);
    }
  }
  // Parent cycles have no roots. Block their subtrees without recursing.
  for (const auto &node : nodes) {
    if (!node.visited)
      objects_.at(node.reference).access.unresolvedOwnership = true;
  }
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    const auto &node = nodes[*it];
    auto &entry = objects_.at(node.reference);
    for (const auto child : node.children) {
      const auto &member = objects_.at(nodes[child].reference);
      Aggregate(entry.descendants, member.access);
      Aggregate(entry.descendants, member.descendants);
    }
  }
  if (!flags.hidden.empty()) {
    for (const auto &[target, entry] : objects_) {
      if (!entry.access.hiddenBy)
        continue;
      switch (target.kind) {
      case ObjectKind::Fixture: hidden_.fixtures_.insert(target.uuid); break;
      case ObjectKind::Truss: hidden_.trusses_.insert(target.uuid); break;
      case ObjectKind::Support: hidden_.supports_.insert(target.uuid); break;
      case ObjectKind::SceneObject: hidden_.objects_.insert(target.uuid); break;
      case ObjectKind::Group: hidden_.groups_.insert(target.uuid); break;
      }
    }
  }
}

void HiddenObjects::Exclude(MvrNodeType type, const std::string &uuid) {
  switch (type) {
  case MvrNodeType::Fixture: fixtures_.insert(uuid); break;
  case MvrNodeType::Truss: trusses_.insert(uuid); break;
  case MvrNodeType::Support: supports_.insert(uuid); break;
  case MvrNodeType::SceneObject: objects_.insert(uuid); break;
  case MvrNodeType::GroupObject: groups_.insert(uuid); break;
  }
}

bool HiddenObjects::Contains(MvrNodeType type, const std::string &uuid) const {
  switch (type) {
  case MvrNodeType::Fixture: return fixtures_.contains(uuid);
  case MvrNodeType::Truss: return trusses_.contains(uuid);
  case MvrNodeType::Support: return supports_.contains(uuid);
  case MvrNodeType::SceneObject: return objects_.contains(uuid);
  case MvrNodeType::GroupObject: return groups_.contains(uuid);
  }
  return false;
}

bool HiddenObjects::Empty() const {
  return fixtures_.empty() && trusses_.empty() && supports_.empty() &&
         objects_.empty() && groups_.empty();
}

const ObjectAccess *Index::Find(const ObjectReference &target) const {
  const auto found = objects_.find(target);
  return found == objects_.end() ? nullptr : &found->second.access;
}

bool Index::IsVisibleForGesture(MvrNodeType type, const std::string &uuid) const {
  const auto found = objects_.find({KindFor(type), uuid});
  return found != objects_.end() && !found->second.access.hiddenBy &&
         !found->second.descendants.hiddenBy;
}

bool Index::CanAttachTo(MvrNodeType type, const std::string &uuid) const {
  if (!hasRestrictions_)
    return true;
  const ObjectReference target{KindFor(type), uuid};
  return !Validate(std::span(&target, 1), true, true);
}

std::optional<Rejection> Index::ValidateTransform(
    std::span<const scene_grouping::SceneTransformTarget> targets, bool viewportGesture) const {
  return ValidateNodes(targets, true, viewportGesture);
}

std::optional<Rejection> Index::ValidateNodes(
    std::span<const scene_grouping::SceneTransformTarget> targets,
    bool includeDescendants, bool viewportGesture) const {
  for (const auto &target : targets) {
    const ObjectReference reference{KindFor(target.type), target.uuid};
    if (auto rejection = Validate(std::span(&reference, 1), includeDescendants, viewportGesture))
      return rejection;
  }
  return std::nullopt;
}

std::optional<Rejection> Index::Validate(std::span<const ObjectReference> targets,
                                        bool includeDescendants,
                                        bool viewportGesture) const {
  for (const auto &target : targets) {
    const auto found = objects_.find(target);
    if (found == objects_.end())
      return Rejection{Denial::MissingTarget, target, {}};
    auto access = found->second.access;
    if (includeDescendants) {
      Accumulate(access, found->second.descendants);
      access.retainedDescendants |= found->second.descendants.retainedDescendants;
    }
    if (access.unresolvedOwnership)
      return Rejection{Denial::UnresolvedOwnership, target, {}};
    if (!viewportGesture && access.provisional)
      return Rejection{Denial::Provisional, target, {}};
    if (access.lockedBy)
      return Rejection{Denial::Locked, target, access.lockedBy};
    if (viewportGesture && access.hiddenBy)
      return Rejection{Denial::Hidden, target, access.hiddenBy};
    if (includeDescendants && access.retainedDescendants)
      return Rejection{Denial::RetainedDescendant, target, {}};
  }
  return std::nullopt;
}

} // namespace perastage::scene_access
