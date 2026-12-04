// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_grouping.h"

#include <map>
#include <optional>
#include <span>

namespace scene_motion {

// Owns the spatial fields of the typed nodes reached by a single gesture.
class Preview {
public:
  void Capture(const MvrScene &scene, std::span<const scene_grouping::SceneTransformTarget> targets);
  void CaptureParent(const MvrScene &scene, const scene_grouping::SceneTransformTarget &child);
  void Record(const MvrScene &scene);
  bool Changed() const;
  bool StillOwned(const MvrScene &scene) const;
  void Restore(MvrScene &scene) const;
  void Clear() { nodes_.clear(); children_.clear(); }
  bool Empty() const { return nodes_.empty(); }

private:
  struct Pose {
    Matrix world;
    Matrix local;
    bool explicitLocal = false;
    std::string parent;
    bool operator==(const Pose &other) const;
  };
  struct Change { Pose before; Pose preview; };
  using Node = std::pair<MvrNodeType, std::string>;
  static std::optional<Pose> Read(const MvrScene &scene, const Node &node);
  struct ChildChange {
    std::vector<GroupObjectChildRef> before;
    std::vector<GroupObjectChildRef> preview;
  };
  std::map<Node, Change> nodes_;
  std::map<std::string, ChildChange> children_;
};

} // namespace scene_motion
