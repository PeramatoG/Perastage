/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/dmx_patch_snapshot.h"
#include "fixture_patch_service.h"
#include <bitset>

namespace dmx_patch {
enum class Rejection {
  None, Missing, Locked, UnknownMode, Unresolved, NoPrimary, TooLarge,
  InvalidAssignment, Network, FirstOverflow, Range, Uncertain
};
struct Span {
  std::string uuid;
  Address start;
  int width;
  bool changed;
};
struct Plan {
  Rejection error = Rejection::None;
  std::vector<Span> spans;
  // First shared channel for an allowed drop, or the blocking uncertain address.
  std::optional<Address> conflict;
  bool Changed() const;
};
struct Prepared {
  struct Target {
    std::string uuid;
    std::set<int> offsets;
    std::optional<Address> previous;
  };
  struct Occupancy {
    std::bitset<512> physical, uncertain;
  };
  std::map<Universe, Occupancy> occupied;
  std::vector<Target> targets;
  Rejection error = Rejection::None;
  Plan At(Address start) const;
};
using NetworkCheck = std::function<bool(const Fixture &)>;
Prepared Prepare(const MvrScene &, const Snapshot &, const std::vector<std::string> &ordered,
                 bool editable, const NetworkCheck &network);
struct Change {
  std::string uuid;
  perastage::patch::FixturePatchResult patch;
};
// Prepare every write before the caller creates a history entry.
std::vector<Change> Stage(const MvrScene &, const Plan &);
template<class Session>
bool Commit(Session &session, const Plan &plan) {
  auto &scene = session.GetScene();
  auto changes = Stage(scene, plan);
  if (changes.empty()) return false;
  session.PushUndoState("interactive DMX patch");
  for (auto &[id, patch] : changes) {
    auto &fixture = scene.fixtures.at(id);
    fixture.address = std::move(patch.primary);
    fixture.dmxAddresses = std::move(patch.addresses);
  }
  return true;
}
} // namespace dmx_patch
