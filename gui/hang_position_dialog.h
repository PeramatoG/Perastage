// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "organization/scene_organization.h"

#include <wx/string.h>

class ConfigManager;
class wxWindow;

namespace gui::organization {

namespace domain = perastage::organization;

wxString DefinitionLabel(const domain::Definition &definition);
wxString PositionLabel(const domain::PositionIndex &positions, const domain::PositionKey &key);
wxString ReferenceLabel(const MvrScene &scene, const domain::OrganizationReference &reference);
wxString ReferenceDetails(const MvrScene &scene, const domain::ObjectReference &object,
                          std::string_view property);

using Operation = std::function<domain::EditResult(MvrScene &, const domain::BeforeChange &)>;
domain::EditResult Edit(wxWindow *parent, ConfigManager &config, const wxString &description,
                        const Operation &operation,
                        const std::function<void()> &afterSnapshot = {});
domain::EditResult Assign(wxWindow *parent, ConfigManager &config,
                           const domain::OrganizationReference &reference,
                           std::span<const domain::ObjectReference> targets);
void EditTableAssignment(wxWindow *parent, ConfigManager &config,
                         domain::OrganizationKind kind,
                         perastage::scene_identity::ObjectKind objectKind,
                         const std::vector<std::string> &selectedUuids,
                         const std::string &activeUuid,
                         const std::function<bool()> &tableIsCurrent);

} // namespace gui::organization
