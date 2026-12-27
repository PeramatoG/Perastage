// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_properties_value_edits.h"
#include "properties/screen_geometry.h"

#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "hoist_load_recalculation_prompt.h"
#include "organization/position_identity.h"
#include "organization/scene_organization.h"
#include "project_mutation_host.h"
#include "properties/object_property_values.h"
#include "riggingpanel.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <wx/msgdlg.h>

namespace gui::sceneproperties {
namespace {
using namespace perastage;
using namespace perastage::object_properties;

std::optional<int> IdentifierValue(const Field &field, const properties::Value &value) {
  constexpr auto maximum = std::numeric_limits<int>::max();
  if (const auto *step = std::get_if<properties::NumberStep>(&value)) {
    if (step->direction != 1 && step->direction != -1) return {};
    const auto *current = std::get_if<std::int64_t>(&field.value);
    if (!current && step->direction < 0) return {};
    const auto next = (current ? *current : 0) + step->direction;
    return static_cast<int>(std::clamp(next, std::int64_t{0}, std::int64_t{maximum}));
  }
  const auto *text = std::get_if<wxString>(&value);
  long integer;
  if (!text || !text->ToLong(&integer) || integer < 0 || integer > maximum) return {};
  return static_cast<int>(integer);
}

bool ConfirmFixtures(wxWindow &parent, std::size_t count) {
  if (count < 2) return true;
  const auto message = wxString::Format(wxPLURAL(
      "Apply this change to %zu matching fixture?",
      "Apply this change to all %zu matching fixtures?", count), count);
  return wxMessageBox(message, _("Object Properties"),
                      wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, &parent) == wxYES;
}
} // namespace

bool EditScreenSize(ConfigManager &config, perastage::scene_identity::ObjectReference target,
    int axis, double display, DisplayUnits units, const std::function<bool()> &contextCurrent) {
  if (axis < 0 || axis >= 3 || target.kind != scene_identity::ObjectKind::SceneObject) return false;
  config.CancelScenePreview();
  if (!contextCurrent() || config.GetSceneAccessIndex().Validate(std::span(&target, 1), false, false))
    return false;
  auto &scene = config.GetScene();
  auto found = scene.sceneObjects.find(target.uuid);
  if (found == scene.sceneObjects.end()) return false;
  auto sizes = screen::Measure(found->second);
  if (!sizes) return false;
  (*sizes)[axis] = Units::DistanceDisplayToMillimeters(display, units.distance) / 1000;
  auto resized = screen::Resize(found->second, *sizes);
  if (!resized) return false;
  auto selection = organization::MakeSelection(std::span(&target, 1));
  GuiProjectMutationHost host(config);
  command::ExecutionContext context{scene, selection, host};
  command::MutationTransaction transaction(context);
  found->second.geometries.front().localTransform = *resized;
  transaction.Commit({true, false}, "edit screen geometry");
  return true;
}

std::optional<bool> EditObjectValue(wxWindow &parent, ConfigManager &config,
    scene_identity::ObjectReference target, const Field &field, const properties::Value &value,
    DisplayUnits units, const std::function<bool()> &contextCurrent) {
  const auto id = field.descriptor->id;
  const bool fixtureId = id == "fixture.id";
  const bool identifier = fixtureId || id == "object.unit_number";
  const bool layer = id == "layer.reference";
  const auto attribute = target.kind == scene_identity::ObjectKind::Fixture
      ? GetFixtureAttribute(id) : std::nullopt;
  if (!identifier && !layer && !attribute) return {};
  if (!field.editable) return false;

  config.CancelScenePreview();
  if (!contextCurrent()) return false;
  auto &scene = config.GetScene();
  auto selection = organization::MakeSelection(std::span(&target, 1));
  GuiProjectMutationHost host(config);
  command::ExecutionContext context{scene, selection, host};
  std::unique_ptr<command::MutationTransaction> transaction;
  const auto beforeChange = [&] {
    transaction = std::make_unique<command::MutationTransaction>(context);
  };
  bool result;
  organization::PositionKeys weightPositions;
  if (identifier) {
    const auto next = IdentifierValue(field, value);
    if (!next) return false;
    const auto &access = config.GetSceneAccessIndex();
    result = fixtureId ? EditFixtureId(scene, access, target, *next, beforeChange)
                       : EditUnitNumber(scene, access, target, *next, beforeChange);
  } else if (layer) {
    const auto *next = std::get_if<properties::ReferenceSelection>(&value);
    if (!next) return false;
    if (const auto *current = std::get_if<query::ReferenceValue>(&field.value);
        current && current->reference.uuid == next->id) return true;
    if (query::ReadProperty(scene, target, "group.reference").status == query::PropertyStatus::Value &&
        wxMessageBox(_("Moving to another layer removes this object from its current group. Continue?"),
                     _("Object Properties"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, &parent) != wxYES)
      return false;
    if (!contextCurrent()) return false;
    result = MoveToLayer(scene, config.GetSceneAccessIndex(), config.GetSceneAccessFlags(),
                         target, next->id, beforeChange);
  } else {
    std::optional<query::PropertyValue> typed;
    if (const auto *color = std::get_if<wxColour>(&value); color && color->IsOk())
      typed = std::string(color->GetAsString(wxC2S_HTML_SYNTAX).ToUTF8());
    else if (const auto *text = std::get_if<wxString>(&value))
      typed = ParseEdit(field, *text, units);
    if (!typed) return false;
    const auto targets = FixtureAttributeTargets(scene, target, *attribute);
    if (config.GetSceneAccessIndex().Validate(targets, false, false) ||
        !ConfirmFixtures(parent, targets.size()) || !contextCurrent()) return false;
    if (*attribute == FixtureAttribute::Weight) {
      const auto *weight = std::get_if<double>(&*typed);
      if (!weight) return false;
      const organization::PositionIndex positions(scene);
      for (const auto &peer : targets) {
        const auto &fixture = scene.fixtures.at(peer.uuid);
        if (fixture.weightKg != static_cast<float>(*weight)) weightPositions.insert(positions.For(fixture));
      }
    }
    result = ApplyFixtureAttribute(scene, config.GetSceneAccessIndex(), targets, *attribute, *typed, beforeChange);
  }
  if (result && transaction) {
    transaction->Commit({true, false}, "edit object properties");
    if (!weightPositions.empty()) {
      if (HoistLoadRecalculationPrompt::PromptAndApply(config, &parent, weightPositions))
        config.NotifyChange(ConfigManager::Change::Scene);
      if (auto *rigging = RiggingPanel::Instance()) rigging->RefreshData();
    }
  }
  return result;
}
} // namespace gui::sceneproperties
