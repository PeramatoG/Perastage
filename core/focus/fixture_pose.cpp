// This file is part of Perastage. License: GPL-3.0-or-later.
#include "focus/fixture_pose.h"

#include "matrixutils.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace perastage::focus {
namespace {
constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
constexpr float kToleranceDegrees = 0.25f;
using Angles = std::array<float, 2>;

Point Add(Point a, Point b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
Point Scale(Point a, float factor) {
  return {a[0] * factor, a[1] * factor, a[2] * factor};
}
Point Difference(Point a, Point b) { return Add(a, Scale(b, -1.0f)); }
float Dot(Point a, Point b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
Point Cross(Point a, Point b) {
  return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
bool Finite(Point a) {
  return std::ranges::all_of(a, [](float v) { return std::isfinite(v); });
}
std::optional<Point> Unit(Point value) {
  const float length = std::sqrt(Dot(value, value));
  if (!std::isfinite(length) || length < 1e-6f) return {};
  return Scale(value, 1.0f / length);
}

Matrix Rotation(Point unit, float radians) {
  Matrix result;
  const auto rotate = [&](Point v) {
    const float cos = std::cos(radians), sin = std::sin(radians);
    return Add(Add(Scale(v, cos), Scale(Cross(unit, v), sin)),
               Scale(unit, Dot(unit, v) * (1.0f - cos)));
  };
  result.u = rotate(result.u);
  result.v = rotate(result.v);
  result.w = rotate(result.w);
  return result;
}

bool Valid(const Matrix &m) {
  return Finite(m.u) && Finite(m.v) && Finite(m.w) && Finite(m.o) &&
         std::fabs(Dot(m.u, Cross(m.v, m.w))) > 1e-7f;
}

struct Beam {
  Point origin;
  Point direction;
};

struct Evaluation {
  float error = std::numeric_limits<float>::infinity();
  float travel = std::numeric_limits<float>::infinity();
  Angles angles{};
};

bool Better(const Evaluation &a, const Evaluation &b) {
  if (!std::isfinite(a.error)) return false;
  if (!std::isfinite(b.error)) return true;
  if (std::abs(a.error - b.error) <= 1e-8f) return a.travel < b.travel;
  return a.error < b.error;
}

class AimingGeometry {
public:
  AimingGeometry(const Rig &rig, const Matrix &installation, const Point &target)
      : rig(rig), installation(installation), target(target), transforms(rig.nodes.size()) {}

  bool Compose(Angles angles, const Matrix &root = {}) {
    for (std::size_t i = 0; i < rig.nodes.size(); ++i) {
      auto local = rig.nodes[i].local;
      for (std::size_t j = 0; j < rig.joints.size(); ++j) {
        const auto &joint = rig.joints[j];
        if (joint.node == i) {
          const Point axis = joint.axis == Axis::Pan ? Point{0, 0, 1} : Point{1, 0, 0};
          local = MatrixUtils::Multiply(local, Rotation(axis, angles[j] / kDegrees));
        }
      }
      const auto parent = rig.nodes[i].parent;
      transforms[i] = MatrixUtils::Multiply(parent < 0 ? root : transforms[parent], local);
      if (!Valid(transforms[i])) return false;
    }
    return true;
  }

  std::optional<Beam> GetBeam(std::size_t i) const {
    const auto world = MatrixUtils::Multiply(installation, transforms[i]);
    if (const auto direction = Unit(Scale(world.w, -1)); direction && Finite(world.o))
      return Beam{world.o, *direction};
    return {};
  }

  Evaluation Measure(Angles angles, Angles preferred) {
    Evaluation result;
    result.angles = angles;
    if (!Compose(angles)) return result;

    float worst = 0.0f;
    for (const auto emitter : rig.emitters) {
      const auto beam = GetBeam(emitter);
      if (!beam) return result;
      const auto goal = Unit(Difference(target, beam->origin));
      if (!goal) return result;
      const auto delta = Difference(*goal, beam->direction);
      worst = std::max(worst, Dot(delta, delta));
    }
    result.error = worst;
    result.travel = std::hypot(angles[0] - preferred[0], angles[1] - preferred[1]);
    return result;
  }

  bool Publish(Pose &pose) const {
    const auto beam = GetBeam(rig.emitters.front());
    if (!beam) return false;
    pose.emissionOrigin = beam->origin;
    pose.emissionDirection = beam->direction;
    pose.parts.reserve(rig.meshNodes.size());
    for (auto node : rig.meshNodes) pose.parts.push_back(transforms[node]);
    return true;
  }

private:
  const Rig &rig;
  const Matrix &installation;
  const Point &target;
  std::vector<Matrix> transforms;
};

bool IsAncestor(const Rig &rig, std::size_t ancestor, std::size_t node) {
  for (int i = static_cast<int>(node); i >= 0; i = rig.nodes[i].parent)
    if (static_cast<std::size_t>(i) == ancestor) return true;
  return false;
}

float ErrorDegrees(float squaredChord) {
  return 2.0f * std::asin(std::sqrt(std::clamp(squaredChord, 0.0f, 4.0f)) * 0.5f) * kDegrees;
}

Evaluation Solve(AimingGeometry &geometry, std::span<const Joint> joints, Angles preferred) {
  Angles low{}, high{};
  for (std::size_t j = 0; j < joints.size(); ++j) {
    low[j] = joints[j].minDegrees;
    high[j] = joints[j].maxDegrees;
    // A turn produces the same pose. Search one representative period near
    // the previous or default angle without discarding either physical limit.
    if (high[j] - low[j] > 360.0f) {
      low[j] = std::clamp(preferred[j] - 180.0f, low[j], high[j] - 360.0f);
      high[j] = low[j] + 360.0f;
    }
  }

  Evaluation best = geometry.Measure(preferred, preferred);
  if (best.error <= 1e-8f) return best;
  const auto refine = [&](Angles seed) {
    auto result = geometry.Measure(seed, preferred);
    for (float step = 45; step >= 0.0878f; step *= 0.5f) {
      for (int repeat = 0; repeat < 3; ++repeat) {
        auto improved = result;
        for (int p : {-1, 0, 1})
          for (int t : {-1, 0, 1}) {
            if ((p == 0 && t == 0) || (joints.size() == 1 && t != 0)) continue;
            const Angles next{std::clamp(result.angles[0] + p*step, low[0], high[0]),
                              std::clamp(result.angles[1] + t*step, low[1], high[1])};
            if (next == result.angles) continue;
            const auto candidate = geometry.Measure(next, preferred);
            if (Better(candidate, improved)) improved = candidate;
          }
        if (improved.angles == result.angles) break;
        result = improved;
      }
    }
    return result;
  };

  best = refine(preferred);
  if (best.error <= 1e-6f) return best;
  // Coarse samples find another branch near a gimbal singularity or limit.
  const int secondSamples = joints.size() == 2 ? 5 : 1;
  Evaluation coarse = best;
  for (int i = 0; i <= 4; ++i)
    for (int j = 0; j < secondSamples; ++j) {
      const auto candidate = geometry.Measure(
          {std::lerp(low[0], high[0], i / 4.0f),
           std::lerp(low[1], high[1], j / 4.0f)}, preferred);
      if (Better(candidate, coarse)) coarse = candidate;
    }
  if (coarse.angles != best.angles) {
    const auto refined = refine(coarse.angles);
    if (Better(refined, best)) best = refined;
  }
  return best;
}

std::optional<Matrix> WholeModelRotation(const Beam &beam, const Matrix &installation,
                                         const Point &target) {
  const auto offset = Difference(beam.origin, installation.o);
  const auto goal = Difference(target, installation.o);
  const float projection = Dot(offset, beam.direction);
  const float discriminant = projection*projection + Dot(goal, goal) - Dot(offset, offset);
  if (!std::isfinite(discriminant) || discriminant < 0) return {};
  const float along = -projection + std::sqrt(discriminant);
  const auto from = Unit(Add(offset, Scale(beam.direction, along)));
  const auto to = Unit(goal);
  if (along <= 0 || !from || !to) return {};

  const auto cross = Cross(*from, *to);
  const float cosine = std::clamp(Dot(*from, *to), -1.0f, 1.0f);
  auto axis = Unit(cross);
  if (!axis && cosine < 0)
    axis = Unit(Cross(*from, std::abs((*from)[0]) < 0.9f ? Point{1, 0, 0} : Point{0, 1, 0}));
  if (!axis) return MatrixUtils::Identity();

  const auto worldRotation = Rotation(*axis, std::acos(cosine));
  auto basis = installation;
  basis.o = {};
  const float determinant = Dot(basis.u, Cross(basis.v, basis.w));
  const Matrix cofactors{Scale(Cross(basis.v, basis.w), 1.0f / determinant),
                         Scale(Cross(basis.w, basis.u), 1.0f / determinant),
                         Scale(Cross(basis.u, basis.v), 1.0f / determinant), {}};
  return MatrixUtils::Multiply(MatrixUtils::TransposeOrientation(cofactors),
                               MatrixUtils::Multiply(worldRotation, basis));
}
} // namespace

Pose Evaluate(const Rig &rig, const Matrix &fixtureWorld, const Point &targetWorld,
              Policy policy, const Pose *previous) {
  Pose pose;
  if (rig.invalidGeometry || !Valid(fixtureWorld) || !Finite(targetWorld) ||
      rig.joints.size() > 2) {
    pose.status = Status::Invalid;
    return pose;
  }
  for (std::size_t i = 0; i < rig.nodes.size(); ++i)
    if (rig.nodes[i].parent >= static_cast<int>(i) || rig.nodes[i].parent < -1 ||
        !Valid(rig.nodes[i].local)) {
      pose.status = Status::Invalid;
      return pose;
    }
  const auto invalidIndex = [&](std::size_t i) { return i >= rig.nodes.size(); };
  if (std::ranges::any_of(rig.emitters, invalidIndex) || std::ranges::any_of(rig.meshNodes, invalidIndex)) {
    pose.status = Status::Invalid;
    return pose;
  }
  if (rig.emitters.empty()) return pose;
  for (const auto &joint : rig.joints)
    if (joint.node >= rig.nodes.size() || !std::isfinite(joint.minDegrees) ||
        !std::isfinite(joint.maxDegrees) || !std::isfinite(joint.preferredDegrees) ||
        joint.minDegrees > joint.maxDegrees) {
      pose.status = Status::Invalid;
      return pose;
    }

  AimingGeometry geometry(rig, fixtureWorld, targetWorld);
  if (!geometry.Compose({})) {
    pose.status = Status::Invalid;
    return pose;
  }
  const auto beam = geometry.GetBeam(rig.emitters.front());
  if (!beam) {
    pose.status = Status::Invalid;
    return pose;
  }
  pose.emissionOrigin = beam->origin;
  pose.emissionDirection = beam->direction;
  if (policy.mode == Mode::Disabled) {
    pose.status = Status::Disabled;
    return pose;
  }
  if (policy.mode == Mode::Conventional && rig.physicalMovement) {
    pose.status = Status::Excluded;
    return pose;
  }
  if (rig.unsupportedMovement) return pose;
  for (const auto emitter : rig.emitters) {
    const auto other = geometry.GetBeam(emitter);
    if (!other || Dot(beam->direction, other->direction) < 0.999f ||
        std::ranges::any_of(rig.joints, [&](const auto &joint) {
          return !IsAncestor(rig, joint.node, emitter);
        })) {
      pose.status = Status::Ambiguous;
      return pose;
    }
  }

  if (rig.joints.empty()) {
    if (!policy.wholeModel || rig.physicalMovement) return pose;
    for (auto emitter : rig.emitters) {
      const auto other = geometry.GetBeam(emitter);
      const auto offset = Difference(beam->origin, other->origin);
      if (Dot(offset, offset) > 1e-10f) {
        pose.status = Status::Ambiguous;
        return pose;
      }
    }
    const auto rotation = WholeModelRotation(*beam, fixtureWorld, targetWorld);
    if (!rotation || !geometry.Compose({}, *rotation)) {
      pose.status = Status::Invalid;
      return pose;
    }
    pose.status = Status::WholeModel;
    geometry.Publish(pose);
    return pose;
  }

  Angles preferred{};
  for (std::size_t i = 0; i < rig.joints.size(); ++i) {
    const auto &joint = rig.joints[i];
    const auto old = previous ? (joint.axis == Axis::Pan ? previous->panDegrees : previous->tiltDegrees)
                              : std::nullopt;
    preferred[i] = std::clamp(old.value_or(joint.preferredDegrees), joint.minDegrees, joint.maxDegrees);
  }
  const auto result = Solve(geometry, rig.joints, preferred);
  if (!std::isfinite(result.error) || !geometry.Compose(result.angles) || !geometry.Publish(pose)) {
    pose.status = Status::Invalid;
    return pose;
  }
  pose.errorDegrees = ErrorDegrees(result.error);
  pose.status = *pose.errorDegrees > kToleranceDegrees ? Status::Unreachable
      : rig.joints.size() == 1 ? Status::Partial : Status::Aimed;
  for (std::size_t i = 0; i < rig.joints.size(); ++i) {
    auto &angle = rig.joints[i].axis == Axis::Pan ? pose.panDegrees : pose.tiltDegrees;
    angle = result.angles[i];
  }
  return pose;
}
} // namespace perastage::focus
