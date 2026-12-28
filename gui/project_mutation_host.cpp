#include "project_mutation_host.h"

#include "configmanager.h"
#include <stdexcept>
#include "project_fixture_identity.h"

// Creates an application mutation publisher backed by the active project.
GuiProjectMutationHost::GuiProjectMutationHost(ConfigManager &config, std::function<void()> afterSnapshot)
    : config_(config), afterSnapshot_(std::move(afterSnapshot)), selectionOrderBefore_(config.GetOrderedSelection()) {}

std::optional<perastage::command::Diagnostic> GuiProjectMutationHost::CheckTransform(
    std::span<const scene_grouping::SceneTransformTarget> targets) const {
  using namespace perastage::command;
  const auto &access = config_.GetSceneAccessIndex();
  if (!access.HasLocks())
    return std::nullopt;
  const auto denied = access.ValidateTransform(targets, false);
  if (!denied)
    return std::nullopt;
  std::string message = "Scene access prevents transforming the requested targets.";
  if (denied->scope)
    message += " Locked scope: " + denied->scope->uuid + ".";
  return Diagnostic{DiagnosticSeverity::Error, DiagnosticPhase::Validation,
                    "scene.transform.access_denied", std::move(message)};
}

void GuiProjectMutationHost::PrepareSceneMutation() {
  if (authorization && !authorization()) throw std::runtime_error("stale_session");
  config_.CancelScenePreview();
  selectionOrderBefore_ = config_.GetOrderedSelection();
}

// Publishes the exact pre-command scene and selection as one Undo entry.
perastage::command::MutationPublication GuiProjectMutationHost::CommitMutation(
    const MvrScene &sceneBefore,
    const scene_grouping::ObjectSelection &selectionBefore,
    const std::string &undoLabel) {
  if (authorization && !authorization()) throw std::runtime_error("stale_session");
  SelectionState selection;
  selection.SetSelectedFixtures(selectionBefore.fixtures);
  selection.SetSelectedTrusses(selectionBefore.trusses);
  selection.SetSelectedSupports(selectionBefore.supports);
  selection.SetSelectedSceneObjects(selectionBefore.sceneObjects);
  selection.SetSelectedGroupObjects(selectionBefore.groupObjects);
  selection.RestoreOrderedSelection(selectionOrderBefore_);
  config_.PushUndoSnapshot(
      sceneBefore, selection,
      config_.GetValue(project_identity::kFixtureLabelOverridesConfigKey),
      undoLabel);
  if (afterSnapshot_)
    afterSnapshot_();
  config_.NotifyChange(ConfigManager::Change::Scene);
  return {true, config_.IsDirty()};
}
