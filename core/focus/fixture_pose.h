// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "types.h"

#include <optional>
#include <span>
#include <vector>

namespace perastage::focus {
using Point = std::array<float, 3>;

enum class Mode { Disabled, Conventional, All };
enum class Lines { Never, Selected, Always };
enum class Axis { Pan, Tilt };
enum class Status {
  Disabled, NoTarget, MissingTarget, Excluded, Aimed, Partial, WholeModel,
  Unreachable, Unsupported, Ambiguous, Invalid
};

struct Policy {
  Mode mode = Mode::Conventional;
  bool wholeModel = false;
  bool operator==(const Policy &) const = default;
};

struct Node {
  int parent = -1;
  Matrix local;
};

struct Joint {
  std::size_t node = 0;
  Axis axis = Axis::Pan;
  float minDegrees = 0;
  float maxDegrees = 0;
  float preferredDegrees = 0;
};

struct Rig {
  std::vector<Node> nodes;
  std::vector<std::size_t> meshNodes;
  std::vector<std::size_t> emitters;
  std::vector<Joint> joints;
  bool physicalMovement = false;
  bool unsupportedMovement = false;
  bool invalidGeometry = false;
};

struct Pose {
  Status status = Status::Unsupported;
  // Empty parts retain authored geometry. Fixture, target and rig use the same length units.
  std::vector<Matrix> parts;
  std::optional<Point> emissionOrigin;
  std::optional<Point> emissionDirection;
  std::optional<float> panDegrees;
  std::optional<float> tiltDegrees;
  std::optional<float> errorDegrees;
};

Pose Evaluate(const Rig &rig, const Matrix &fixtureWorld, const Point &targetWorld,
              Policy policy, const Pose *previous = nullptr);
} // namespace perastage::focus
