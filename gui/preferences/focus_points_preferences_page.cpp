// This file is part of Perastage. License: GPL-3.0-or-later.
#include "focus_points_preferences_page.h"

#include "focus/focus_preferences.h"
#include "guiconfigservices.h"

#include <wx/checkbox.h>
#include <wx/radiobox.h>
#include <wx/sizer.h>

namespace focus = perastage::focus;

FocusPointsPreferencesPage::FocusPointsPreferencesPage(wxWindow *parent)
    : PreferencesPage(parent) {
  auto *sizer = new wxBoxSizer(wxVERTICAL);
  orientation_ = new wxRadioBox(this, wxID_ANY, _("Automatic focusing"),
      wxDefaultPosition, wxDefaultSize,
      wxArrayString{_("Disabled"), _("Conventional fixtures only"), _("All compatible fixtures")},
      1, wxRA_SPECIFY_COLS);
  wholeModel_ = new wxCheckBox(this, wxID_ANY,
      _("Rotate complete fixture model when suitable articulation is unavailable"));
  wholeModel_->SetToolTip(_("Mounting components may also rotate."));
  lines_ = new wxRadioBox(this, wxID_ANY, _("Focus lines"), wxDefaultPosition, wxDefaultSize,
      wxArrayString{_("Never"), _("Selected fixtures and Focus Points"), _("Always")},
      1, wxRA_SPECIFY_COLS);
  sizer->Add(orientation_, 0, wxEXPAND | wxALL, FromDIP(8));
  sizer->Add(wholeModel_, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));
  sizer->Add(lines_, 0, wxEXPAND | wxALL, FromDIP(8));
  SetSizer(sizer);
  PrepareLayout();
}

void FocusPointsPreferencesPage::LoadPreferences(const IGuiPreferencesService &preferences) {
  orientation_->SetSelection(static_cast<int>(focus::ParseMode(preferences.GetValue(focus::kMode).value_or(""))));
  wholeModel_->SetValue(preferences.GetValue(focus::kWholeModel) == "1");
  lines_->SetSelection(static_cast<int>(focus::ParseLines(preferences.GetValue(focus::kLines).value_or(""))));
}

void FocusPointsPreferencesPage::ApplyPreferences(IGuiPreferencesService &preferences) {
  constexpr std::array modes{"disabled", "conventional", "all"};
  constexpr std::array lines{"never", "selected", "always"};
  if (static_cast<int>(focus::ParseMode(preferences.GetValue(focus::kMode).value_or(""))) != orientation_->GetSelection())
    preferences.SetValue(focus::kMode, modes.at(orientation_->GetSelection()));
  if ((preferences.GetValue(focus::kWholeModel) == "1") != wholeModel_->GetValue())
    preferences.SetValue(focus::kWholeModel, wholeModel_->GetValue() ? "1" : "0");
  if (static_cast<int>(focus::ParseLines(preferences.GetValue(focus::kLines).value_or(""))) != lines_->GetSelection())
    preferences.SetValue(focus::kLines, lines.at(lines_->GetSelection()));
}
