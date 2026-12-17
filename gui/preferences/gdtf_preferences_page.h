#pragma once

#include "preferences/preferences_page.h"

class GdtfCredentialsPanel;
class wxChoice;
class wxCheckBox;

class GdtfPreferencesPage : public PreferencesPage {
public:
  explicit GdtfPreferencesPage(wxWindow *parent);
  void LoadPreferences(const IGuiPreferencesService &preferences) override;
  void ApplyPreferences(IGuiPreferencesService &preferences) override;

private:
  wxChoice *choices[4]{};
  wxCheckBox *preselect = nullptr;
  wxCheckBox *infer = nullptr;
  wxCheckBox *refresh = nullptr;
  wxCheckBox *remember = nullptr;
  GdtfCredentialsPanel *gdtfCredentialsPanel = nullptr;
};
