#include "hoist_load_recalculation_prompt.h"

#include "configmanager.h"
#include "hoist_load_limit_utils.h"
#include "hoist_weight_distribution.h"
#include "supporttablepanel.h"
#include "rigging_extra_weight_settings.h"
#include "support.h"
#include "hang_position_dialog.h"

#include <algorithm>
#include <vector>
#include <wx/msgdlg.h>

namespace HoistLoadRecalculationPrompt {
using namespace perastage::organization;

bool PromptAndApply(ConfigManager &cfg, wxWindow *parent,
                    const PositionKeys &positionKeys,
                    const bool reloadSupportTable) {
  if (positionKeys.empty())
    return false;
  auto &scene = cfg.GetScene();
  const auto epoch = cfg.GetSceneEpoch();
  const auto revision = cfg.GetRenderRevision();
  const PositionIndex positions(scene);
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto resolvedExtra = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto roundedTotalsByPosition =
      HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(
          scene, resolvedExtra.kilograms, resolvedExtra.blocked);
  const auto incomplete = HoistWeightDistribution::UnresolvedLoadPositions(scene);
  if (std::ranges::any_of(positionKeys, [&](const auto &key) {
        return incomplete.contains(key) || !SafeForAutomaticLoads(key) || resolvedExtra.blocked.contains(key);
      }))
    wxMessageBox(_("Some positions have ambiguous or missing references or extra weight. Their automatic loads were left unchanged."),
                 _("Recalculate hoist loads"), wxOK | wxICON_WARNING, parent);
  if (cfg.GetSceneEpoch() != epoch || cfg.GetRenderRevision() != revision)
    return false;

  std::unordered_set<std::string> supportsInPositions;
  supportsInPositions.reserve(scene.supports.size());
  for (const auto &[supportUuid, support] : scene.supports) {
    const auto supportPosition = positions.For(support);
    if (positionKeys.contains(supportPosition) && roundedTotalsByPosition.contains(supportPosition) &&
        support.loadSource != "Manual")
      supportsInPositions.insert(supportUuid);
  }

  if (supportsInPositions.empty())
    return false;

  wxString message;
  if (positionKeys.size() == 1) {
    message = wxString::Format(
        "Position \"%s\" has hoists.\n\nDo you want to recalculate hoist loads "
        "using the updated rounded rigging total?",
        gui::organization::PositionLabel(positions, *positionKeys.begin()));
  } else {
    message = wxString::Format(
        "%zu positions with hoists were updated.\n\nDo you want to recalculate "
        "hoist loads using the updated rounded rigging totals?",
        positionKeys.size());
  }

  const int answer = wxMessageBox(message, _("Recalculate hoist loads"),
                                  wxYES_NO | wxICON_QUESTION, parent);
  if (answer != wxYES || cfg.GetSceneEpoch() != epoch ||
      cfg.GetRenderRevision() != revision)
    return false;

  std::vector<perastage::scene_identity::ObjectReference> targets;
  targets.reserve(supportsInPositions.size());
  for (const auto &uuid : supportsInPositions)
    targets.push_back({perastage::scene_identity::ObjectKind::Support, uuid});
  if (cfg.GetSceneAccessIndex().Validate(targets, false, false)) {
    wxMessageBox(_("Automatic loads were left unchanged because the calculation includes protected hoists."),
                 _("Recalculate hoist loads"), wxOK | wxICON_INFORMATION, parent);
    return false;
  }

  std::vector<std::string> supportUuids(supportsInPositions.begin(),
                                        supportsInPositions.end());
  std::sort(supportUuids.begin(), supportUuids.end());
  HoistWeightDistribution::ApplyForImportedSupports(scene, supportUuids,
                                                     roundedTotalsByPosition);

  size_t nearCapacityCount = 0;
  size_t overloadedCount = 0;
  for (const auto &supportUuid : supportUuids) {
    auto supportIt = scene.supports.find(supportUuid);
    if (supportIt == scene.supports.end())
      continue;
    const auto effective = ResolveEffectiveSupportData(supportIt->second);
    const auto state =
        HoistLoadLimitUtils::Evaluate(supportIt->second.loadKg, effective.capacityKg);
    if (state == HoistLoadLimitUtils::LoadLimitState::NearCapacity)
      ++nearCapacityCount;
    else if (state == HoistLoadLimitUtils::LoadLimitState::AtOrAboveCapacity)
      ++overloadedCount;
  }

  if (nearCapacityCount > 0 || overloadedCount > 0) {
    wxString warningMessage;
    if (overloadedCount > 0 && nearCapacityCount > 0) {
      warningMessage = wxString::Format(
          "%zu hoist(s) reached or exceeded capacity and %zu hoist(s) are within "
          "75 kg of capacity after recalculation.",
          overloadedCount, nearCapacityCount);
    } else if (overloadedCount > 0) {
      warningMessage = wxString::Format(
          "%zu hoist(s) reached or exceeded capacity after recalculation.",
          overloadedCount);
    } else {
      warningMessage = wxString::Format(
          "%zu hoist(s) are within 75 kg of capacity after recalculation.",
          nearCapacityCount);
    }
    wxMessageBox(warningMessage, _("Hoist load warning"), wxOK | wxICON_WARNING,
                 parent);
  }

  if (reloadSupportTable && SupportTablePanel::Instance())
    SupportTablePanel::Instance()->ReloadData();

  return true;
}

} // namespace HoistLoadRecalculationPrompt
