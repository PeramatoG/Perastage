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
#include "addfixturedialog.h"

// Builds the fixture creation dialog and its placement controls.
AddFixtureDialog::AddFixtureDialog(wxWindow* parent,
                                   const wxString& defaultName,
                                   const std::vector<std::string>& modes,
                                   bool continuousPlacement)
    : wxDialog(parent, wxID_ANY, _("Add Fixture"), wxDefaultPosition, wxDefaultSize)
{
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

    wxFlexGridSizer* grid = new wxFlexGridSizer(2, 5, 5);
    grid->Add(new wxStaticText(this, wxID_ANY, _("Units:")), 0, wxALIGN_CENTER_VERTICAL);
    unitsCtrl = new wxSpinCtrl(this, wxID_ANY);
    unitsCtrl->SetRange(1, 9999);
    unitsCtrl->SetValue(1);
    grid->Add(unitsCtrl, 1, wxEXPAND);

    grid->Add(new wxStaticText(this, wxID_ANY, _("Placement:")), 0,
              wxALIGN_CENTER_VERTICAL);
    continuousPlacementCtrl =
        new wxCheckBox(this, wxID_ANY, _("Place continuously in the viewer"));
    continuousPlacementCtrl->SetToolTip(
        _("Left-click places each fixture; right-click or Escape cancels the fixture currently attached to the pointer."));
    continuousPlacementCtrl->Bind(
        wxEVT_CHECKBOX, &AddFixtureDialog::OnContinuousPlacementChanged, this);
    continuousPlacementCtrl->SetValue(continuousPlacement);
    unitsCtrl->Enable(!continuousPlacement);
    grid->Add(continuousPlacementCtrl, 1, wxEXPAND);

    grid->Add(new wxStaticText(this, wxID_ANY, _("Name:")), 0, wxALIGN_CENTER_VERTICAL);
    nameCtrl = new wxTextCtrl(this, wxID_ANY, defaultName);
    grid->Add(nameCtrl, 1, wxEXPAND);

    grid->Add(new wxStaticText(this, wxID_ANY, _("Fixture ID:")), 0, wxALIGN_CENTER_VERTICAL);
    idCtrl = new wxTextCtrl(this, wxID_ANY, "0");
    grid->Add(idCtrl, 1, wxEXPAND);

    grid->Add(new wxStaticText(this, wxID_ANY, _("Mode:")), 0, wxALIGN_CENTER_VERTICAL);
    wxArrayString choices;
    for (const auto& m : modes)
        choices.push_back(wxString::FromUTF8(m));
    modeCtrl = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, choices);
    if (modeCtrl->GetCount() > 0)
        modeCtrl->SetSelection(0);
    grid->Add(modeCtrl, 1, wxEXPAND);

    grid->AddGrowableCol(1, 1);
    sizer->Add(grid, 0, wxALL | wxEXPAND, 10);
    sizer->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 10);

    SetSizerAndFit(sizer);
    SetSize(wxSize(450, GetSize().GetHeight()));
}

// Returns the requested fixed fixture quantity.
int AddFixtureDialog::GetUnitCount() const {
    return unitsCtrl->GetValue();
}

// Returns the instance name entered for new fixtures.
std::string AddFixtureDialog::GetFixtureName() const {
    return nameCtrl->GetValue().utf8_string();
}

// Returns the starting fixture identifier.
int AddFixtureDialog::GetFixtureId() const {
    long v = 0;
    idCtrl->GetValue().ToLong(&v);
    return static_cast<int>(v);
}

// Returns the selected GDTF mode.
std::string AddFixtureDialog::GetMode() const {
    if (modeCtrl->GetCount() > 0)
        return modeCtrl->GetStringSelection().utf8_string();
    return {};
}

// Returns whether pointer-driven continuous placement is enabled.
bool AddFixtureDialog::IsContinuousPlacementEnabled() const {
    return continuousPlacementCtrl->GetValue();
}

// Disables the fixed quantity while continuous placement is selected.
void AddFixtureDialog::OnContinuousPlacementChanged(wxCommandEvent&) {
    unitsCtrl->Enable(!continuousPlacementCtrl->GetValue());
}
