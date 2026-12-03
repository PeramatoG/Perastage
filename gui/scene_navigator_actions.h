// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "organization/scene_access.h"

#include <functional>
#include <span>
#include <wx/string.h>

class MvrScene;
class ConfigManager;
class wxBitmapButton;
class wxBoxSizer;
class wxMenu;
class wxWindow;

namespace gui::organization {

struct ActionBar {
  wxBitmapButton *add = nullptr;
  wxBitmapButton *rename = nullptr;
  wxBitmapButton *remove = nullptr;
  wxBitmapButton *menu = nullptr;
};

ActionBar AddActionBar(wxWindow &owner, wxBoxSizer &layout,
                       const wxString &addLabel, const wxString &removeLabel,
                       std::function<void()> add, std::function<void()> rename,
                       std::function<void()> remove, std::function<void()> menu);
void ShowMembers(wxWindow &owner, const MvrScene &scene, const wxString &name,
                 std::span<const perastage::scene_identity::ObjectReference> members,
                 std::size_t retained = 0);
void ShowLayerMembers(wxWindow &owner, const MvrScene &scene, const std::string &uuid);
void AddSceneAccessActions(wxMenu &menu, ConfigManager &config,
                           perastage::scene_access::OrganizationKind kind,
                           const std::optional<perastage::scene_access::OrganizationReference> &selected = {});
bool CheckRemovalEditable(wxWindow &owner, const ConfigManager &config,
                          std::span<const scene_grouping::SceneTransformTarget> targets);
bool CheckScopeEditable(wxWindow &owner, const ConfigManager &config,
                        const perastage::scene_access::OrganizationReference &scope);
bool CheckTargetsEditable(wxWindow &owner, const ConfigManager &config,
                          std::span<const perastage::scene_identity::ObjectReference> targets,
                          bool includeDescendants);

} // namespace gui::organization
