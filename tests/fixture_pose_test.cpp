// This file is part of Perastage. License: GPL-3.0-or-later.
#include "focus/evaluated_pose_cache.h"
#include "focus/focus_preferences.h"
#include "matrixutils.h"

#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>

using namespace perastage::focus;

namespace {
Rig MovingHead(bool physical) {
  Rig rig;
  rig.nodes = {{-1, {}}, {0, {}}, {1, {}}, {2, {}}};
  rig.nodes[1].local.o = {0, 0, -0.07f};
  rig.nodes[2].local.o = {0, 0.035f, -0.16f};
  rig.nodes[3].local.o = {0.01f, 0.01f, -0.09f};
  rig.meshNodes = {0, 1, 2, 3};
  rig.emitters = {3};
  rig.joints = {{1, Axis::Pan, -270, 270, 0}, {2, Axis::Tilt, -120, 120, 0}};
  rig.physicalMovement = physical;
  return rig;
}

float Error(const Pose &pose, Point target) {
  assert(pose.emissionOrigin && pose.emissionDirection);
  for (int i = 0; i < 3; ++i) target[i] -= (*pose.emissionOrigin)[i];
  const float len = std::hypot(target[0], target[1], target[2]);
  float alignment = 0;
  for (int i = 0; i < 3; ++i) alignment += target[i] * (*pose.emissionDirection)[i] / len;
  return alignment;
}

void CheckPose() {
  const auto head = MovingHead(true);
  Matrix installation;
  installation.o = {4, 2, 8};
  const Point target{2, 5, 1};
  assert(Evaluate(head, installation, target, {}).status == Status::Excluded);
  assert(Evaluate(head, installation, target, {Mode::Disabled, true}).parts.empty());
  const auto result = Evaluate(head, installation, target, {Mode::All, false});
  assert(result.status == Status::Aimed && result.parts.size() == 4);
  assert(result.parts.front().o == Point{});
  assert(result.parts.front().u == Matrix{}.u);
  assert(result.panDegrees && result.tiltDegrees && Error(result, target) > 0.99999f);

  // The target stays fixed in world coordinates when the installation is inverted.
  installation.u = {-1, 0, 0}; installation.w = {0, 0, -1};
  const Point uprightTarget{2, 5, 15};
  const auto upright = Evaluate(head, installation, uprightTarget, {Mode::All, false});
  assert(upright.panDegrees && upright.tiltDegrees && Error(upright, uprightTarget) > 0.99998f);
  assert(installation.o == (Point{4, 2, 8}));

  const auto virtualHead = MovingHead(false);
  const auto virtualPose = Evaluate(virtualHead, Matrix{}, target, {});
  assert(virtualPose.status == Status::Aimed && Error(virtualPose, target) > 0.99999f);

  auto limited = head;
  limited.joints[1].minDegrees = -3;
  limited.joints[1].maxDegrees = 3;
  const auto unreachable = Evaluate(limited, Matrix{}, {8, 0, -1}, {Mode::All, true});
  assert(unreachable.status == Status::Unreachable && unreachable.errorDegrees.value() > 5);
  assert(std::abs(unreachable.tiltDegrees.value()) <= 3);

  auto single = head;
  single.joints.erase(single.joints.begin());
  const Point tiltTarget{0.01f, 6, -5};
  const auto tilted = Evaluate(single, Matrix{}, tiltTarget, {Mode::All, false});
  assert(tilted.status == Status::Partial && !tilted.panDegrees && Error(tilted, tiltTarget) > 0.99999f);

  const auto acrossBoundary = [](float pan) -> Point {
    constexpr float radiansPerDegree = 0.01745329252f;
    return {-5 * std::sin(pan * radiansPerDegree),
             5 * std::cos(pan * radiansPerDegree), -5};
  };
  auto continuous = virtualHead;
  continuous.joints[0].preferredDegrees = 175;
  continuous.joints[1].minDegrees = 15;
  continuous.joints[1].maxDegrees = 75;
  const auto before = Evaluate(continuous, {}, acrossBoundary(179), {});
  const auto after = Evaluate(continuous, {}, acrossBoundary(181), {}, &before);
  assert(before.status == Status::Aimed && after.status == Status::Aimed);
  assert(Error(after, acrossBoundary(181)) > 0.99999f);
  assert(std::abs(*after.panDegrees - *before.panDegrees) < 3);
  assert(*before.panDegrees > 170 && *after.panDegrees > 180);

  auto shared = virtualHead;
  shared.nodes.push_back(shared.nodes.back());
  shared.emitters.push_back(4);
  assert(Evaluate(shared, Matrix{}, target, {}).status == Status::Aimed);
  shared.nodes.back().parent = 0;
  assert(Evaluate(shared, Matrix{}, target, {}).status == Status::Ambiguous);

  auto invalid = head;
  invalid.nodes[3].parent = 3;
  assert(Evaluate(invalid, Matrix{}, target, {Mode::All, false}).status == Status::Invalid);

  auto staticHead = virtualHead;
  staticHead.joints.clear();
  assert(Evaluate(staticHead, Matrix{}, target, {}).parts.empty());
  const auto fallback = Evaluate(staticHead, Matrix{}, target, {Mode::Conventional, true});
  assert(fallback.status == Status::WholeModel && Error(fallback, target) > 0.99999f);
  assert(fallback.parts.front().o == Point{});
  assert(Evaluate(staticHead, {}, Point{}, {Mode::Conventional, true}).parts.empty());
  staticHead.emitters.clear();
  assert(Evaluate(staticHead, {}, target, {Mode::Conventional, true}).parts.empty());
}

void CheckCache(std::size_t count, bool report) {
  using Clock = std::chrono::steady_clock;
  const auto model = std::make_shared<const Rig>(MovingHead(false));
  PoseCache cache;
  cache.SetEpoch(1);
  Matrix fixture;
  const auto run = [&](bool moved) {
    const auto start = Clock::now();
    for (std::size_t i = 0; i < count; ++i) {
      // Only the two fixtures on the first target change on the incremental pass.
      const bool first = i < 2;
      fixture.o = {static_cast<float>(i % 31) / 10.0f, 1, 6};
      const auto &pose = cache.Resolve(std::to_string(i), first ? "relocated" : "stationary",
          model, fixture, Point{2, first && moved ? -2.0f : 5.0f, 0}, {});
      assert(pose.status == Status::Aimed);
    }
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
  };
  const auto initial = run(false);
  assert(cache.Dependencies().at("relocated").size() == 2);
  assert(cache.EvaluationCount() == count);
  const auto navigation = run(false);
  assert(cache.EvaluationCount() == count);
  const auto moved = run(true);
  assert(cache.EvaluationCount() == count + 2);
  if (report)
    std::cout << count << " fixtures: initial " << initial << " ms; cached " << navigation
              << " ms; two changed " << moved << " ms; " << count * 4 * sizeof(Matrix)
              << " bytes of part transforms\n";
  const auto beforeEdits = cache.EvaluationCount();
  const auto check = [&](const char *id, const char *target,
                         std::shared_ptr<const Rig> rig, Policy policy) {
    return cache.Resolve(id, target, rig, Matrix{}, Point{2, -2, -6}, policy).status;
  };
  assert(check("0", "new", model, {}) == Status::Aimed);
  assert(!cache.Dependencies().at("relocated").contains("0"));
  assert(cache.Dependencies().at("new").contains("0"));
  const auto replacedMode = std::make_shared<const Rig>(MovingHead(true));
  assert(check("0", "new", replacedMode, {}) == Status::Excluded);
  assert(check("0", "new", replacedMode, {Mode::All, false}) == Status::Aimed);
  assert(cache.EvaluationCount() == beforeEdits + 3);
  assert(cache.Resolve("0", "new", replacedMode, Matrix{}, std::nullopt, {}).status ==
         Status::MissingTarget);
  cache.Forget("0");
  assert(!cache.Dependencies().contains("new"));
  cache.SetEpoch(2);
  assert(cache.Dependencies().empty());
}
} // namespace

int main(int argc, char **) {
  assert(ParseMode("") == Mode::Conventional && ParseLines("") == Lines::Selected);
  CheckPose();
  CheckCache(100, argc > 1);
  if (argc > 1) {
    CheckCache(1000, true);
    CheckCache(10000, true);
  }
}
