// This file is part of Perastage. License: GPL-3.0-or-later.
#include "hang_position_dialog.h"

#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "hoist_load_recalculation_prompt.h"
#include "mainwindow.h"
#include "project_mutation_host.h"

#include <algorithm>
#include <memory>
#include <wx/choicdlg.h>
#include <wx/msgdlg.h>
#include <wx/textdlg.h>

namespace gui::organization {
namespace {
using namespace domain;
using perastage::query::PropertyStatus;
using perastage::query::ReferenceValue;
using perastage::scene_identity::ObjectKind;

wxString ErrorText(Status status) {
  switch (status) {
  case Status::InvalidName: return _("Enter a valid, non-empty name. Hang Position names must be unique when added or renamed.");
  case Status::InvalidTarget: return _("The selection or definition is no longer available.");
  case Status::Referenced: return _("The definition is still in use. Reassign or clear its members first.");
  case Status::Retained: return _("This edit would affect retained MVR content that cannot be edited here.");
  case Status::Unsupported: return _("The operation is unavailable for one or more selected objects.");
  case Status::Hierarchy: return _("The edit requires a valid hierarchy and compatible parent groups.");
  case Status::DifferentLayer: return _("Grouping cannot move objects between layers.");
  case Status::Changed:
  case Status::Unchanged: return {};
  }
  return {};
}

wxString NoAssignment(OrganizationKind kind) {
  return kind == OrganizationKind::Class ? _("Unclassified") : _("Unassigned");
}

HoistLoadRecalculationPrompt::PositionKeys PositionKeysFor(
    const MvrScene &scene, std::span<const ObjectReference> targets) {
  HoistLoadRecalculationPrompt::PositionKeys keys;
  const PositionIndex positions(scene);
  for (const auto &target : targets) {
    auto add = [&](const auto &objects) {
      if (const auto found = objects.find(target.uuid); found != objects.end())
        keys.insert(positions.For(found->second));
    };
    switch (target.kind) {
    case ObjectKind::Fixture: add(scene.fixtures); break;
    case ObjectKind::Truss: add(scene.trusses); break;
    case ObjectKind::Support: add(scene.supports); break;
    case ObjectKind::SceneObject:
    case ObjectKind::Group: break;
    }
  }
  return keys;
}
} // namespace

wxString DefinitionLabel(const Definition &definition) {
  const wxString id = wxString::FromUTF8(definition.disambiguator.empty()
      ? ShortUuid(definition.reference.uuid) : definition.disambiguator);
  const wxString name = wxString::FromUTF8(definition.name.value_or(""));
  switch (definition.membership) {
  case Membership::Unassigned: return NoAssignment(definition.reference.kind);
  case Membership::Missing: return wxString::Format(_("Missing reference [%s]"), id);
  case Membership::Legacy: return wxString::Format(_("Legacy position: %s"), name);
  case Membership::Ambiguous: return wxString::Format(_("Ambiguous position: %s"), name);
  case Membership::Definition:
    if (name.empty())
      return wxString::Format(_("Unnamed [%s]"), id);
    if (definition.duplicateName)
      return wxString::Format("[%s] %s", id, name);
    return name;
  }
  return name;
}

wxString PositionLabel(const PositionIndex &positions, const PositionKey &key) {
  const auto display = wxString::FromUTF8(positions.Label(key));
  switch (key.state) {
  case PositionState::Unassigned: return _("Unassigned");
  case PositionState::AmbiguousLabel: return wxString::Format(_("Ambiguous position: %s"), display);
  case PositionState::MissingReference: return wxString::Format(_("Missing reference [%s]"), display);
  case PositionState::LegacyLabel: return wxString::Format(_("Legacy position: %s"), display);
  case PositionState::Resolved: return display;
  }
  return display;
}

wxString ReferenceLabel(const MvrScene &scene, const OrganizationReference &reference) {
  if (reference.uuid.empty())
    return {};
  if (reference.kind == OrganizationKind::Class) {
    if (const auto found = scene.classes.find(reference.uuid); found != scene.classes.end()) {
      if (found->second.name && !found->second.name->empty())
        return wxString::FromUTF8(*found->second.name);
      return DefinitionLabel({reference, found->second.name});
    }
  } else if (const auto found = scene.groupObjects.find(reference.uuid); found != scene.groupObjects.end()) {
    return DefinitionLabel({reference, found->second.name});
  }
  return DefinitionLabel({reference, {}, Membership::Missing});
}

wxString ReferenceDetails(const MvrScene &scene, const ObjectReference &object,
                          std::string_view property) {
  const auto value = perastage::query::ReadProperty(scene, object, property);
  const auto *reference = std::get_if<ReferenceValue>(&value.value);
  if (!reference)
    return {};
  const auto &ref = reference->reference;
  const auto uuid = wxString::FromUTF8(ref.uuid);
  if (ref.kind != OrganizationKind::Group)
    return uuid;
  std::vector<wxString> path;
  std::unordered_set<std::string> seen;
  for (auto node = scene.groupObjects.find(ref.uuid);
       node != scene.groupObjects.end() && seen.insert(node->first).second;
       node = scene.groupObjects.find(node->second.parentGroupUuid)) {
    path.push_back(ReferenceLabel(scene, {ref.kind, node->first}));
  }
  wxString result;
  for (auto it = path.rbegin(); it != path.rend(); ++it) {
    if (!result.empty())
      result += " / ";
    result += *it;
  }
  return wxString::Format("%s\n%s", result, uuid);
}

EditResult Edit(wxWindow *parent, ConfigManager &config, const wxString &description,
                const Operation &operation, const std::function<void()> &afterSnapshot) {
  auto selected = scene_grouping::ObjectSelection{
      config.GetSelectedFixtures(), config.GetSelectedTrusses(), config.GetSelectedSupports(),
      config.GetSelectedSceneObjects(), config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config, afterSnapshot);
  perastage::command::ExecutionContext context{config.GetScene(), selected, host};
  std::unique_ptr<perastage::command::MutationTransaction> transaction;
  const auto result = operation(context.scene, [&] {
    transaction = std::make_unique<perastage::command::MutationTransaction>(context);
  });
  if (result.status == Status::Changed && transaction) {
    transaction->Commit({true, false}, std::string(description.ToUTF8()));
  } else {
    if (transaction)
      transaction->Rollback();
    if (const auto message = ErrorText(result.status); !message.empty())
      wxMessageBox(message, _("Scene Navigator"), wxOK | wxICON_INFORMATION, parent);
  }
  return result;
}

EditResult Assign(wxWindow *parent, ConfigManager &config,
                  const OrganizationReference &reference,
                  std::span<const ObjectReference> targets) {
  const auto &access = config.GetSceneAccessIndex();
  if (config.GetSceneAccessFlags().locked.contains(reference) ||
      access.Validate(targets, reference.kind == OrganizationKind::Class, false)) {
    wxMessageBox(_("The selection contains protected scene elements."),
                 _("Scene Navigator"), wxOK | wxICON_INFORMATION, parent);
    return {Status::InvalidTarget};
  }
  const bool hangPosition = reference.kind == OrganizationKind::Position;
  auto affected = hangPosition ? PositionKeysFor(config.GetScene(), targets)
                              : HoistLoadRecalculationPrompt::PositionKeys{};
  const auto result = Edit(parent, config,
      hangPosition ? _("Assign hang position") : _("Assign class"),
      [&](MvrScene &scene, const BeforeChange &before) {
        return domain::Assign(scene, reference, targets, before);
      });
  if (result.status == Status::Changed && hangPosition) {
    affected.merge(PositionKeysFor(config.GetScene(), targets));
    HoistLoadRecalculationPrompt::PromptAndApply(config, parent, affected, false);
  }
  if (result.status == Status::Changed)
    if (auto *main = MainWindow::Instance())
      main->RefreshAfterPublishedSceneUpdate(false);
  return result;
}

void EditTableAssignment(wxWindow *parent, ConfigManager &config,
                         OrganizationKind kind, ObjectKind objectKind,
                         const std::vector<std::string> &selectedUuids,
                         const std::string &activeUuid,
                         const std::function<bool()> &tableIsCurrent) {
  const auto epoch = config.GetSceneEpoch();
  const auto revision = config.GetRenderRevision();
  std::vector<ObjectReference> targets;
  targets.reserve(selectedUuids.size());
  if (std::ranges::find(selectedUuids, activeUuid) == selectedUuids.end())
    targets.push_back({objectKind, activeUuid});
  else
    for (const auto &uuid : selectedUuids)
      targets.push_back({objectKind, uuid});

  const bool hangPosition = kind == OrganizationKind::Position;
  const auto &scene = config.GetScene();
  auto membership = BuildMembership(scene);
  auto &definitions = hangPosition ? membership.positions : membership.classes;
  std::erase_if(definitions, [](const auto &row) { return row.membership != Membership::Definition; });
  std::ranges::sort(definitions, {}, [](const auto &row) { return DefinitionLabel(row).Lower(); });

  const auto property = hangPosition ? "position.reference" : "class.reference";
  const auto current = perastage::query::ReadProperty(scene, ObjectReference{objectKind, activeUuid}, property);
  const auto *resolved = std::get_if<ReferenceValue>(&current.value);
  const bool sameAssignment = resolved && std::ranges::all_of(targets, [&](const auto &target) {
    const auto value = perastage::query::ReadProperty(scene, target, property);
    const auto *reference = std::get_if<ReferenceValue>(&value.value);
    return reference && reference->reference == resolved->reference;
  });
  wxArrayString choices;
  choices.Add(_("Keep Current Assignments"));
  choices.Add(hangPosition ? _("Unassigned") : _("No Class"));
  int selected = 0;
  for (const auto &row : definitions) {
    choices.Add(DefinitionLabel(row));
    if (sameAssignment && resolved->reference == row.reference)
      selected = static_cast<int>(choices.size() - 1);
  }
  if (hangPosition) {
    choices.Add(_("New Hang Position..."));
    choices.Add(_("Manage Hang Positions..."));
  }
  wxSingleChoiceDialog dialog(parent,
      hangPosition ? _("Choose a hang position") : _("Choose a class"),
      hangPosition ? _("Hang Position") : _("Class"), choices);
  dialog.SetSelection(selected);
  if (dialog.ShowModal() != wxID_OK || config.GetSceneEpoch() != epoch ||
      config.GetRenderRevision() != revision || !tableIsCurrent())
    return;
  const int choice = dialog.GetSelection();
  if (choice <= 0)
    return;
  if (static_cast<std::size_t>(choice) <= definitions.size() + 1) {
    Assign(parent, config,
           choice == 1 ? OrganizationReference{kind, {}} : definitions[choice - 2].reference,
           targets);
    return;
  }

  if (static_cast<std::size_t>(choice) == definitions.size() + 3) {
    if (auto *main = MainWindow::Instance())
      main->ShowHangPositions();
    return;
  }

  wxTextEntryDialog name(parent, _("Name"), _("New Hang Position"));
  if (name.ShowModal() != wxID_OK || config.GetSceneEpoch() != epoch ||
      config.GetRenderRevision() != revision || !tableIsCurrent())
    return;

  // Commit creation and assignment after validating every owner.
  auto affected = PositionKeysFor(scene, targets);
  const auto result = Edit(parent, config, _("Create and assign hang position"),
      [&](MvrScene &mutableScene, const BeforeChange &before) {
        return CreateAndAssign(mutableScene, kind, std::string(name.GetValue().Trim().Trim(false).ToUTF8()),
                               targets, before);
      });
  if (result.status == Status::Changed) {
    affected.merge(PositionKeysFor(config.GetScene(), targets));
    HoistLoadRecalculationPrompt::PromptAndApply(config, parent, affected, false);
    if (auto *main = MainWindow::Instance())
      main->RefreshAfterPublishedSceneUpdate(false);
  }
}

} // namespace gui::organization
