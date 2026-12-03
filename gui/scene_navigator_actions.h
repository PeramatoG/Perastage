// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_object_identity.h"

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
void AddSceneVisibilityActions(wxMenu &menu, ConfigManager &config);

} // namespace gui::organization
