// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_tabs.h"

#include "access_toggle_renderer.h"
#include "configmanager.h"
#include "mainwindow.h"
#include "query/scene_query.h"

#include <algorithm>
#include <wx/bmpbuttn.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>
#include <wx/textdlg.h>
#include <wx/wupdlock.h>

namespace gui::organization {
using namespace domain;
namespace {
using perastage::scene_identity::ObjectKind;

class GroupTreeData final : public wxTreeItemData {
public:
  explicit GroupTreeData(ObjectReference value) : reference(std::move(value)) {}
  ObjectReference reference;
};

wxString TypeLabel(ObjectKind kind) {
  switch (kind) {
  case ObjectKind::Fixture: return _("Fixture");
  case ObjectKind::Truss: return _("Truss");
  case ObjectKind::Support: return _("Support");
  case ObjectKind::SceneObject: return _("Object");
  case ObjectKind::Group: return _("Groups");
  }
  return {};
}
} // namespace

GroupTab::GroupTab(wxWindow *parent, MainWindow &owner, ConfigManager &config)
    : wxPanel(parent), owner_(owner), config_(config) {
  auto *layout = new wxBoxSizer(wxVERTICAL);
  search_ = new wxSearchCtrl(this, wxID_ANY);
  search_->SetDescriptiveText(_("Search"));
  search_->ShowCancelButton(true);
  layout->Add(search_, 0, wxEXPAND | wxALL, FromDIP(4));
  tree_ = new wxTreeCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                         wxTR_HIDE_ROOT | wxTR_HAS_BUTTONS | wxTR_FULL_ROW_HIGHLIGHT);
  layout->Add(tree_, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(4));
  details_ = new wxStaticText(this, wxID_ANY, {}, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  details_->SetMinSize(FromDIP(wxSize(1, -1)));
  auto *access = new wxBoxSizer(wxHORIZONTAL);
  visibility_ = CreateOutlineAction(this, wxID_ANY, _("Visible"), AccessIconName(false, true));
  editability_ = CreateOutlineAction(this, wxID_ANY, _("Editable"), AccessIconName(true, true));
  access->Add(visibility_, 0, wxRIGHT, FromDIP(4));
  access->Add(editability_, 0, wxRIGHT, FromDIP(4));
  access->Add(details_, 1, wxALIGN_CENTER_VERTICAL);
  layout->Add(access, 0, wxEXPAND | wxALL, FromDIP(4));
  visibility_->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { ToggleAccess(false); });
  editability_->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { ToggleAccess(true); });
  actions_ = AddActionBar(*this, *layout, _("Group Scene Selection"), _("Ungroup"),
      [this] { Run(Group); }, [this] { Run(Rename); }, [this] { Run(Ungroup); },
      [this] { ShowActions(true); });
  UpdateActions();
  SetSizer(layout);

  search_->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { Rebuild(); });
  search_->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent &) { search_->Clear(); });
  tree_->Bind(wxEVT_TREE_ITEM_MENU, [this](wxTreeEvent &event) {
    if (event.GetItem().IsOk())
      tree_->SelectItem(event.GetItem());
    ShowActions();
  });
  tree_->Bind(wxEVT_TREE_SEL_CHANGED, [this](wxTreeEvent &) {
    if (!rebuilding_) {
      selection_ = Selected();
      UpdateActions();
    }
  });
  tree_->Bind(wxEVT_TREE_ITEM_EXPANDED, [this](wxTreeEvent &event) {
    if (!rebuilding_)
      if (auto *data = dynamic_cast<GroupTreeData *>(tree_->GetItemData(event.GetItem())))
        expanded_.insert(data->reference.uuid);
  });
  tree_->Bind(wxEVT_TREE_ITEM_COLLAPSED, [this](wxTreeEvent &event) {
    if (!rebuilding_)
      if (auto *data = dynamic_cast<GroupTreeData *>(tree_->GetItemData(event.GetItem())))
        expanded_.erase(data->reference.uuid);
  });
}

void GroupTab::Reset() {
  selection_.reset();
  expanded_.clear();
  search_->ChangeValue({});
  objects_.clear();
  groups_.clear();
  orderedGroups_.clear();
  groupLabels_ = {};
  Rebuild();
}

void GroupTab::Reload() {
  objects_.clear();
  groups_.clear();
  orderedGroups_.clear();
  groupLabels_ = {};
  const auto &scene = config_.GetScene();
  auto objects = perastage::query::ListObjects(scene);
  for (auto &object : objects) {
    if (object.kind == ObjectKind::Group || !object.parentGroupUuid.empty()) {
      const auto uuid = object.uuid;
      objects_.try_emplace(uuid, std::move(object));
    }
  }

  for (auto &group : perastage::query::ListGroups(scene)) {
    groupLabels_.Add(group.uuid, group.name);
    orderedGroups_.push_back(group.uuid);
    // Keep authored order while reusing the typed child projection.
    const auto &authored = scene.groupObjects.at(group.uuid).children;
    std::unordered_map<std::string, std::size_t> order;
    for (std::size_t index = 0; index < authored.size(); ++index)
      order.try_emplace(authored[index].uuid, index);
    std::ranges::stable_sort(group.children, {}, [&](const auto &child) { return order.at(child.uuid); });
    const auto uuid = group.uuid;
    groups_.emplace(uuid, std::move(group));
  }
  std::erase_if(expanded_, [&](const auto &uuid) { return !groups_.contains(uuid); });
  if (selection_ && !objects_.contains(selection_->uuid))
    selection_.reset();
  Rebuild();
}

wxString GroupTab::LabelFor(const perastage::query::ObjectDescriptor &object) const {
  if (object.kind == ObjectKind::Group) {
    Definition definition{{OrganizationKind::Group, object.uuid}, object.name};
    definition.duplicateName = groupLabels_.NameIsDuplicate(object.name);
    definition.disambiguator = groupLabels_.Disambiguator(object.uuid);
    const auto name = DefinitionLabel(definition);
    return wxString::Format("%s (%zu)", name, groups_.at(object.uuid).children.size());
  }
  const auto name = object.name.empty() ? wxString::Format(_("Unnamed [%s]"), wxString::FromUTF8(object.uuid.substr(0, 8)))
                                        : wxString::FromUTF8(object.name);
  return wxString::Format(_("%s (%s)"), name, TypeLabel(object.kind));
}

void GroupTab::Rebuild() {
  wxWindowUpdateLocker lock(tree_);
  rebuilding_ = true;
  tree_->DeleteAllItems();
  const auto root = tree_->AddRoot(_("Groups"));
  const auto filter = search_->GetValue().Lower();
  std::unordered_set<std::string> visible;
  if (!filter.empty())
    for (const auto &[uuid, object] : objects_) {
      if (!LabelFor(object).Lower().Contains(filter) && !wxString::FromUTF8(uuid).Contains(filter))
        continue;
      for (auto it = objects_.find(uuid); it != objects_.end() && visible.insert(it->first).second;)
        it = objects_.find(it->second.parentGroupUuid);
    }

  std::unordered_set<std::string> visited;
  std::vector<std::pair<std::string, wxTreeItemId>> pending;
  for (auto it = orderedGroups_.rbegin(); it != orderedGroups_.rend(); ++it)
    if (!groups_.contains(groups_.at(*it).parentGroupUuid))
      pending.emplace_back(*it, root);
  std::vector<wxTreeItemId> toExpand;
  wxTreeItemId selectedItem;
  const auto append = [&](const std::string &uuid, const wxTreeItemId &parent) {
    const auto &object = objects_.at(uuid);
    auto ref = ObjectReference{object.kind, uuid};
    const auto item = tree_->AppendItem(parent, LabelFor(object), -1, -1, new GroupTreeData(ref));
    if (selection_ == ref)
      selectedItem = item;
    if (object.kind != ObjectKind::Group)
      return;
    if (expanded_.contains(uuid) || !filter.empty())
      toExpand.push_back(item);
    const auto &group = groups_.at(uuid);
    for (auto it = group.children.rbegin(); it != group.children.rend(); ++it) {
      const auto child = objects_.find(it->uuid);
      if (child != objects_.end() && child->second.kind == it->kind &&
          child->second.parentGroupUuid == uuid)
        pending.emplace_back(it->uuid, item);
    }
  };

  const auto drain = [&] {
    while (!pending.empty()) {
      auto [uuid, parent] = std::move(pending.back());
      pending.pop_back();
      if ((filter.empty() || visible.contains(uuid)) && visited.insert(uuid).second)
        append(uuid, parent);
    }
  };
  drain();
  // Imported cycles or inconsistent child lists still get a navigable row.
  for (const auto &uuid : orderedGroups_)
    if (!visited.contains(uuid) && (filter.empty() || visible.contains(uuid))) {
      pending.emplace_back(uuid, root);
      drain();
    }
  for (const auto &item : toExpand)
    tree_->Expand(item);
  if (selectedItem.IsOk())
    tree_->SelectItem(selectedItem);
  rebuilding_ = false;
  UpdateActions();
}

std::optional<ObjectReference> GroupTab::Selected() const {
  const auto item = tree_->GetSelection();
  if (item.IsOk())
    if (auto *data = dynamic_cast<GroupTreeData *>(tree_->GetItemData(item)))
      return data->reference;
  return {};
}

std::vector<ObjectReference> GroupTab::Members(const std::string &uuid, bool recursive, bool includeGroups) const {
  std::vector<ObjectReference> result;
  // Resume each parent at its next sibling after visiting a nested group.
  std::vector<std::pair<std::string, size_t>> pending{{uuid, 0}};
  std::unordered_set<std::string> found{uuid};
  while (!pending.empty()) {
    auto &[parent, index] = pending.back();
    const auto group = groups_.find(parent);
    if (group == groups_.end() || index == group->second.children.size()) {
      pending.pop_back();
      continue;
    }
    const auto &child = group->second.children[index++];
    const auto object = objects_.find(child.uuid);
    if (object == objects_.end() || object->second.kind != child.kind ||
        object->second.parentGroupUuid != parent || !found.insert(child.uuid).second)
      continue;
    if (includeGroups || !recursive || child.kind != ObjectKind::Group)
      result.push_back(child);
    if (recursive && child.kind == ObjectKind::Group)
      pending.emplace_back(child.uuid, 0);
  }
  return result;
}

void GroupTab::ToggleAccess(bool editability) {
  const auto selected = Selected();
  if (!selected || selected->kind != ObjectKind::Group)
    return;
  namespace access = perastage::scene_access;
  const access::OrganizationReference target{access::OrganizationKind::Group, selected->uuid};
  const auto flags = config_.GetSceneAccessFlags();
  const auto action = editability
      ? (flags.locked.contains(target) ? access::Action::Unlock : access::Action::Lock)
      : (flags.hidden.contains(target) ? access::Action::Show : access::Action::Hide);
  config_.SetSceneAccess(target, action);
}

void GroupTab::UpdateActions() {
  const auto selected = Selected();
  const bool group = selected && selected->kind == ObjectKind::Group;
  bool visible = true;
  bool editable = true;
  if (group) {
    const OrganizationReference scope{OrganizationKind::Group, selected->uuid};
    const auto flags = config_.GetSceneAccessFlags();
    visible = !flags.hidden.contains(scope);
    editable = !flags.locked.contains(scope);
  }
  const auto updateAccessButton = [&](wxBitmapButton &button, bool editability,
                                      bool active, const wxString &description) {
    const auto tint = active ? GetForegroundColour()
                             : AccessStateColour(editability, GetBackgroundColour());
    button.SetBitmap(LoadOutlineIcon(AccessIconName(editability, active),
                                     active ? wxART_TICK_MARK : wxART_CROSS_MARK, tint));
    button.SetName(description);
    button.SetToolTip(description);
    button.Enable(group);
  };
  updateAccessButton(*visibility_, false, visible, group
      ? (visible ? _("Hide selected definition") : _("Show selected definition")) : _("Visible"));
  updateAccessButton(*editability_, true, editable, group
      ? (editable ? _("Lock selected definition") : _("Unlock selected definition")) : _("Editable"));
  const auto count = config_.GetSelectedFixtures().size() + config_.GetSelectedTrusses().size() +
      config_.GetSelectedSupports().size() + config_.GetSelectedSceneObjects().size() +
      config_.GetSelectedGroupObjects().size();
  actions_.add->Enable(count > 1);
  const auto *restriction = selected && config_.HasSceneAccessFilters()
      ? config_.GetSceneAccessIndex().Find(*selected) : nullptr;
  const bool locked = restriction && restriction->lockedBy.has_value();
  actions_.rename->Enable(group && !locked);
  actions_.remove->Enable(group && !locked);
  wxString label = selected ? wxString::FromUTF8(selected->uuid) : _("Select a group or member");
  if (restriction && restriction->hiddenBy)
    label += "\n" + wxString::Format(_("Hidden by %s"), ReferenceLabel(config_.GetScene(), *restriction->hiddenBy));
  if (locked)
    label += "\n" + wxString::Format(_("Locked by %s"), ReferenceLabel(config_.GetScene(), *restriction->lockedBy));
  label.Replace("\n", " | ");
  details_->SetLabel(label);
  details_->SetToolTip(label);
}

void GroupTab::ShowActions(bool fromButton) {
  const auto selected = Selected();
  const bool group = selected && selected->kind == ObjectKind::Group;
  const auto count = config_.GetSelectedFixtures().size() + config_.GetSelectedTrusses().size() +
      config_.GetSelectedSupports().size() + config_.GetSelectedSceneObjects().size() +
      config_.GetSelectedGroupObjects().size();
  wxMenu menu;
  const auto add = [&](Action action, const wxString &label, bool enabled, const wxString &help) {
    const auto id = static_cast<int>(wxID_HIGHEST) + action + 1;
    menu.Append(id, label, help);
    menu.Enable(id, enabled);
  };
  add(Add, _("Add Scene Selection to Group"), group && count, _("Select a destination group and scene objects on its layer"));
  add(Remove, _("Remove Scene Selection from Groups"), count != 0, _("Keep the selected objects and their world positions"));
  menu.AppendSeparator();
  add(Summary, _("View Members..."), group, _("Select a group"));
  add(SelectGroup, group ? _("Select Group") : _("Select Object"), selected.has_value(), _("Replace the scene selection"));
  add(DirectMembers, _("Select Direct Members"), group, _("Select the immediate children"));
  add(AllMembers, _("Select All Descendant Objects"), group, _("Select objects throughout the group hierarchy"));
  add(AssignClass, _("Assign Group Class..."), group, _("A group class affects inherited visibility and edit protection"));
  menu.Bind(wxEVT_MENU, [this](wxCommandEvent &event) {
    Run(static_cast<Action>(event.GetId() - wxID_HIGHEST - 1));
  }, static_cast<int>(wxID_HIGHEST) + Add + 1, static_cast<int>(wxID_HIGHEST) + AssignClass + 1);
  AddSceneAccessActions(menu, config_, OrganizationKind::Group,
                        group ? std::optional(OrganizationReference{OrganizationKind::Group,
                                                                    selected->uuid})
                              : std::nullopt);
  PopupMenu(&menu, fromButton ? actions_.menu->GetRect().GetBottomLeft() : wxDefaultPosition);
}

void GroupTab::Run(Action action) {
  const auto target = Selected();
  const auto group = target && target->kind == ObjectKind::Group ? target->uuid : std::string{};
  const auto epoch = config_.GetSceneEpoch();
  const auto revision = config_.GetRenderRevision();
  if (action == Summary && !group.empty()) {
    const auto &scene = config_.GetScene();
    const auto members = Members(group, true, true);
    std::unordered_set<std::string> groupIds{group};
    for (const auto &member : members)
      if (member.kind == ObjectKind::Group)
        groupIds.insert(member.uuid);
    std::size_t retained = 0;
    for (const auto &source : scene.sourceStructures)
      if (source)
        retained += std::ranges::count_if(source->nodes, [&](const auto &node) {
          return !node.modeled && (groupIds.contains(node.parentUuid) ||
                                   groupIds.contains(node.projectedParentUuid));
        });
    const auto &name = groups_.at(group).name;
    Definition definition{{OrganizationKind::Group, group}, name};
    definition.duplicateName = groupLabels_.NameIsDuplicate(name);
    definition.disambiguator = groupLabels_.Disambiguator(group);
    ShowMembers(*this, scene, DefinitionLabel(definition), members, retained);
    return;
  }
  if (action == SelectGroup && target) {
    owner_.RefreshAfterToolSelectionUpdate(MakeSelection(std::span<const ObjectReference>(&*target, 1)));
    return;
  }
  if (action == DirectMembers || action == AllMembers) {
    const auto members = Members(group, action == AllMembers);
    const auto selected = MakeSelection(members);
    std::vector<scene_grouping::SceneTransformTarget> order;
    for (const auto &member : members) {
      switch (member.kind) {
      case ObjectKind::Fixture: order.push_back({MvrNodeType::Fixture, member.uuid}); break;
      case ObjectKind::Truss: order.push_back({MvrNodeType::Truss, member.uuid}); break;
      case ObjectKind::Support: order.push_back({MvrNodeType::Support, member.uuid}); break;
      case ObjectKind::SceneObject: order.push_back({MvrNodeType::SceneObject, member.uuid}); break;
      case ObjectKind::Group: order.push_back({MvrNodeType::GroupObject, member.uuid}); break;
      }
    }
    config_.SetSceneSelection(selected, order);
    owner_.RefreshAfterToolSelectionUpdate(selected);
    return;
  }
  if (action == AssignClass && !group.empty()) {
    EditTableAssignment(this, config_, OrganizationKind::Class, ObjectKind::Group, {group}, group, [] { return true; });
    return;
  }
  if (action == Rename && !group.empty()) {
    wxTextEntryDialog dialog(this, _("Name"), _("Rename Group"), wxString::FromUTF8(groups_.at(group).name));
    if (dialog.ShowModal() == wxID_OK && config_.GetSceneEpoch() == epoch &&
        config_.GetRenderRevision() == revision &&
        CheckTargetsEditable(*this, config_, std::span(&*target, 1), false)) {
      const auto result = Edit(this, config_, _("Rename Group"), [&](MvrScene &scene, const BeforeChange &before) {
        return domain::Rename(scene, {OrganizationKind::Group, group},
                              std::string(dialog.GetValue().Trim().Trim(false).ToUTF8()), before);
      });
      if (result.status == Status::Changed)
        owner_.RefreshAfterPublishedSceneUpdate(false);
    }
    return;
  }
  if (action == Ungroup &&
      (wxMessageBox(_("Ungroup and keep all contents?"), _("Ungroup"), wxYES_NO | wxNO_DEFAULT,
                    this) != wxYES || config_.GetSceneEpoch() != epoch || config_.GetRenderRevision() != revision))
    return;
  GroupAction operation;
  wxString description;
  switch (action) {
  case Group: operation = GroupAction::Create; description = _("Group Scene Selection"); break;
  case Add: operation = GroupAction::Add; description = _("Add Scene Selection to Group"); break;
  case Remove: operation = GroupAction::Remove; description = _("Remove Scene Selection from Groups"); break;
  case Ungroup: operation = GroupAction::Ungroup; description = _("Ungroup"); break;
  default: return;
  }
  const auto selected = SelectedObjects({config_.GetSelectedFixtures(), config_.GetSelectedTrusses(),
      config_.GetSelectedSupports(), config_.GetSelectedSceneObjects(), config_.GetSelectedGroupObjects()});
  if (operation == GroupAction::Ungroup) {
    if (!target || !CheckTargetsEditable(*this, config_, std::span(&*target, 1), true))
      return;
  } else {
    if (!CheckTargetsEditable(*this, config_, selected, true))
      return;
    if (operation == GroupAction::Add &&
        (!target || !CheckTargetsEditable(*this, config_, std::span(&*target, 1), false)))
      return;
  }
  const auto result = Edit(this, config_, description, [&](MvrScene &scene, const BeforeChange &before) {
    return EditHierarchy(scene, operation, selected, group, before);
  });
  if (result.status == Status::Changed) {
    if (operation == GroupAction::Create) {
      selection_ = ObjectReference{ObjectKind::Group, result.uuid};
      expanded_.insert(result.uuid);
    }
    owner_.RefreshAfterPublishedSceneUpdate(true);
  }
}

} // namespace gui::organization
