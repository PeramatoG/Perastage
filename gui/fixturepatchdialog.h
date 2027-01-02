/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once
#include <wx/wx.h>
#include "patch/break_editor.h"

class FixturePatchDialog : public wxDialog {
public:
    FixturePatchDialog(wxWindow* parent, const Fixture& fixture,
                       const std::vector<std::pair<wxString, std::string>>& layers,
                       const std::string& current, const MvrScene &scene);
    std::string FixtureName() const { return nameCtrl->GetValue().utf8_string(); }
    std::string LayerId() const {
        return layerCtrl->GetSelection() == wxNOT_FOUND ? std::string{} : layerIds.at(layerCtrl->GetSelection());
    }
    int GetFixtureId() const;
    const Fixture &Patched() const { return draft; }
    bool Validate() override;
private:
    wxTextCtrl* nameCtrl;
    wxChoice* layerCtrl;
    std::vector<std::string> layerIds;
    wxTextCtrl* idCtrl;
    Fixture draft;
    gui::patching::BreakFields patch;
};
