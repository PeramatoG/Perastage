// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "focus/fixture_pose.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace perastage::focus {
// Stores derived geometry per fixture identity. A caller supplies the current
// authoritative world placement and target. Camera state is not an input.
class PoseCache {
public:
  const Pose &Resolve(const std::string &fixture, const std::string &target,
                      std::shared_ptr<const Rig> rig, const Matrix &placement,
                      std::optional<Point> position, Policy policy) {
    auto &entry = entries_[fixture];
    const bool sameRig = entry.rig == rig;
    if (sameRig && entry.target == target && entry.position == position &&
        SameMatrix(entry.placement, placement) && entry.policy == policy)
      return entry.pose;

    if (entry.target != target) {
      RemoveDependency(entry.target, fixture);
      if (!target.empty()) dependencies_[target].insert(fixture);
    }
    Pose pose;
    if (!position)
      pose.status = target.empty() ? Status::NoTarget : Status::MissingTarget;
    else if (rig) {
      pose = Evaluate(*rig, placement, *position, policy,
          sameRig && entry.target == target && entry.policy == policy ? &entry.pose : nullptr);
      ++evaluations_;
    }
    entry = {std::move(rig), placement, target, position, policy, std::move(pose)};
    return entry.pose;
  }

  void SetEpoch(std::size_t epoch) {
    if (epoch_ == epoch) return;
    epoch_ = epoch;
    entries_.clear();
    dependencies_.clear();
    fixtureCount_ = 0;
  }

  template<typename Fixtures>
  void ObserveFixtures(const Fixtures &fixtures) {
    if (fixtureCount_ == fixtures.size()) return;
    fixtureCount_ = fixtures.size();
    for (auto it = entries_.begin(); it != entries_.end();) {
      const auto fixture = fixtures.find(it->first);
      if (fixture == fixtures.end() || fixture->second.focus != it->second.target) {
        RemoveDependency(it->second.target, it->first);
        it = entries_.erase(it);
      } else {
        ++it;
      }
    }
  }

  void Forget(const std::string &fixture) {
    if (entries_.empty()) return;
    if (const auto it = entries_.find(fixture); it != entries_.end()) {
      RemoveDependency(it->second.target, fixture);
      entries_.erase(it);
    }
  }

  const auto &Dependencies() const { return dependencies_; }
  std::size_t EvaluationCount() const { return evaluations_; }

private:
  struct Entry {
    std::shared_ptr<const Rig> rig;
    Matrix placement;
    std::string target;
    std::optional<Point> position;
    Policy policy;
    Pose pose;
  };

  static bool SameMatrix(const Matrix &a, const Matrix &b) {
    return a.u == b.u && a.v == b.v && a.w == b.w && a.o == b.o;
  }
  void RemoveDependency(const std::string &target, const std::string &fixture) {
    const auto it = dependencies_.find(target);
    if (it == dependencies_.end()) return;
    it->second.erase(fixture);
    if (it->second.empty()) dependencies_.erase(it);
  }

  std::size_t epoch_ = 0;
  std::size_t fixtureCount_ = 0;
  std::size_t evaluations_ = 0;
  std::unordered_map<std::string, Entry> entries_;
  std::unordered_map<std::string, std::unordered_set<std::string>> dependencies_;
};
} // namespace perastage::focus
