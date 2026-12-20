/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/interactive_patch.h"
#include <algorithm>
#include <limits>

namespace dmx_patch {
namespace {
constexpr Universe last = std::numeric_limits<int>::max();
std::string Text(Address address) {
  return std::to_string(address.universe) + "." + std::to_string(address.channel);
}
Rejection Check(const Fixture &fixture, const Allocation &a, const NetworkCheck &network) {
  if (!a.known) return Rejection::UnknownMode;
  if (a.unresolved) return Rejection::Unresolved;
  if (a.invalid) return Rejection::InvalidAssignment;
  if (!a.offsets.contains("0")) return Rejection::NoPrimary;
  if (*a.offsets.at("0").rbegin() > 512) return Rejection::TooLarge;
  if (fixture.dmxAddresses && !fixture.dmxAddresses->networks.empty() &&
      (!network || !network(fixture))) return Rejection::Network;
  for (const auto &[key, start] : a.starts) {
    if (key == "0") continue;
    if (!a.offsets.contains(key) || *a.offsets.at(key).rbegin() > 513 - start.channel)
      return Rejection::InvalidAssignment;
  }
  for (const auto &[key, offsets] : a.offsets)
    if (key != "0" && !a.starts.contains(key)) return Rejection::InvalidAssignment;
  if (a.starts.contains("0") && a.starts.at("0").universe > last)
    return Rejection::InvalidAssignment;
  if (!a.starts.empty() && !a.starts.contains("0"))
    return Rejection::InvalidAssignment;
  return Rejection::None;
}
}
Prepared Prepare(const MvrScene &scene, const Snapshot &snapshot,
                 const std::vector<std::string> &ordered, bool editable, const NetworkCheck &network) {
  Prepared result;
  if (!editable) { result.error = Rejection::Locked; return result; }
  std::set<std::string> moved;
  for (const auto &id : ordered) {
    if (!moved.insert(id).second) continue;
    if (!scene.fixtures.contains(id) || !snapshot.allocations.contains(id)) {
      result.error = Rejection::Missing;
      return result;
    }
    const auto &a = snapshot.allocations.at(id);
    result.error = Check(scene.fixtures.at(id), a, network);
    if (result.error != Rejection::None) return result;
    result.targets.push_back({id, a.offsets.at("0"),
        a.starts.contains("0") ? std::optional(a.starts.at("0")) : std::nullopt});
  }
  if (moved.empty()) result.error = Rejection::Missing;
  auto markUncertain = [&](Address start) {
    auto &mask = result.occupied[start.universe].uncertain;
    for (int i = start.channel - 1; i < 512; ++i) mask.set(i);
  };
  for (const auto &[id, a] : snapshot.allocations) {
    for (const auto start : a.ambiguousStarts) markUncertain(start);
    for (const auto &[key, start] : a.starts) {
      if (key == "0" && moved.contains(id)) continue;
      auto &cells = result.occupied[start.universe];
      // An unknown span can extend to the end of its universe. Never infer
      // physical occupancy from the optional declared-offset overlay.
      if (!a.known || a.unresolved || a.invalid || !a.offsets.contains(key))
        markUncertain(start);
      if (a.offsets.contains(key))
        for (int offset : a.offsets.at(key))
          if (offset <= 513 - start.channel) cells.physical.set(start.channel + offset - 2);
    }
  }
  return result;
}

Plan Prepared::At(Address start) const {
  Plan plan;
  plan.error = error;
  if (error != Rejection::None) return plan;
  if (!start.universe || start.universe > last || start.channel < 1 || start.channel > 512) {
    plan.error = Rejection::Range;
    return plan;
  }
  for (const auto &target : targets) {
    const int width = *target.offsets.rbegin();
    if (width > 513 - start.channel) {
      if (plan.spans.empty() || start.universe == last) {
        plan.spans.push_back({target.uuid, start, 513 - start.channel, true});
        plan.error = plan.spans.size() == 1 ? Rejection::FirstOverflow : Rejection::Range;
        return plan;
      }
      start = {start.universe + 1, 1};
    }
    const bool changed = target.previous != start;
    plan.spans.push_back({target.uuid, start, width, changed});
    const auto found = occupied.find(start.universe);
    // Consecutive spans are disjoint by construction. Check only real bytes
    // against stationary primary assignments and all preserved breaks.
    if (changed && found != occupied.end()) {
      for (const int offset : target.offsets) {
        const int index = start.channel + offset - 2;
        const auto &cells = found->second;
        // Sharing a known channel is intentional in some rigs. Keep checking
        // the entire batch so a warning cannot mask a later invalid address.
        if (cells.physical[index] && !plan.conflict)
          plan.conflict = Address{start.universe, index + 1};
        if (cells.uncertain[index]) {
          plan.error = Rejection::Uncertain;
          plan.conflict = Address{start.universe, index + 1};
          return plan;
        }
      }
    }
    start.channel += width;
  }
  return plan;
}
bool Plan::Changed() const {
  return error == Rejection::None &&
      std::any_of(spans.begin(), spans.end(), [](const auto &span) { return span.changed; });
}
std::vector<Change> Stage(const MvrScene &scene, const Plan &plan) {
  std::vector<Change> changes;
  if (!plan.Changed()) return changes;
  for (const auto &span : plan.spans) {
    if (!span.changed) continue;
    const auto found = scene.fixtures.find(span.uuid);
    if (found == scene.fixtures.end()) return {};
    auto patch = perastage::patch::PrepareFixturePrimaryPatch(found->second, Text(span.start));
    if (!patch) return {};
    changes.push_back({span.uuid, std::move(patch)});
  }
  return changes;
}
} // namespace dmx_patch
