#include "scene_navigator_actions.h"
#include "mainwindow.h"
#include "dimension_project.h"
#include "uuidutils.h"

#include "configmanager.h"
#include "organization/continuous_placement_scene.h"
#include "preference_draft.h"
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

std::optional<std::string> EncodeFixtureLabelOverrides(
    const std::unordered_map<std::string, std::string> &overrides) {
  nlohmann::json serialized = nlohmann::json::object();
  for (const auto &[uuid, rawValue] : overrides) {
    const auto value = nlohmann::json::parse(rawValue, nullptr, false);
    if (!value.is_discarded())
      serialized[uuid] = value;
  }
  return serialized.empty() ? std::nullopt : std::optional(serialized.dump());
}

void WriteFixtureLabelOverrides(
    ConfigManager &config,
    const std::unordered_map<std::string, std::string> &overrides) {
  if (const auto encoded = EncodeFixtureLabelOverrides(overrides))
    config.SetValue(project_identity::kFixtureLabelOverridesConfigKey, *encoded);
  else
    config.RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
}

void WritePreviewLabels(ConfigManager &config,
                        const std::unordered_map<std::string, std::string> &overrides) {
  ScopedPreferenceDraft draft(&config, [](std::string_view key) {
    return key == project_identity::kFixtureLabelOverridesConfigKey;
  });
  WriteFixtureLabelOverrides(config, overrides);
}

SelectionState BuildSelection(const ConfigManager &config) {
  return config.CaptureSceneSelection();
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

struct PastePlacement {
  std::size_t epoch;
  SelectionState selection;
  std::size_t previewSelectionRevision = 0;
  std::vector<scene_grouping::SceneTransformTarget> nodes;

  bool Current(const ConfigManager &config) const { return epoch == config.GetSceneEpoch(); }

  bool Remove(MvrScene &scene, std::unordered_map<std::string, std::string> &labels) const {
    bool labelsChanged = false;
    for (const auto &node : nodes) {
      continuous_placement::EraseElement(scene, PlacementTypeForNode(node.type), node.uuid);
      if (node.type == MvrNodeType::Fixture)
        labelsChanged |= labels.erase(node.uuid) != 0;
    }
    return labelsChanged;
  }

  SelectionState PriorSelection(const ConfigManager &config) const {
    return config.GetSelectionRevision() == previewSelectionRevision
        ? selection : config.CaptureSceneSelection();
  }

  void RecordUndo(ConfigManager &config, const std::string &description) const {
    auto authored = config.GetScene();
    auto labels = ReadFixtureLabelOverrides(config);
    const auto removedLabels = Remove(authored, labels);
    auto prior = PriorSelection(config);
    prior.Prune(authored);
    config.PushUndoSnapshot(authored, prior, removedLabels ? EncodeFixtureLabelOverrides(labels)
        : config.GetValue(project_identity::kFixtureLabelOverridesConfigKey), description);
  }

  void Cancel(ConfigManager &config) const {
    if (!Current(config))
      return;
    auto prior = PriorSelection(config);
    auto labels = ReadFixtureLabelOverrides(config);
    if (Remove(config.GetScene(), labels))
      WritePreviewLabels(config, labels);
    config.InvalidateScenePreviewRenderData();
    config.RestoreSceneSelection(std::move(prior));
  }
};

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
  if (!guiConfigServices->LegacyConfigManager().GetSelectedDimensions().empty()) {
    CopyNativeDimensions();
    return;
  }
  if (CopySceneSelection() && consolePanel)
    consolePanel->AppendMessage("Copied selected scene elements");
}

bool MainWindow::CopySceneSelection() {
  const auto &config = guiConfigServices->LegacyConfigManager();
  if (!sceneClipboard.Capture(config.GetScene(), BuildSelection(config), sceneClipboardEpoch,
                              ReadFixtureLabelOverrides(config))) return false;
  dimensionClipboard.reset();
  return true;
}

bool MainWindow::IsScenePlacementActive() const {
  return (viewport2DPanel && viewport2DPanel->IsContinuousPlacementActive()) ||
         (viewportPanel && viewportPanel->IsContinuousPlacementActive());
}

void MainWindow::DuplicateSceneSelection(bool in3D) {
  if (!guiConfigServices->LegacyConfigManager().GetSelectedDimensions().empty()) {
    if (!IsScenePlacementActive() && CopyNativeDimensions()) PasteNativeDimensions();
    return;
  }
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
  const auto dimensions = config.GetSelectedDimensions();
  if (!dimensions.empty()) {
    const auto previous = dimensionClipboard;
    if (CopyNativeDimensions() && !::dimensions::DeleteProject(config, dimensions))
      dimensionClipboard = previous;
    return;
  }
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
  if (IsScenePlacementActive()) return;
  if (dimensionClipboard) {
    PasteNativeDimensions();
    return;
  }
  PasteSceneClipboard();
}

bool MainWindow::CopyNativeDimensions() {
  auto &config = guiConfigServices->LegacyConfigManager();
  if (!config.GetOrderedSelection().empty()) return false;
  const auto ids = config.GetSelectedDimensions();
  const auto source = dimensions::Read(config.GetValue(dimensions::kProjectKey));
  dimensions::Document payload;
  for (const auto &record : source.records) {
    if (std::ranges::find(ids, record.id) == ids.end()) continue;
    payload.records.push_back(record);
    if (const auto extra = source.recordExtensions.find(record.id); extra != source.recordExtensions.end())
      payload.recordExtensions.emplace(extra->first, extra->second);
  }
  if (payload.records.empty()) return false;
  dimensionClipboard = dimensions::Write(payload);
  return true;
}

bool MainWindow::PasteNativeDimensions() {
  auto &config = guiConfigServices->LegacyConfigManager();
  const auto expected = config.GetValue(dimensions::kProjectKey);
  auto destination = dimensions::Read(expected);
  auto payload = dimensions::Read(dimensionClipboard);
  if (!destination.supported || payload.records.empty() ||
      destination.records.size() + payload.records.size() > dimensions::kMaxDimensions) return false;
  std::vector<std::string> selected;
  for (auto &record : payload.records) {
    record.layerUuid = dimensions::EffectiveLayer(config.GetScene(), record);
    if (!dimensions::Editable(config, record)) return false;
    const auto originalId = record.id;
    record.id = GenerateUuid();
    if (const auto extra = payload.recordExtensions.find(originalId); extra != payload.recordExtensions.end())
      destination.recordExtensions.emplace(record.id, extra->second);
    selected.push_back(record.id);
    destination.records.push_back(std::move(record));
  }
  if (!config.CommitDimensionMutation(expected, dimensions::Write(destination), "Paste dimensions")) return false;
  if (!config.GetOrderedSelection().empty()) RefreshAfterToolSelectionUpdate({});
  config.SetSelectedDimensions(std::move(selected));
  return true;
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
  config.CancelScenePreview();
  auto overrides = ReadFixtureLabelOverrides(config);
  auto placement = std::make_shared<PastePlacement>(PastePlacement{
      config.GetSceneEpoch(), BuildSelection(config)});
  const auto clipboard = sceneClipboard;
  const auto clipboardEpoch = sceneClipboardEpoch;
  const auto result = clipboard.Paste(config.GetScene(), clipboardEpoch, &overrides);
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
  for (const auto &node : result.nodes)
    placement->nodes.push_back({node.type, node.uuid});
  WritePreviewLabels(config, overrides);
  config.InvalidateScenePreviewRenderData();
  config.SetSceneSelection({fixtures, trusses, supports, objects}, placement->nodes);
  placement->previewSelectionRevision = config.GetSelectionRevision();
  if (result.nodes.size() == 1) {
    const ContinuousPlacementType type =
        PlacementTypeForNode(result.nodes.front().type);
    const std::string provisionalUuid = result.nodes.front().uuid;
    const MvrNodeType nodeType = result.nodes.front().type;
    auto confirm = [this, placement, clipboard, clipboardEpoch, nodeType](
                       const std::string &uuid, const std::function<void()> &finalize) -> std::string {
      auto &active = guiConfigServices->LegacyConfigManager();
      if (!placement->Current(active))
        return {};
      placement->RecordUndo(active, "paste scene element");
      finalize();
      SelectConfirmedNode(active, nodeType, uuid);
      placement->selection = active.CaptureSceneSelection();
      placement->previewSelectionRevision = active.GetSelectionRevision();
      placement->nodes.clear();
      if (!PasteDestinationsEditable(active, clipboard.GetPayload()))
        return {};
      auto labels = ReadFixtureLabelOverrides(active);
      const auto next = clipboard.Paste(active.GetScene(), clipboardEpoch, &labels);
      if (!next.changed || next.nodes.size() != 1)
        return {};
      placement->nodes.push_back({next.nodes.front().type, next.nodes.front().uuid});
      WritePreviewLabels(active, labels);
      active.InvalidateScenePreviewRenderData();
      return next.nodes.front().uuid;
    };
    auto cancel = [this, placement](const std::string &) {
      placement->Cancel(guiConfigServices->LegacyConfigManager());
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
      else {
        placement->RecordUndo(config, "paste scene element");
        RefreshAfterSceneChange();
      }
    }
  } else {
    scene_grouping::ObjectSelection batch{fixtures, trusses, supports, objects};
    auto confirm = [this, placement]() {
      auto &active = guiConfigServices->LegacyConfigManager();
      if (placement->Current(active)) {
        placement->RecordUndo(active, "paste scene elements");
        RefreshAfterSceneChange();
      }
    };
    auto cancel = [this, placement]() {
      placement->Cancel(guiConfigServices->LegacyConfigManager());
      RefreshAfterSceneChange(true, true, false);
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
      else
        confirm();
    }
  }
  if (IsScenePlacementActive()) {
    RefreshAfterSceneChange(true, true, false);
    if (fixturePanel) fixturePanel->SelectByUuid(fixtures, false);
    if (trussPanel) trussPanel->SelectByUuid(trusses, false);
    if (supportPanel) supportPanel->SelectByUuid(supports, false);
    if (sceneObjPanel) sceneObjPanel->SelectByUuid(objects, false);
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
