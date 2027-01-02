/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/dmx_patch_snapshot.h"
#include "fixture_patch_service.h"

namespace dmx_patch {
struct BreakRow {
  std::string id, address;
  std::optional<int> width;
  bool declared = false, unexpected = false, invalid = false, duplicate = false;
  bool overflow = false, overlap = false;
  bool Editable() const { return !invalid && !duplicate; }
  bool Warning() const {
    return !Editable() || unexpected || overflow || overlap || !width || (declared && address.empty());
  }
};
struct FixtureBreaks {
  std::map<std::string, BreakRow> rows;
  std::vector<FixtureDmxAddress> unmapped;
  perastage::patch::BreakIds declared;
  bool Multiple() const { return !unmapped.empty() || rows.size() > 1 || !rows.contains("0"); }
};
FixtureBreaks InspectBreaks(const Fixture &, const Allocation &);

struct BreakChoice {
  std::string id;
  size_t supported = 0;
  bool editable = true, mixedAddress = false, mixedWidth = false;
  std::string address;
  std::optional<int> width;
};
struct BreakSelection {
  std::vector<BreakChoice> choices;
  bool visible = false;
  size_t current = 0;
  const BreakChoice *Selected() const { return current < choices.size() ? &choices[current] : nullptr; }
};
BreakSelection SelectBreaks(const std::vector<FixtureBreaks> &, const std::string &preferred = {});
// Conservative guard for primary-only placement. Explicit edits use PrepareBreakEdits.
std::optional<std::string> UnsafePlacement(const Snapshot &, const std::set<std::string> &targets);
struct BreakEdit {
  std::string uuid;
  perastage::patch::BreakEdits values;
};
struct BreakBatch {
  std::string error;
  std::vector<perastage::patch::FixturePatchResult> changes;
  explicit operator bool() const { return error.empty(); }
};
BreakBatch StageBreaks(const MvrScene &, const Snapshot &, const std::vector<BreakEdit> &);
} // namespace dmx_patch
