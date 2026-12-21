#pragma once

#include "preferences/preferences_page.h"
#include "update/update_channel.h"

class wxChoice;

class UpdatesPreferencesPage : public PreferencesPage {
public:
  explicit UpdatesPreferencesPage(wxWindow *parent,
      gui::update::Channel channel = gui::update::ProcessChannel());
  void LoadPreferences(const IGuiPreferencesService &preferences) override;
  void ApplyPreferences(IGuiPreferencesService &preferences) override;

private:
  wxChoice *updateCheckModeChoice = nullptr;
};
