// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_actions.h"

#include "configmanager.h"
#include "hang_position_dialog.h"
#include "layer_identity.h"
#include "outline_icon.h"
#include "query/scene_query.h"
#include "scene_node_operations.h"

#include <algorithm>
#include <set>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

namespace gui::organization {
namespace access = perastage::scene_access;

void AddSceneAccessActions(wxMenu &menu, ConfigManager &config,
                           access::OrganizationKind kind,
                           const std::optional<access::OrganizationReference> &selected) {
  const auto epoch = config.GetSceneEpoch();
  const auto add = [&](access::ScopeSelection scope, access::Action action,
                       const wxString &label) {
    const auto id = menu.Append(wxID_ANY, label)->GetId();
    menu.Bind(wxEVT_MENU, [&config, epoch, scope = std::move(scope), action](wxCommandEvent &) {
      if (config.GetSceneEpoch() == epoch)
        config.SetSceneAccess(scope, action);
    }, id);
  };

  menu.AppendSeparator();
  if (selected && access::ScopeExists(config.GetScene(), *selected)) {
    const auto flags = config.GetSceneAccessFlags();
    const bool hidden = flags.hidden.contains(*selected);
    const bool locked = flags.locked.contains(*selected);
    add(*selected, hidden ? access::Action::Show : access::Action::Hide,
        hidden ? _("Show selected definition") : _("Hide selected definition"));
    add(*selected, locked ? access::Action::Unlock : access::Action::Lock,
        locked ? _("Unlock selected definition") : _("Lock selected definition"));
    menu.AppendSeparator();
  }
  switch (kind) {
  case access::OrganizationKind::Layer:
    add(kind, access::Action::Show, _("Show all layers"));
    add(kind, access::Action::Hide, _("Hide all layers"));
    add(kind, access::Action::Lock, _("Lock all layers"));
    add(kind, access::Action::Unlock, _("Unlock all layers"));
    break;
  case access::OrganizationKind::Class:
    add(kind, access::Action::Show, _("Show all classes"));
    add(kind, access::Action::Hide, _("Hide all classes"));
    add(kind, access::Action::Lock, _("Lock all classes"));
    add(kind, access::Action::Unlock, _("Unlock all classes"));
    break;
  case access::OrganizationKind::Group:
    add(kind, access::Action::Show, _("Show all groups"));
    add(kind, access::Action::Hide, _("Hide all groups"));
    add(kind, access::Action::Lock, _("Lock all groups"));
    add(kind, access::Action::Unlock, _("Unlock all groups"));
    break;
  case access::OrganizationKind::Position:
    add(kind, access::Action::Show, _("Show all positions"));
    add(kind, access::Action::Hide, _("Hide all positions"));
    add(kind, access::Action::Lock, _("Lock all positions"));
    add(kind, access::Action::Unlock, _("Unlock all positions"));
    break;
  }
  menu.AppendSeparator();
  add(access::EntireScene{}, access::Action::Show, _("Show entire scene"));
  add(access::EntireScene{}, access::Action::Hide, _("Hide entire scene"));
  add(access::EntireScene{}, access::Action::Lock, _("Lock entire scene"));
  add(access::EntireScene{}, access::Action::Unlock, _("Unlock entire scene"));
}

bool CheckRemovalEditable(wxWindow &owner, const ConfigManager &config,
                          std::span<const scene_grouping::SceneTransformTarget> targets) {
  const auto &index = config.GetSceneAccessIndex();
  if (!scene_node_operations::SurvivingFocusDependents(config.GetScene(), targets).empty()) {
    wxMessageBox(_("Use Focus Points to delete a point linked to fixtures."), _("Focus Points"),
                 wxOK | wxICON_INFORMATION, &owner);
    return false;
  }
  if (!index.ValidateTransform(targets, false) &&
      !index.ValidateNodes(scene_node_operations::RemovalAffectedTargets(config.GetScene(), targets),
                           false, false))
    return true;
  wxMessageBox(_("The selection contains protected scene elements."), _("Scene Navigator"),
               wxOK | wxICON_INFORMATION, &owner);
  return false;
}

bool CheckScopeEditable(wxWindow &owner, const ConfigManager &config,
                        const access::OrganizationReference &scope) {
  if (scope.uuid.empty() || !config.GetSceneAccessFlags().locked.contains(scope))
    return true;
  wxMessageBox(_("The selected definition is locked."), _("Scene Navigator"),
               wxOK | wxICON_INFORMATION, &owner);
  return false;
}

bool CheckTargetsEditable(wxWindow &owner, const ConfigManager &config,
                          std::span<const access::ObjectReference> targets,
                          bool includeDescendants) {
  if (!config.GetSceneAccessIndex().Validate(targets, includeDescendants, false))
    return true;
  wxMessageBox(_("The selection contains protected scene elements."), _("Scene Navigator"),
               wxOK | wxICON_INFORMATION, &owner);
  return false;
}

namespace {
using perastage::query::ObjectDescriptor;
using perastage::scene_identity::ObjectKind;

wxString KindLabel(ObjectKind kind) {
  switch (kind) {
  case ObjectKind::Fixture: return _("Fixture");
  case ObjectKind::Truss: return _("Truss");
  case ObjectKind::Support: return _("Support");
  case ObjectKind::SceneObject: return _("Object");
  case ObjectKind::Group: return _("Group object");
  }
  return {};
}

void ShowSummary(wxWindow &owner, const wxString &name,
                 const std::vector<ObjectDescriptor> &objects, std::size_t retained) {
  wxDialog dialog(&owner, wxID_ANY, _("Members"), wxDefaultPosition,
                  wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  auto *layout = new wxBoxSizer(wxVERTICAL);
  auto *title = new wxStaticText(&dialog, wxID_ANY, name);
  title->Wrap(dialog.FromDIP(530));
  layout->Add(title, 0, wxEXPAND | wxALL, dialog.FromDIP(10));
  layout->Add(new wxStaticText(&dialog, wxID_ANY,
                               wxString::Format(_("Members: %zu"), objects.size() + retained)),
              0, wxLEFT | wxRIGHT | wxBOTTOM, dialog.FromDIP(10));
  if (retained)
    layout->Add(new wxStaticText(&dialog, wxID_ANY,
                                 wxString::Format(_("Retained MVR references: %zu"), retained)),
                0, wxLEFT | wxRIGHT | wxBOTTOM, dialog.FromDIP(10));
  auto *list = new wxListCtrl(&dialog, wxID_ANY, wxDefaultPosition,
                             dialog.FromDIP(wxSize(550, 265)), wxLC_REPORT);
  list->InsertColumn(0, _("Name"), wxLIST_FORMAT_LEFT, dialog.FromDIP(190));
  list->InsertColumn(1, _("Type"), wxLIST_FORMAT_LEFT, dialog.FromDIP(90));
  list->InsertColumn(2, _("UUID"), wxLIST_FORMAT_LEFT, dialog.FromDIP(265));
  list->Freeze();
  for (const auto &object : objects) {
    const auto id = wxString::FromUTF8(object.uuid);
    const auto label = object.name.empty() ? wxString::Format(_("Unnamed [%s]"), id)
                                          : wxString::FromUTF8(object.name);
    const auto row = list->InsertItem(list->GetItemCount(), label);
    auto type = KindLabel(object.kind);
    if (object.standardType == "FocusPoint") type = _("Focus Point");
    if (object.standardType == "VideoScreen") type = _("Video Screen");
    if (object.standardType == "Projector") type = _("Projector");
    list->SetItem(row, 1, type);
    list->SetItem(row, 2, id);
  }
  list->Thaw();
  layout->Add(list, 1, wxEXPAND | wxLEFT | wxRIGHT, dialog.FromDIP(10));
  layout->Add(dialog.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dialog.FromDIP(10));
  dialog.SetSizerAndFit(layout);
  dialog.SetMinSize(dialog.FromDIP(wxSize(355, 240)));
  dialog.CentreOnParent();
  dialog.ShowModal();
}
} // namespace

ActionBar AddActionBar(wxWindow &owner, wxBoxSizer &layout,
                       const wxString &addLabel, const wxString &removeLabel,
                       std::function<void()> add, std::function<void()> rename,
                       std::function<void()> remove, std::function<void()> menu) {
  auto *row = new wxBoxSizer(wxHORIZONTAL);
  const auto button = [&](const wxString &label, const char *icon, const wxArtID &fallback,
                          std::function<void()> action) {
    auto *control = CreateOutlineAction(&owner, wxID_ANY, label, icon, fallback);
    row->Add(control, 0, wxRIGHT, owner.FromDIP(4));
    control->Bind(wxEVT_BUTTON, [action = std::move(action)](wxCommandEvent &) { action(); });
    return control;
  };
  ActionBar controls{button(addLabel, "file-plus", wxART_NEW, std::move(add)),
                     button(_("Rename"), "pencil", wxART_EDIT, std::move(rename)),
                     button(removeLabel, "trash-2", wxART_DELETE, std::move(remove)),
                     button(_("Actions"), "menu", wxART_LIST_VIEW, std::move(menu))};
  controls.rename->Disable();
  controls.remove->Disable();
  layout.Add(row, 0, wxALL, owner.FromDIP(4));
  return controls;
}

void ShowMembers(wxWindow &owner, const MvrScene &scene, const wxString &name,
                 std::span<const perastage::scene_identity::ObjectReference> members,
                 std::size_t retained) {
  std::set<std::pair<ObjectKind, std::string>> wanted;
  for (const auto &member : members)
    wanted.emplace(member.kind, member.uuid);
  auto objects = perastage::query::ListObjects(scene);
  std::erase_if(objects, [&](const auto &object) { return !wanted.contains({object.kind, object.uuid}); });
  ShowSummary(owner, name, objects, retained);
}

void ShowLayerMembers(wxWindow &owner, const MvrScene &scene, const std::string &uuid) {
  if (!scene.layers.contains(uuid))
    return;
  auto objects = perastage::query::ListObjects(scene);
  std::erase_if(objects, [&](const auto &object) { return object.layerUuid != uuid; });
  std::size_t retained = 0;
  for (const auto &source : scene.sourceStructures)
    if (source)
      retained += std::ranges::count_if(source->nodes, [&](const auto &node) {
        return !node.modeled && node.layerUuid == uuid;
      });
  ShowSummary(owner, wxString::FromUTF8(layerdomain::PresentationName(scene, uuid)), objects, retained);
}
} // namespace gui::organization
