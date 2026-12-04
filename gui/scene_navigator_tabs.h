// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "hang_position_dialog.h"
#include "scene_navigator_actions.h"
#include "query/query_contract.h"

#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <wx/panel.h>
#include <wx/treectrl.h>

class ConfigManager;
class IGuiPreferencesService;
class MainWindow;
class wxDataViewListCtrl;
class wxDataViewItem;
class wxSearchCtrl;
class wxStaticText;

namespace gui::organization {

class DefinitionTab final : public wxPanel {
public:
  DefinitionTab(wxWindow *parent, MainWindow &owner, ConfigManager &config,
                IGuiPreferencesService &preferences, domain::OrganizationKind kind);
  void SetRows(std::vector<domain::Definition> rows, bool reset);
  void UpdateActions();
  void RefreshAccessFlags();

private:
  enum Action { Add, Rename, Delete, Summary, SelectMembers, Assign };
  void Rebuild();
  void ShowActions(bool fromButton = false);
  void Run(Action action);
  const domain::Definition *Selected() const;
  const domain::Definition *DefinitionForItem(const wxDataViewItem &item) const;

  MainWindow &owner_;
  ConfigManager &config_;
  domain::OrganizationKind kind_;
  wxDataViewListCtrl *list_;
  wxSearchCtrl *search_;
  wxStaticText *details_;
  ActionBar actions_;
  std::vector<domain::Definition> rows_;
  std::optional<std::pair<domain::Membership, std::string>> selection_;
  bool rebuilding_ = false;
  bool needsRebuild_ = false;
  bool accessDirty_ = true;
};

class GroupTab final : public wxPanel {
public:
  GroupTab(wxWindow *parent, MainWindow &owner, ConfigManager &config);
  void Reload();
  void Reset();
  void UpdateActions();

private:
  enum Action { Group, Rename, Add, Remove, Ungroup, Summary, SelectGroup, DirectMembers, AllMembers, AssignClass };
  void Rebuild();
  void ToggleAccess(bool editability);
  void ShowActions(bool fromButton = false);
  void Run(Action action);
  std::optional<domain::ObjectReference> Selected() const;
  std::vector<domain::ObjectReference> Members(const std::string &uuid, bool recursive, bool includeGroups = false) const;
  wxString LabelFor(const perastage::query::ObjectDescriptor &object) const;

  MainWindow &owner_;
  ConfigManager &config_;
  wxSearchCtrl *search_;
  wxTreeCtrl *tree_;
  wxStaticText *details_;
  wxBitmapButton *visibility_;
  wxBitmapButton *editability_;
  ActionBar actions_;
  std::unordered_map<std::string, perastage::query::ObjectDescriptor> objects_;
  std::unordered_map<std::string, perastage::query::GroupDescriptor> groups_;
  std::vector<std::string> orderedGroups_;
  domain::DefinitionIdentityLabels groupLabels_;
  std::optional<domain::ObjectReference> selection_;
  std::unordered_set<std::string> expanded_;
  bool rebuilding_ = false;
};

} // namespace gui::organization
