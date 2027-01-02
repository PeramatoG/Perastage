// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mainwindow.h"
#include "dimension_properties.h"

#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "fixture_patch_service.h"
#include "guiconfigservices.h"
#include "hang_position_dialog.h"
#include "object_properties_preferences.h"
#include "organization/scene_organization.h"
#include "organization/fixture_focus.h"
#include "position_selection.h"
#include "project_mutation_host.h"
#include "properties/scene_property_edits.h"
#include "scene_properties_provider.h"
#include "patch/break_properties.h"
#include "scene_focus_properties.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include "scene_properties_value_edits.h"
#include "viewport_scene_editing.h"
#include "video_device_dialog.h"

#include <algorithm>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace {
using namespace perastage;
using namespace object_properties_preferences;
constexpr auto kPane = "ObjectProperties";

struct Stamp {
  std::size_t epoch, scene, selection, access, dimensions;
  gui::sceneproperties::DisplayUnits units;
  bool operator==(const Stamp &) const = default;
};

Stamp CurrentStamp(const ConfigManager &config) {
  return {config.GetSceneEpoch(), config.GetRenderRevision(), config.GetSelectionRevision(),
          config.GetSceneAccessRevision(), config.GetSelectedDimensions().empty() ? 0 : config.CaptureDirtyState().revision,
          {Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system")),
           Units::ParseWeightUnitSystem(config.GetValue("ui_weight_unit_system"))}};
}

std::vector<scene_identity::ObjectReference> Selection(ConfigManager &config) {
  using scene_identity::ObjectKind;
  std::vector<scene_identity::ObjectReference> result;
  for (const auto &selected : config.GetOrderedSelection()) {
    switch (selected.type) {
    case MvrNodeType::Fixture: result.push_back({ObjectKind::Fixture, selected.uuid}); break;
    case MvrNodeType::Truss: result.push_back({ObjectKind::Truss, selected.uuid}); break;
    case MvrNodeType::Support: result.push_back({ObjectKind::Support, selected.uuid}); break;
    case MvrNodeType::SceneObject: result.push_back({ObjectKind::SceneObject, selected.uuid}); break;
    case MvrNodeType::GroupObject: result.push_back({ObjectKind::Group, selected.uuid}); break;
    }
  }
  return result;
}

struct PanelState {
  gui::patching::BreakProperties breaks;
  std::optional<Stamp> stamp;
  object_properties::Projection projection;
  std::vector<std::string> dimensions;
  gui::properties::Sheet sheet;
  std::unordered_map<std::string, bool> collapsed;
};

std::unordered_map<std::string, bool> ReadCollapse(ConfigManager &config) {
  std::unordered_map<std::string, bool> collapsed;
  std::istringstream input(config.GetValue(kCollapsed).value_or(""));
  std::string key;
  bool state;
  while (input >> key >> state) collapsed[key] = state;
  return collapsed;
}

bool ApplyDirect(ConfigManager &config, std::span<const scene_identity::ObjectReference> targets,
                 std::span<const query::PropertyEdit> edits) {
  auto selected = organization::MakeSelection(targets);
  GuiProjectMutationHost host(config);
  command::ExecutionContext context{config.GetScene(), selected, host};
  std::unique_ptr<command::MutationTransaction> transaction;
  const auto result = query::ApplyPropertyEdits(context.scene, edits,
      std::cref(config.GetSceneAccessIndex()), [&] {
        transaction = std::make_unique<command::MutationTransaction>(context);
      });
  if (result.status != query::PropertyStatus::Value) return false;
  if (transaction) {
    transaction->Commit({true, false}, "edit object properties");
    if (auto *main = MainWindow::Instance()) main->RefreshAfterPublishedSceneUpdate(result.worldTransformChanged);
  }
  return true;
}
} // namespace

void MainWindow::CreateObjectProperties() {
  auto &config = guiConfigServices->LegacyConfigManager();
  const auto state = std::make_shared<PanelState>();
  state->collapsed = ReadCollapse(config);
  const auto isCurrent = [this, state, &config] {
    return objectPropertiesSceneWorkspace_ && auiManager->GetPane(kPane).IsShown() &&
           state->stamp && *state->stamp == CurrentStamp(config);
  };
  auto read = [this, state, &config] {
    if (!objectPropertiesSceneWorkspace_ || !auiManager->GetPane(kPane).IsShown()) return state->sheet;
    const auto stamp = CurrentStamp(config);
    if (state->stamp == stamp) return state->sheet;
    const auto selected = Selection(config);
    const auto native = config.GetSelectedDimensions();
    if (!native.empty()) {
      auto sheet = selected.empty() ? gui::dimension_properties::Read(config, native)
                                   : gui::properties::Sheet{0, _("Mixed selection")};
      sheet.generation = state->sheet.generation + static_cast<std::size_t>(
          !state->stamp || state->stamp->epoch != stamp.epoch || state->dimensions != native);
      state->dimensions = native;
      state->projection = {};
      state->stamp = stamp;
      state->sheet = std::move(sheet);
      return state->sheet;
    }
    const bool leftDimensions = !state->dimensions.empty();
    state->dimensions.clear();
    auto projection = object_properties::Inspect(config.GetScene(), selected,
        config.GetSceneAccessIndex(), gui::sceneproperties::CachedFootprints(config.GetScene()));
    auto sheet = gui::sceneproperties::Build(config.GetScene(), projection, config.GetSceneAccessFlags(), stamp.units);
    if (selected.size() == 1 && selected.front().kind == scene_identity::ObjectKind::Fixture) {
      const auto fixture = config.GetScene().fixtures.find(selected.front().uuid);
      if (fixture != config.GetScene().fixtures.end() && !fixture->second.focus.empty()) {
        const auto *pose = viewport2DPanel && viewport2DPanel->IsShownOnScreen()
            ? viewport2DPanel->InspectFixturePose(fixture->second)
            : viewportPanel ? viewportPanel->InspectFixturePose(fixture->second) : nullptr;
        if (pose) gui::sceneproperties::AppendFocusPose(sheet, *pose, fixture->second.focus);
      }
    }
    state->breaks.Update(config.GetScene(), projection, sheet);
    const bool identityChanged = leftDimensions || !state->stamp || state->stamp->epoch != stamp.epoch ||
                                 state->projection.selection != projection.selection;
    sheet.generation = state->sheet.generation + static_cast<std::size_t>(identityChanged);
    for (auto &section : sheet.sections)
      if (auto it = state->collapsed.find(section.key); it != state->collapsed.end()) section.collapsed = it->second;
    state->stamp = stamp;
    state->projection = std::move(projection);
    state->sheet = std::move(sheet);
    return state->sheet;
  };
  auto commit = [this, state, isCurrent, &config](int id, const gui::properties::Value &value) {
    if (!isCurrent()) return false;
    if (!state->dimensions.empty()) {
      if (!config.GetOrderedSelection().empty()) return false;
      return gui::dimension_properties::Apply(config, state->dimensions, id, value);
    }
    if (id == gui::patching::kBreakSelector) {
      if (!state->breaks.Select(value)) return false;
      state->stamp.reset();
      return true;
    }
    const auto &targets = state->projection.selection;
    if (targets.empty() || config.GetSceneAccessIndex().Validate(targets, false, false)) return false;
    if (id <= gui::sceneproperties::kScreenWidth && id >= gui::sceneproperties::kScreenThickness &&
        targets.size() == 1) {
      const auto *number = std::get_if<double>(&value);
      if (!number || !gui::sceneproperties::EditScreenSize(config, targets.front(),
            gui::sceneproperties::kScreenWidth - id, *number, state->stamp->units, isCurrent))
        return false;
      RefreshAfterPublishedSceneUpdate(true);
      return true;
    }
    if (id == gui::sceneproperties::kEditVideoSources && targets.size() == 1) {
      gui::InspectOrEditVideoDevice(*this, config, targets.front().uuid);
      return true;
    }
    const auto registry = query::Properties();
    if (id < 0 || static_cast<std::size_t>(id) >= registry.size()) return false;
    const auto *descriptor = &registry[static_cast<std::size_t>(id)];
    const auto field = std::ranges::find(state->projection.fields, descriptor,
                                         &object_properties::Field::descriptor);
    if (field == state->projection.fields.end()) return false;
    if (state->breaks.Visible() && (descriptor->id == "dmx.universe" || descriptor->id == "dmx.channel")) {
      config.CancelScenePreview();
      if (!isCurrent() || !state->breaks.Apply(config, state->projection, descriptor->id == "dmx.universe", value))
        return false;
      RefreshAfterPublishedSceneUpdate(false);
      return true;
    }
    if (targets.size() == 1 && targets.front().kind == scene_identity::ObjectKind::Fixture) {
      const auto &uuid = targets.front().uuid;
      if (descriptor->id == "dmx.mode") {
        const auto *mode = std::get_if<gui::properties::ReferenceSelection>(&value);
        if (!mode) return false;
        config.CancelScenePreview();
        if (!isCurrent()) return false;
        const auto revision = config.GetRenderRevision();
        if (!gui::viewport::ApplyFixtureMode(config, uuid, mode->id)) return false;
        if (revision != config.GetRenderRevision()) RefreshAfterPublishedSceneUpdate(true);
        return true;
      }
      if (descriptor->id == "dmx.universe" || descriptor->id == "dmx.channel") {
        const auto *step = std::get_if<gui::properties::NumberStep>(&value);
        const auto *text = std::get_if<wxString>(&value);
        long proposed = step ? step->direction : 0;
        if (!step && (!text || !text->ToLong(&proposed))) return false;
        if (proposed < std::numeric_limits<int>::min() || proposed > std::numeric_limits<int>::max()) return false;
        config.CancelScenePreview();
        if (!isCurrent()) return false;
        const auto &fixture = config.GetScene().fixtures.at(uuid);
        const auto address = patch::EditPrimaryPatchComponent(fixture, descriptor->id == "dmx.universe",
                                                             static_cast<int>(proposed), step != nullptr);
        if (!address) return false;
        std::string error;
        if (gui::viewport::ApplyFixturePatch(config, uuid, fixture.fixtureId, *address, error)) {
          RefreshAfterPublishedSceneUpdate(false);
          return true;
        }
        return error.empty();
      }
    }
    if (!field->editable) return false;
    if (targets.size() == 1) {
      const auto revision = config.GetRenderRevision();
      if (const auto result = gui::sceneproperties::EditObjectValue(
              *this, config, targets.front(), *field, value, state->stamp->units, isCurrent)) {
        if (*result && config.GetRenderRevision() != revision) RefreshAfterPublishedSceneUpdate(true);
        return *result;
      }
    }
    if (const auto *reference = std::get_if<gui::properties::ReferenceSelection>(&value)) {
      if (descriptor->id == "fixture.focus.reference") {
        config.CancelScenePreview();
        if (!isCurrent()) return false;
        auto selection = organization::MakeSelection(targets);
        GuiProjectMutationHost host(config);
        command::ExecutionContext context{config.GetScene(), selection, host};
        std::unique_ptr<command::MutationTransaction> transaction;
        if (!organization::SetFixtureFocus(context.scene, config.GetSceneAccessIndex(), targets,
              reference->id, [&] { transaction = std::make_unique<command::MutationTransaction>(context); }))
          return false;
        if (transaction) {
          transaction->Commit({true, false}, "edit fixture focus");
          RefreshAfterPublishedSceneUpdate(false);
        }
        return true;
      }
      if (!descriptor->referenceKind || (descriptor->id != "class.reference" && descriptor->id != "position.reference")) return false;
      config.CancelScenePreview();
      if (!isCurrent()) return false;
      const auto result = gui::organization::Assign(this, config, {*descriptor->referenceKind, reference->id}, targets);
      return result.status == organization::Status::Changed || result.status == organization::Status::Unchanged;
    }
    if (const auto *step = std::get_if<gui::properties::NumberStep>(&value)) {
      if (step->direction != 1 && step->direction != -1) return false;
      config.CancelScenePreview();
      if (!isCurrent()) return false;
      const auto units = state->stamp->units.distance;
      const double increment = query::TranslationAxis(descriptor->id)
          ? Units::DistanceDisplayToMillimeters(position_selection::CoordinateStep(units), units)
          : 1.0;
      const auto edits = object_properties::StepTransform(config.GetScene(), targets, *descriptor,
                                                         step->direction * increment);
      return !edits.empty() && ApplyDirect(config, targets, edits);
    }
    const auto *text = std::get_if<wxString>(&value);
    if (!text) return false;
    const auto typed = gui::sceneproperties::ParseEdit(*field, *text, state->stamp->units);
    if (!typed) return false;
    config.CancelScenePreview();
    if (!isCurrent()) return false;
    std::vector<query::PropertyEdit> edits;
    edits.reserve(targets.size());
    for (const auto &target : targets) edits.push_back({target, descriptor->id, *typed});
    return ApplyDirect(config, targets, edits);
  };
  auto collapse = [state, &config](const std::string &key, bool collapsed) {
    state->collapsed[key] = collapsed;
    for (auto &section : state->sheet.sections)
      if (section.key == key) section.collapsed = collapsed;
    std::ostringstream settings;
    for (const auto &[id, value] : state->collapsed) settings << id << ' ' << value << ' ';
    config.SetValue(kCollapsed, settings.str());
  };
  objectPropertiesPanel_ = new gui::properties::Panel(this, std::move(read), std::move(commit), std::move(collapse));
  auiManager->AddPane(objectPropertiesPanel_, wxAuiPaneInfo().Name(kPane).Caption(_("Object Properties"))
      .Right().Layer(1).Row(0).Position(3).BestSize(FromDIP(wxSize(310, 420)))
      .MinSize(FromDIP(wxSize(218, 145))).CloseButton(true).Resizable(true).Floatable(true).Hide());
  objectPropertiesSubscription_ = config.SubscribeChanges([this](ConfigManager::Change change) {
    if (change == ConfigManager::Change::Scene || change == ConfigManager::Change::Selection ||
        change == ConfigManager::Change::Dimensions || change == ConfigManager::Change::SceneAccess || change == ConfigManager::Change::Preferences)
      RefreshObjectProperties();
  });
}

void MainWindow::RefreshObjectProperties() {
  if (objectPropertiesSceneWorkspace_ && objectPropertiesPanel_ && auiManager->GetPane(kPane).IsShown())
    objectPropertiesPanel_->RequestRefresh();
}

void MainWindow::SaveObjectPropertiesPane() {
  if (!objectPropertiesSceneWorkspace_ || !objectPropertiesPanel_) return;
  guiConfigServices->Preferences().SetValue(kPaneLayout,
      auiManager->SavePaneInfo(auiManager->GetPane(kPane)).utf8_string());
}

void MainWindow::SetObjectPropertiesWorkspace(bool sceneWorkspace) {
  objectPropertiesSceneWorkspace_ = sceneWorkspace;
  auto &pane = auiManager->GetPane(kPane);
  if (!pane.IsOk()) return;
  auto &preferences = guiConfigServices->Preferences();
  if (sceneWorkspace) {
    if (const auto layout = preferences.GetValue(kPaneLayout)) {
      auiManager->LoadPaneInfo(wxString::FromUTF8(*layout), pane);
      pane.Name(kPane).Caption(_("Object Properties"));
    }
  }
  pane.Show(sceneWorkspace && preferences.GetValue(kVisible).value_or("0") == "1");
  RefreshObjectProperties();
}

void MainWindow::SaveObjectPropertiesVisibility(bool visible) {
  guiConfigServices->Preferences().SetValue(kVisible, visible ? "1" : "0");
  SaveObjectPropertiesPane();
  guiConfigServices->LegacyConfigManager().SaveUserConfig();
}

void MainWindow::ShowSceneObjectProperties() {
  if (!objectPropertiesSceneWorkspace_ || !objectPropertiesPanel_) return;
  if (!auiManager->GetPane(kPane).IsShown()) {
    wxCommandEvent event;
    OnToggleObjectProperties(event);
  } else {
    RefreshObjectProperties();
  }
}

void MainWindow::OnToggleObjectProperties(wxCommandEvent &) {
  if (!objectPropertiesSceneWorkspace_) return;
  auto &pane = auiManager->GetPane(kPane);
  pane.Show(!pane.IsShown());
  auiManager->Update();
  SaveObjectPropertiesVisibility(pane.IsShown());
  UpdateViewMenuChecks();
  RefreshObjectProperties();
}
