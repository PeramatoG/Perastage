// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_actions.h"

#include "configmanager.h"
#include "hang_position_dialog.h"
#include "layer_identity.h"
#include "outline_icon.h"
#include "query/scene_query.h"

#include <algorithm>
#include <set>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

namespace gui::organization {
void AddSceneVisibilityActions(wxMenu &menu, ConfigManager &config) {
  namespace access = perastage::scene_access;
  menu.AppendSeparator();
  const auto epoch = config.GetSceneEpoch();
  const auto add = [&](access::Action action, const wxString &label,
                       const wxString &help) {
    const auto id = menu.Append(wxID_ANY, label, help)->GetId();
    menu.Bind(wxEVT_MENU, [&config, epoch, action](wxCommandEvent &) {
      if (config.GetSceneEpoch() == epoch)
        config.SetSceneAccess(access::EntireScene{}, action);
    }, id);
  };
  add(access::Action::Show, _("Show entire scene"),
      _("Clear Navigator visibility filters and the Summary fixture type filter"));
  add(access::Action::Hide, _("Hide entire scene"), _("Hide every layer"));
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
    list->SetItem(row, 1, KindLabel(object.kind));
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
