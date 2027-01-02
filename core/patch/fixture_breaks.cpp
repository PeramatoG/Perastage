/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/fixture_breaks.h"

namespace dmx_patch {
FixtureBreaks InspectBreaks(const Fixture &fixture, const Allocation &a) {
  using namespace perastage::patch;
  FixtureBreaks view;
  view.declared = a.declared;
  for (const auto &id : a.declared) view.rows[id].declared = true;
  BreakIds seen;
  if (fixture.dmxAddresses) {
    for (const auto &entry : fixture.dmxAddresses->entries) {
      auto id = DmxInteger(entry.breakId.value_or("0"), false);
      if (!id) { view.unmapped.push_back(entry); continue; }
      auto &row = view.rows[*id];
      row.duplicate |= !seen.insert(*id).second;
      row.invalid |= DmxPrimaryProjection(entry.value).empty();
      row.unexpected = a.known && !row.declared;
      if (row.duplicate || row.invalid) row.address.clear();
      else row.address = DmxPrimaryProjection(entry.value);
    }
  } else if (!fixture.address.empty()) {
    auto &row = view.rows["0"];
    row.address = DmxPrimaryProjection(fixture.address);
    row.invalid = row.address.empty();
    row.unexpected = a.known && !row.declared;
  }
  if (view.rows.empty() && view.unmapped.empty()) view.rows["0"];
  for (auto &[id, row] : view.rows) {
    row.id = id;
    row.overlap = a.overlaps.contains(id);
    const auto offsets = a.offsets.find(id);
    if (offsets == a.offsets.end() || offsets->second.empty()) continue;
    const auto last = *offsets->second.rbegin();
    if (!a.uncertainBreaks.contains(id) && (!a.unresolved || !a.uncertainBreaks.empty()))
      row.width = last;
    if (auto start = a.starts.find(id); start != a.starts.end())
      row.overflow = last > 513 - start->second.channel;
  }
  return view;
}

BreakSelection SelectBreaks(const std::vector<FixtureBreaks> &views, const std::string &preferred) {
  BreakSelection result;
  std::map<std::string, BreakChoice> byId;
  for (const auto &view : views) {
    result.visible |= view.Multiple();
    for (const auto &[id, row] : view.rows) {
      auto &choice = byId[id];
      if (!choice.supported++) {
        choice.id = id;
        choice.address = row.address;
        choice.width = row.width;
      } else {
        choice.mixedAddress |= choice.address != row.address;
        choice.mixedWidth |= choice.width != row.width;
      }
      choice.editable &= row.Editable();
    }
  }
  for (auto &[id, choice] : byId) {
    choice.editable &= choice.supported == views.size();
    result.choices.push_back(std::move(choice));
  }
  std::ranges::sort(result.choices, [](const auto &a, const auto &b) {
    return a.id.size() == b.id.size() ? a.id < b.id : a.id.size() < b.id.size();
  });
  for (size_t i = 0; i < result.choices.size(); ++i)
    if (result.choices[i].id == preferred) result.current = i;
  return result;
}

std::optional<std::string> UnsafePlacement(const Snapshot &snapshot, const std::set<std::string> &targets) {
  for (const auto &id : targets)
    if (!snapshot.allocations.contains(id)) return id;
  for (const auto &[id, a] : snapshot.allocations) {
    if (!targets.contains(id) && a.starts.empty() && !a.invalid) continue;
    if (!a.known || a.invalid || a.unresolved || a.offsets.size() != 1 ||
        !a.offsets.contains("0") || a.offsets.at("0").empty() ||
        *a.offsets.at("0").rbegin() > 512 || a.starts.size() > 1 ||
        (!a.starts.empty() && !a.starts.contains("0"))) return id;
  }
  return {};
}
BreakBatch StageBreaks(const MvrScene &scene, const Snapshot &snapshot,
                       const std::vector<BreakEdit> &edits) {
  BreakBatch batch;
  std::set<std::string> seen;
  for (const auto &[id, values] : edits) {
    if (!seen.insert(id).second || !scene.fixtures.contains(id) || !snapshot.allocations.contains(id))
      return {"Missing or repeated fixture in DMX edit."};
    const auto &f = scene.fixtures.at(id);
    const auto &a = snapshot.allocations.at(id);
    if (f.uuid != id || a.mode != f.gdtfMode || a.spec != f.gdtfSpec ||
        a.original != f.dmxAddresses || a.primary != f.address)
      return {"DMX assignments or mode changed. Refresh the selection."};
    auto result = perastage::patch::PrepareBreakEdits(f, a.declared, values);
    if (!result) return {result.detail};
    if (result.addresses != f.dmxAddresses || result.primary != f.address)
      batch.changes.push_back(std::move(result));
  }
  return batch;
}

} // namespace dmx_patch
