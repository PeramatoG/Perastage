// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "preferences/preferences_page.h"

namespace gui::scene_tables { class TablePresentationEditor; }

class TablePreferencesPage final : public PreferencesPage {
public:
  explicit TablePreferencesPage(wxWindow *parent);
  void LoadPreferences(const IGuiPreferencesService &preferences) override;
  void ApplyPreferences(IGuiPreferencesService &preferences) override;
  bool Stage(IGuiPreferencesService &preferences) const;

private:
  gui::scene_tables::TablePresentationEditor *editor;
};
