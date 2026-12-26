/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "fixture_network_reference.h"
#include "gdtf/fixture_mode_patch.h"
#include "gdtf_description_reader.h"
#include "gdtf_resolution.h"
#include "runtime_storage.h"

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
  const auto network = fixture_network::CheckReferences(candidate, wireNames);
  if (!network)
    return network.detail;
  return ValidateModePatch(candidate, mode);
}

} // namespace fixture_replacement
