// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "preferences/preferences_page.h"

class wxCheckBox;
class wxRadioBox;

class FocusPointsPreferencesPage final : public PreferencesPage {
public:
  explicit FocusPointsPreferencesPage(wxWindow *parent);
  void LoadPreferences(const IGuiPreferencesService &preferences) override;
  void ApplyPreferences(IGuiPreferencesService &preferences) override;

private:
  wxRadioBox *orientation_;
  wxCheckBox *wholeModel_;
  wxRadioBox *lines_;
};
