/* This file is part of Perastage. */
#include "fixture_patch_workflow.h"
#include "autopatcher.h"
#include "configmanager.h"
#include "consolepanel.h"

#include <wx/intl.h>

namespace fixture_patch_workflow {
bool AutoPatch(ConfigManager &config, const AutoPatcher::Footprint &count) {
  auto candidate = config.GetScene();
  const auto selected = config.GetSelectedFixtures();
  const auto result = count
      ? (selected.empty() ? AutoPatcher::AutoPatch(candidate, 1, 1, count)
                          : AutoPatcher::AutoPatchSelection(candidate, selected, count))
      : (selected.empty() ? AutoPatcher::AutoPatch(candidate)
                          : AutoPatcher::AutoPatchSelection(candidate, selected));
  if (!result) {
    if (ConsolePanel::Instance())
      ConsolePanel::Instance()->AppendMessage(wxString::FromUTF8(result.detail));
    return false;
  }
  using namespace perastage::scene_identity;
  std::vector<ObjectReference> changed;
  const auto &original = config.GetScene().fixtures;
  for (const auto &[uuid, fixture] : candidate.fixtures)
    if (fixture.address != original.at(uuid).address)
      changed.push_back({ObjectKind::Fixture, uuid});
  if (changed.empty())
    return false;
  if (config.GetSceneAccessIndex().Validate(changed, false, false)) {
    if (ConsolePanel::Instance())
      ConsolePanel::Instance()->AppendMessage(_("The selection contains protected scene elements."));
    return false;
  }
  config.PushUndoState("auto patch");
  config.GetScene().fixtures = std::move(candidate.fixtures);
  return true;
}
}
