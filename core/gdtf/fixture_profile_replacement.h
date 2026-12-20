/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "fixture_network_reference.h"
#include "fixture_patch_service.h"
#include "gdtf/gdtf_mode_channel_browser.h"
#include "gdtf_description_reader.h"
#include "gdtf_resolution.h"
#include "runtime_storage.h"
#include <charconv>
#include <limits>

namespace fixture_replacement {
using Batch = std::vector<std::pair<std::string, Fixture>>;

// The caller validates access and the snapshot before publishing. Retain the
// workspace in the scene so history and project saves can use the same bytes.
template<class Session>
void Commit(Session &session, Batch &batch, const std::vector<std::string> &selection,
            runtime_storage::SceneResourceLeasePtr lease = {}) {
  if (batch.empty()) return;
  auto &scene = session.GetScene();
  if (lease) scene.runtimeResourceLeases.reserve(scene.runtimeResourceLeases.size() + 1);
  session.PushUndoState("replace selected fixtures");
  if (lease) scene.runtimeResourceLeases.push_back(std::move(lease));
  for (auto &[uuid, candidate] : batch)
    scene.fixtures.at(uuid) = std::move(candidate);
  session.SetSelectedFixtures(selection);
}

inline bool Accepted(const gdtf_resolution::Resolution &result) {
  using namespace gdtf_resolution;
  const auto &choice = result.applied;
  if (choice.path.empty() || choice.mode.empty()) return false;
  if (choice.source == Source::Local) return result.status == Status::Local;
  return choice.source == Source::Catalog && (result.status == Status::Downloaded ||
      result.status == Status::Identical || result.status == Status::Reused);
}

// Only reuse a binding after the queue compared the actual package bytes.
// Keeping the existing reference prevents a second archive entry for a mode edit.
inline bool Bind(Fixture &fixture, const gdtf_resolution::Resolution &result) {
  const auto &choice = result.applied;
  if (!Accepted(result)) return false;
  if (result.status == gdtf_resolution::Status::Identical &&
      fixture.package.Matches(fixture.gdtfSpec) && fixture.package.source == "share" &&
      fixture.package.revisionId == choice.revisionId && !choice.revisionId.empty()) {
    if (fixture.gdtfMode == choice.mode) return false;
  } else {
    fixture.gdtfSpec = choice.path;
    const auto name = result.packageNames.find(choice.path);
    fixture.package = {choice.path, name == result.packageNames.end()
        ? gdtf_package::Leaf(choice.path) : name->second,
        choice.revisionId.empty() ? "local" : "share", choice.revisionId};
  }
  fixture.gdtfMode = choice.mode;
  return true;
}

inline void ApplyPhysicalProperties(Fixture &candidate,
    const gdtf::GdtfDescriptionSnapshot &description, const std::string &replacementColor) {
  candidate.weightKg = description.weightKg;
  candidate.SetSourcePlanningPower(description.electricalPower.planningW);
  candidate.physicalPropertiesSource = candidate.planningPowerOverrideW
      ? FixturePhysicalPropertiesSource::Manual : FixturePhysicalPropertiesSource::Gdtf;
  candidate.physicalPropertiesDirty = candidate.planningPowerOverrideW.has_value();
  candidate.automaticVisualColorHex = replacementColor;
}

inline std::string ValidateReplacementPatch(
    const Fixture &candidate, const gdtf::GdtfDmxModeNode &mode,
    const std::optional<fixture_network::WireNames> &wireNames) {
  using namespace perastage::patch;
  const auto network = fixture_network::CheckReferences(candidate, wireNames);
  if (!network)
    return network.detail;
  auto patch = ResolveFixturePatch(candidate);
  if (!patch)
    return patch.detail;
  if (!patch.addresses) {
    // Older and manually patched fixtures may only have a primary projection.
    if (patch.primary.empty()) return {};
    if (!IsDmxValue(patch.primary)) return "Invalid DMX address: " + patch.primary;
    patch.addresses.emplace().entries.push_back({"0", patch.primary});
  }
  for (const auto &entry : patch.addresses->entries) {
    const auto key = DmxInteger(entry.breakId.value_or("0"), false);
    int index = -1;
    if (key) {
      const auto number = std::from_chars(key->data(), key->data() + key->size(), index);
      if (number.ec != std::errc{})
        index = -1;
    }
    const auto footprint = index < 0 || index == std::numeric_limits<int>::max()
        ? mode.footprintsByBreak.end() : mode.footprintsByBreak.find(index + 1);
    // Primary addresses may represent planning for a zero-channel fixture.
    if (index != 0 && footprint == mode.footprintsByBreak.end())
      return "DMX break " + entry.breakId.value_or("0") +
             " does not exist in mode " + candidate.gdtfMode;
    if (footprint != mode.footprintsByBreak.end()) {
      // Computing a channel does not require the universe to fit in the
      // legacy editable integer range.
      const auto value = TrimDmx(entry.value);
      const auto dot = value.find('.');
      const auto digits = DmxInteger(dot == std::string_view::npos
                                        ? value : value.substr(dot + 1), false);
      if (!digits)
        return "Invalid DMX address: " + entry.value;
      int channel = 0;
      for (const char digit : *digits)
        channel = (channel * 10 + digit - '0') % 512;
      if (channel == 0)
        channel = 512;
      if (footprint->second > 513 - channel)
        return "DMX address " + entry.value + " exceeds the universe in mode " +
               candidate.gdtfMode;
    }
  }
  return {};
}

} // namespace fixture_replacement
