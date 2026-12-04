// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_motion_preview.h"

#include <algorithm>

namespace scene_motion {
namespace {
template <class Scene, class Visit>
bool VisitPose(Scene &scene, MvrNodeType type, const std::string &uuid, Visit visit) {
  const auto find = [&](auto &objects) {
    const auto it = objects.find(uuid);
    if (it == objects.end())
      return false;
    visit(it->second);
    return true;
  };
  switch (type) {
  case MvrNodeType::Fixture: return find(scene.fixtures);
  case MvrNodeType::Truss: return find(scene.trusses);
  case MvrNodeType::Support: return find(scene.supports);
  case MvrNodeType::SceneObject: return find(scene.sceneObjects);
  case MvrNodeType::GroupObject: return find(scene.groupObjects);
  }
  return false;
}
bool SameChildren(const std::vector<GroupObjectChildRef> &lhs,
                  const std::vector<GroupObjectChildRef> &rhs) {
  return std::ranges::equal(lhs, rhs, [](const auto &a, const auto &b) {
    return a.type == b.type && a.uuid == b.uuid;
  });
}
} // namespace

bool Preview::Pose::operator==(const Pose &other) const {
  const auto equal = [](const Matrix &a, const Matrix &b) {
    return a.u == b.u && a.v == b.v && a.w == b.w && a.o == b.o;
  };
  return equal(world, other.world) && equal(local, other.local) &&
         explicitLocal == other.explicitLocal && parent == other.parent;
}

std::optional<Preview::Pose> Preview::Read(const MvrScene &scene, const Node &node) {
  std::optional<Pose> pose;
  VisitPose(scene, node.first, node.second, [&](const auto &object) {
    pose = Pose{object.transform, object.localTransform, false, object.parentGroupUuid};
    if constexpr (requires { object.hasLocalTransform; })
      pose->explicitLocal = object.hasLocalTransform;
  });
  return pose;
}

void Preview::Capture(const MvrScene &scene,
                      std::span<const scene_grouping::SceneTransformTarget> targets) {
  const auto capture = [&](auto &&self, MvrNodeType type, const std::string &uuid) -> void {
    const Node node{type, uuid};
    if (nodes_.contains(node))
      return;
    if (const auto pose = Read(scene, node)) {
      nodes_.emplace(node, Change{*pose, *pose});
      if (type == MvrNodeType::GroupObject)
        for (const auto &child : scene.groupObjects.at(uuid).children)
          self(self, child.type, child.uuid);
    }
  };
  for (const auto &target : targets)
    capture(capture, target.type, target.uuid);
}

void Preview::CaptureParent(const MvrScene &scene, const scene_grouping::SceneTransformTarget &child) {
  Capture(scene, std::span(&child, 1));
  const auto pose = Read(scene, {child.type, child.uuid});
  if (!pose)
    return;
  if (const auto parent = scene.groupObjects.find(pose->parent);
      parent != scene.groupObjects.end() && !children_.contains(parent->first))
    children_.emplace(parent->first, ChildChange{parent->second.children, parent->second.children});
}

void Preview::Record(const MvrScene &scene) {
  for (auto &[uuid, change] : children_)
    if (const auto parent = scene.groupObjects.find(uuid); parent != scene.groupObjects.end())
      change.preview = parent->second.children;
  for (auto &[node, change] : nodes_)
    if (const auto pose = Read(scene, node))
      change.preview = *pose;
}

bool Preview::Changed() const {
  return std::ranges::any_of(children_, [](const auto &entry) {
    return !SameChildren(entry.second.before, entry.second.preview);
  }) || std::ranges::any_of(nodes_, [](const auto &entry) {
    return entry.second.before != entry.second.preview;
  });
}

bool Preview::StillOwned(const MvrScene &scene) const {
  return std::ranges::all_of(children_, [&](const auto &entry) {
    const auto parent = scene.groupObjects.find(entry.first);
    return parent != scene.groupObjects.end() && SameChildren(parent->second.children, entry.second.preview);
  }) && std::ranges::all_of(nodes_, [&](const auto &entry) {
    return Read(scene, entry.first) == entry.second.preview;
  });
}

void Preview::Restore(MvrScene &scene) const {
  for (const auto &[node, change] : nodes_) {
    if (Read(scene, node) != change.preview)
      continue;
    if (change.before.parent != change.preview.parent) {
      const auto parent = scene.groupObjects.find(change.before.parent);
      if (parent == scene.groupObjects.end())
        continue;
      const auto children = children_.find(parent->first);
      if (children == children_.end())
        continue;
      const auto matches = [&](const auto &child) { return child.type == node.first && child.uuid == node.second; };
      if (std::ranges::none_of(parent->second.children, matches)) {
        const auto oldItem = std::ranges::find_if(children->second.before, matches);
        if (oldItem == children->second.before.end())
          continue;
        auto next = oldItem + 1;
        for (; next != children->second.before.end(); ++next) {
          const auto following = std::ranges::find_if(parent->second.children, [&](const auto &child) {
            return child.type == next->type && child.uuid == next->uuid;
          });
          if (following != parent->second.children.end()) {
            parent->second.children.insert(following, *oldItem);
            break;
          }
        }
        if (next == children->second.before.end())
          parent->second.children.push_back(*oldItem);
      }
    }
    VisitPose(scene, node.first, node.second, [&](auto &object) {
      object.parentGroupUuid = change.before.parent;
      object.transform = change.before.world;
      object.localTransform = change.before.local;
      if constexpr (requires { object.hasLocalTransform; })
        object.hasLocalTransform = change.before.explicitLocal;
    });
  }
}

} // namespace scene_motion
