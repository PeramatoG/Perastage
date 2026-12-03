#include "scene_navigator_actions.h"
#include "mainwindow.h"

#include "configmanager.h"
#include "consolepanel.h"
#include "editable_focus_utils.h"
#include "fixturetablepanel.h"
#include "guiconfigservices.h"
#include "supporttablepanel.h"
#include "json.hpp"
#include "project_fixture_identity.h"
#include "organization/position_identity.h"
#include "layer_identity.h"
#include "sceneobjecttablepanel.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include <wx/window.h>
#include <wx/msgdlg.h>

namespace {

struct PasteBeforeState {
  MvrScene scene;
  SelectionState selection;
  ConfigManager::DirtyState dirty;
  std::optional<std::string> labelOverrides;
};

bool PasteDestinationsEditable(const ConfigManager &config,
                               const scene_clipboard::Payload &payload) {
  namespace access = perastage::scene_access;
  const auto flags = config.GetSceneAccessFlags();
  if (flags.locked.empty())
    return true;
  const auto &scene = config.GetScene();
  const auto &index = config.GetSceneAccessIndex();
  const perastage::organization::PositionIndex positions(scene);
  for (const auto &item : payload.items) {
    const bool allowed = std::visit([&](const auto &source) {
      auto layer = source.layerUuid.empty() && source.layer.empty()
                       ? layerdomain::DefaultLayerUuid() : source.layerUuid;
      if (const auto parent = scene.groupObjects.find(source.parentGroupUuid);
          parent != scene.groupObjects.end()) {
        const access::ObjectReference group{perastage::scene_identity::ObjectKind::Group,
                                            parent->first};
        if (index.Validate(std::span(&group, 1), false, false))
          return false;
        layer = parent->second.layerUuid;
      }
      if (!scene.layers.contains(layer) ||
          flags.locked.contains({access::OrganizationKind::Layer, layer}) ||
          flags.locked.contains({access::OrganizationKind::Class, source.classing}))
        return false;
      if constexpr (requires { source.positionName; }) {
        const auto position = positions.For(source);
        if (position.state == perastage::organization::PositionState::Resolved &&
            flags.locked.contains({access::OrganizationKind::Position, position.value}))
          return false;
      }
      return true;
    }, item.value);
    if (!allowed)
      return false;
  }
  return true;
}

// Reads fixture label overrides as opaque JSON values keyed by fixture UUID.
std::unordered_map<std::string, std::string>
ReadFixtureLabelOverrides(const ConfigManager &config) {
  std::unordered_map<std::string, std::string> overrides;
  const auto raw = config.GetValue(project_identity::kFixtureLabelOverridesConfigKey);
  if (!raw)
    return overrides;
  const auto parsed = nlohmann::json::parse(*raw, nullptr, false);
  if (!parsed.is_object())
    return overrides;
  for (auto it = parsed.begin(); it != parsed.end(); ++it)
    overrides.emplace(it.key(), it.value().dump());
  return overrides;
}

// Writes fixture label overrides without interpreting their renderer-owned schema.
void WriteFixtureLabelOverrides(
    ConfigManager &config,
    const std::unordered_map<std::string, std::string> &overrides) {
  nlohmann::json serialized = nlohmann::json::object();
  for (const auto &[uuid, rawValue] : overrides) {
    const auto value = nlohmann::json::parse(rawValue, nullptr, false);
    if (!value.is_discarded())
      serialized[uuid] = value;
  }
  if (serialized.empty())
    config.RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
  else
    config.SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                    serialized.dump());
}

// Copies the central application selection into the domain selection type.
SelectionState BuildSelection(const ConfigManager &config) {
  SelectionState selection;
  selection.SetSelectedFixtures(config.GetSelectedFixtures());
  selection.SetSelectedTrusses(config.GetSelectedTrusses());
  selection.SetSelectedSupports(config.GetSelectedSupports());
  selection.SetSelectedSceneObjects(config.GetSelectedSceneObjects());
  return selection;
}

// Reports whether native text or cell clipboard handling owns the current focus.
bool EditableControlOwnsClipboard() {
  return gui::IsEditableWidgetFocused(wxWindow::FindFocus());
}

// Converts a selectable MVR node type into the shared placement type.
ContinuousPlacementType PlacementTypeForNode(MvrNodeType type) {
  switch (type) {
  case MvrNodeType::Fixture: return ContinuousPlacementType::Fixture;
  case MvrNodeType::Truss: return ContinuousPlacementType::Truss;
  case MvrNodeType::Support: return ContinuousPlacementType::Support;
  case MvrNodeType::SceneObject: return ContinuousPlacementType::SceneObject;
  case MvrNodeType::GroupObject: return ContinuousPlacementType::None;
  }
  return ContinuousPlacementType::None;
}

// Selects one confirmed clipboard node in its owning central selection bucket.
void SelectConfirmedNode(ConfigManager &config, MvrNodeType type,
                         const std::string &uuid) {
  config.SetSelectedFixtures(type == MvrNodeType::Fixture
                                 ? std::vector<std::string>{uuid}
                                 : std::vector<std::string>{});
  config.SetSelectedTrusses(type == MvrNodeType::Truss
                                ? std::vector<std::string>{uuid}
                                : std::vector<std::string>{});
  config.SetSelectedSupports(type == MvrNodeType::Support
                                 ? std::vector<std::string>{uuid}
                                 : std::vector<std::string>{});
  config.SetSelectedSceneObjects(type == MvrNodeType::SceneObject
                                     ? std::vector<std::string>{uuid}
                                     : std::vector<std::string>{});
}

} // namespace

// Captures the supported central scene selection without mutating the project.
void MainWindow::OnCopy(wxCommandEvent &event) {
  if (EditableControlOwnsClipboard()) {
    event.Skip();
    return;
  }
  if (CopySceneSelection() && consolePanel)
    consolePanel->AppendMessage("Copied selected scene elements");
}

bool MainWindow::CopySceneSelection() {
  const auto &config = guiConfigServices->LegacyConfigManager();
  return sceneClipboard.Capture(config.GetScene(), BuildSelection(config),
                                sceneClipboardEpoch, ReadFixtureLabelOverrides(config));
}

bool MainWindow::IsScenePlacementActive() const {
  return (viewport2DPanel && viewport2DPanel->IsContinuousPlacementActive()) ||
         (viewportPanel && viewportPanel->IsContinuousPlacementActive());
}

void MainWindow::DuplicateSceneSelection(bool in3D) {
  if (!IsScenePlacementActive() && CopySceneSelection())
    PasteSceneClipboard(in3D);
}

// Captures and removes the supported central scene selection as one edit.
void MainWindow::OnCut(wxCommandEvent &event) {
  if (EditableControlOwnsClipboard()) {
    event.Skip();
    return;
  }
  ConfigManager &config = guiConfigServices->LegacyConfigManager();
  SelectionState selection = BuildSelection(config);
  auto overrides = ReadFixtureLabelOverrides(config);
  scene_clipboard::Service candidate;
  if (!candidate.Capture(config.GetScene(), selection,
                              sceneClipboardEpoch, overrides)) {
    return;
  }
  std::vector<scene_grouping::SceneTransformTarget> targets;
  for (const auto &item : candidate.GetPayload().items)
    targets.push_back({item.type, item.sourceUuid});
  if (!gui::organization::CheckRemovalEditable(*this, config, targets))
    return;
  config.PushUndoState("cut scene elements");
  const auto result = candidate.Cut(config.GetScene(), selection,
                                         sceneClipboardEpoch, &overrides);
  if (!result.changed)
    return;
  sceneClipboard = std::move(candidate);
  WriteFixtureLabelOverrides(config, overrides);
  config.SetSelectedFixtures({});
  config.SetSelectedTrusses({});
  config.SetSelectedSupports({});
  config.SetSelectedSceneObjects({});
  RefreshAfterSceneChange();
  if (consolePanel)
    consolePanel->AppendMessage("Cut selected scene elements");
}

void MainWindow::OnPaste(wxCommandEvent &event) {
  if (EditableControlOwnsClipboard()) {
    event.Skip();
    return;
  }
  if (!IsScenePlacementActive())
    PasteSceneClipboard();
}

// Pastes clipboard values into the current scene and selects the new instances.
void MainWindow::PasteSceneClipboard(std::optional<bool> target3D) {
  if (!sceneClipboard.CanPaste(sceneClipboardEpoch))
    return;
  ConfigManager &config = guiConfigServices->LegacyConfigManager();
  if (!PasteDestinationsEditable(config, sceneClipboard.GetPayload())) {
    wxMessageBox(_("The paste destination includes protected scene elements."),
                 _("Paste"), wxOK | wxICON_INFORMATION, this);
    return;
  }
  auto overrides = ReadFixtureLabelOverrides(config);
  auto before = std::make_shared<PasteBeforeState>(PasteBeforeState{
      config.GetScene(), BuildSelection(config), config.CaptureDirtyState(),
      config.GetValue(project_identity::kFixtureLabelOverridesConfigKey)});
  const auto result = sceneClipboard.Paste(config.GetScene(), sceneClipboardEpoch, &overrides);
  if (!result.changed)
    return;

  std::vector<std::string> fixtures;
  std::vector<std::string> trusses;
  std::vector<std::string> supports;
  std::vector<std::string> objects;
  for (const auto &node : result.nodes) {
    switch (node.type) {
    case MvrNodeType::Fixture: fixtures.push_back(node.uuid); break;
    case MvrNodeType::Truss: trusses.push_back(node.uuid); break;
    case MvrNodeType::Support: supports.push_back(node.uuid); break;
    case MvrNodeType::SceneObject: objects.push_back(node.uuid); break;
    case MvrNodeType::GroupObject: break;
    }
  }
  WriteFixtureLabelOverrides(config, overrides);
  config.RestoreDirtyState(before->dirty);
  config.SetSelectedFixtures(fixtures);
  config.SetSelectedTrusses(trusses);
  config.SetSelectedSupports(supports);
  config.SetSelectedSceneObjects(objects);
  RefreshAfterSceneChange();
  if (fixturePanel) fixturePanel->SelectByUuid(fixtures, false);
  if (trussPanel) trussPanel->SelectByUuid(trusses, false);
  if (supportPanel) supportPanel->SelectByUuid(supports, false);
  if (sceneObjPanel) sceneObjPanel->SelectByUuid(objects, false);
  if (result.nodes.size() == 1) {
    const ContinuousPlacementType type =
        PlacementTypeForNode(result.nodes.front().type);
    const std::string provisionalUuid = result.nodes.front().uuid;
    const MvrNodeType nodeType = result.nodes.front().type;
    auto confirm = [this, before, nodeType](const std::string &confirmedUuid)
        -> std::string {
      ConfigManager &activeConfig = guiConfigServices->LegacyConfigManager();
      activeConfig.PushUndoSnapshot(before->scene, before->selection,
                                    before->labelOverrides,
                                    "paste scene element");
      SelectConfirmedNode(activeConfig, nodeType, confirmedUuid);
      PasteBeforeState nextBefore{
          activeConfig.GetScene(), BuildSelection(activeConfig),
          activeConfig.CaptureDirtyState(),
          activeConfig.GetValue(
              project_identity::kFixtureLabelOverridesConfigKey)};
      auto activeOverrides = ReadFixtureLabelOverrides(activeConfig);
      const auto next = sceneClipboard.Paste(activeConfig.GetScene(),
                                             sceneClipboardEpoch,
                                             &activeOverrides);
      if (!next.changed || next.nodes.size() != 1)
        return {};
      WriteFixtureLabelOverrides(activeConfig, activeOverrides);
      activeConfig.RestoreDirtyState(nextBefore.dirty);
      *before = std::move(nextBefore);
      return next.nodes.front().uuid;
    };
    auto cancel = [this, before](const std::string &) {
      ConfigManager &activeConfig = guiConfigServices->LegacyConfigManager();
      activeConfig.GetScene() = before->scene;
      activeConfig.SetSelectedFixtures(before->selection.GetSelectedFixtures());
      activeConfig.SetSelectedTrusses(before->selection.GetSelectedTrusses());
      activeConfig.SetSelectedSupports(before->selection.GetSelectedSupports());
      activeConfig.SetSelectedSceneObjects(
          before->selection.GetSelectedSceneObjects());
      if (before->labelOverrides)
        activeConfig.SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                              *before->labelOverrides);
      else
        activeConfig.RemoveKey(
            project_identity::kFixtureLabelOverridesConfigKey);
      activeConfig.RestoreDirtyState(before->dirty);
    };
    const bool use2D = viewport2DPanel && viewport2DPanel->IsShownOnScreen() &&
                       !target3D.value_or(false) &&
                       (target3D.has_value() || viewport2DPanel->HasFocus() || !viewportPanel ||
                        !viewportPanel->IsShownOnScreen());
    if (use2D) {
      viewport2DPanel->BeginClipboardContinuousPlacement(
          type, provisionalUuid, std::move(confirm), std::move(cancel));
    } else {
      if (!viewportPanel || !viewportPanel->IsShownOnScreen())
        Ensure2DViewportAvailable();
      if (viewportPanel && viewportPanel->IsShownOnScreen())
        viewportPanel->BeginClipboardContinuousPlacement(
            type, provisionalUuid, std::move(confirm), std::move(cancel));
      else if (viewport2DPanel)
        viewport2DPanel->BeginClipboardContinuousPlacement(
            type, provisionalUuid, std::move(confirm), std::move(cancel));
    }
  } else {
    scene_grouping::ObjectSelection batch{fixtures, trusses, supports, objects};
    auto restoreBefore = [this, before]() {
      ConfigManager &active = guiConfigServices->LegacyConfigManager();
      active.GetScene() = before->scene;
      active.SetSelectedFixtures(before->selection.GetSelectedFixtures());
      active.SetSelectedTrusses(before->selection.GetSelectedTrusses());
      active.SetSelectedSupports(before->selection.GetSelectedSupports());
      active.SetSelectedSceneObjects(
          before->selection.GetSelectedSceneObjects());
      if (before->labelOverrides)
        active.SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                        *before->labelOverrides);
      else
        active.RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
      active.RestoreDirtyState(before->dirty);
    };
    auto confirm = [this, before]() {
      ConfigManager &active = guiConfigServices->LegacyConfigManager();
      const MvrScene finalScene = active.GetScene();
      const SelectionState finalSelection = BuildSelection(active);
      const auto finalOverrides = active.GetValue(
          project_identity::kFixtureLabelOverridesConfigKey);
      active.GetScene() = before->scene;
      active.SetSelectedFixtures(before->selection.GetSelectedFixtures());
      active.SetSelectedTrusses(before->selection.GetSelectedTrusses());
      active.SetSelectedSupports(before->selection.GetSelectedSupports());
      active.SetSelectedSceneObjects(before->selection.GetSelectedSceneObjects());
      if (before->labelOverrides)
        active.SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                        *before->labelOverrides);
      else
        active.RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
      active.RestoreDirtyState(before->dirty);
      active.PushUndoState("paste scene elements");
      active.GetScene() = finalScene;
      active.SetSelectedFixtures(finalSelection.GetSelectedFixtures());
      active.SetSelectedTrusses(finalSelection.GetSelectedTrusses());
      active.SetSelectedSupports(finalSelection.GetSelectedSupports());
      active.SetSelectedSceneObjects(finalSelection.GetSelectedSceneObjects());
      if (finalOverrides)
        active.SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                        *finalOverrides);
      RefreshAfterSceneChange();
    };
    auto cancel = [this, restoreBefore]() {
      restoreBefore();
      RefreshAfterSceneChange();
    };
    const bool use3D = viewportPanel && viewportPanel->IsShownOnScreen() &&
                       target3D.value_or(viewportPanel->HasFocus());
    if (use3D) {
      viewportPanel->BeginClipboardBatchPlacement(
          batch, std::move(confirm), std::move(cancel));
    } else {
      Ensure2DViewportAvailable();
      if (viewport2DPanel)
      viewport2DPanel->BeginClipboardBatchPlacement(
          batch, std::move(confirm), std::move(cancel));
    }
  }
  if (consolePanel)
    consolePanel->AppendMessage("Pasted scene elements");
}

// Clears clipboard data after the active project scene is replaced.
void MainWindow::InvalidateSceneClipboard() {
  sceneClipboard.Clear();
  ++sceneClipboardEpoch;
  if (sceneClipboardEpoch == 0)
    sceneClipboardEpoch = 1;
}

// Cancels transient clipboard nodes before persistence or scene replacement.
void MainWindow::CancelActiveSceneClipboardPlacement() {
  if (viewport2DPanel && viewport2DPanel->IsClipboardPlacementActive())
    viewport2DPanel->CancelClipboardPlacement();
  if (viewportPanel && viewportPanel->IsClipboardPlacementActive())
    viewportPanel->CancelClipboardPlacement();
}
