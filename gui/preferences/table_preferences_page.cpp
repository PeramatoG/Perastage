// This file is part of Perastage. License: GPL-3.0-or-later.
#include "preferences/table_preferences_page.h"

#include "table_presentation_editor.h"
#include <wx/sizer.h>

TablePreferencesPage::TablePreferencesPage(wxWindow *parent)
    : PreferencesPage(parent), editor(new gui::scene_tables::TablePresentationEditor(this)) {
  auto *sizer = new wxBoxSizer(wxVERTICAL);
  sizer->Add(editor, 1, wxALL | wxEXPAND, FromDIP(8));
  SetSizer(sizer);
  PrepareLayout();
}

void TablePreferencesPage::LoadPreferences(const IGuiPreferencesService &preferences) {
  editor->Load(preferences);
}

void TablePreferencesPage::ApplyPreferences(IGuiPreferencesService &preferences) {
  Stage(preferences);
}

bool TablePreferencesPage::Stage(IGuiPreferencesService &preferences) const {
  return editor->Stage(preferences);
}
