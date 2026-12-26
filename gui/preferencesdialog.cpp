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
#include "preferencesdialog.h"
#include "guiconfigservices.h"
#include "preferences/table_preferences_page.h"
#include "table_presentation_controls.h"
#include "tables/table_presentation_settings.h"
#include "localization/localization_manager.h"
#include <wx/sizer.h>
#include <wx/msgdlg.h>
#include <wx/treectrl.h>
#include <wx/treebook.h>
#include "preferences/rider_import_preferences_page.h"
#include "preferences/units_preferences_page.h"
#include "preferences/language_preferences_page.h"
#include "preferences/updates_preferences_page.h"
#include "preferences/external_control_page.h"
#include "preferences/cache_preferences_page.h"
#include "preferences/gdtf_preferences_page.h"
#include "preferences/focus_points_preferences_page.h"
#include "focus/focus_preferences.h"
#include <wx/stopwatch.h>
#include <wx/log.h>
#include "preferences/mvr_preferences_page.h"
#include "preferences/selection_movement_preferences_page.h"
#include "preferences/viewer3d_preferences_page.h"

wxDEFINE_EVENT(EVT_UI_UNITS_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_UI_PREFERENCES_APPLIED, wxCommandEvent);

namespace {
class ObservedPreferences final : public IGuiPreferencesService {
public:
  explicit ObservedPreferences(IGuiPreferencesService &service) : service(service) {}
  void SetValue(const std::string &key, const std::string &value) override {
    const auto previous = service.GetValue(key);
    service.SetValue(key, value);
    if (!key.starts_with("gdtf_match_"))
      changed |= previous != service.GetValue(key);
  }
  std::optional<std::string> GetValue(const std::string &key) const override {
    return service.GetValue(key);
  }
  void RemoveKey(const std::string &key) override {
    changed |= service.GetValue(key).has_value();
    service.RemoveKey(key);
  }
  bool SaveUserConfig() const override { return service.SaveUserConfig(); }
  float GetFloat(const std::string &name) const override { return service.GetFloat(name); }
  void SetFloat(const std::string &name, float value) override {
    const auto previous = service.GetFloat(name);
    service.SetFloat(name, value);
    changed |= previous != service.GetFloat(name);
  }
  bool changed = false;
private:
  IGuiPreferencesService &service;
};
} // namespace

PreferencesDialog::PreferencesDialog(
    wxWindow *parent, IGuiPreferencesService &preferences,
    std::function<bool(const std::function<void()> &)> commit)
    : wxDialog(parent, wxID_ANY, _("Preferences"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      preferences(preferences), commitPreferences(std::move(commit)) {
  wxStopWatch opening;
  auto *topSizer = new wxBoxSizer(wxVERTICAL);
  auto *book = new wxTreebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                            wxBK_LEFT);
  std::vector<PreferencesPage *> deferred;
  auto addPage = [&](PreferencesPage *page, const wxString &label, bool lazy = false) {
    if (lazy)
      deferred.push_back(page);
    else {
      page->LoadPreferences(preferences);
      pages.push_back(page);
    }
    book->AddSubPage(page, label);
  };

  book->AddPage(nullptr, _("General"));
  languagePage = new LanguagePreferencesPage(book);
  addPage(languagePage, _("Language"));
  unitsPage = new UnitsPreferencesPage(book);
  addPage(unitsPage, _("Units"));
  addPage(new UpdatesPreferencesPage(book), _("Updates"));
  addPage(new CachePreferencesPage(book), _("Cache"), true);

  book->AddPage(nullptr, _("Import"));
  auto *riderPage = new RiderImportPreferencesPage(book);
  addPage(riderPage, _("Rider Import"));

  book->AddPage(nullptr, _("Viewer"));
  addPage(new Viewer3DPreferencesPage(book), _("3D Viewer"));
  addPage(new SelectionMovementPreferencesPage(book), _("Selection & Movement"));
  addPage(new FocusPointsPreferencesPage(book), _("Focus Points"));

  book->AddPage(nullptr, _("Formats"));
  addPage(new GdtfPreferencesPage(book), _("GDTF"), true);
  addPage(new MvrPreferencesPage(book), _("MVR Import / Export"));

  book->AddPage(nullptr, _("Interface"));
  tablePage = new TablePreferencesPage(book);
  tablePage->LoadPreferences(preferences);
  book->AddSubPage(tablePage, _("Tables"));
  addPage(new ExternalControlPage(book, preferences.localAccess), _("External Control"));

  unitsPage->BindDistanceChanged([riderPage](Units::DistanceUnitSystem unit) {
    riderPage->SetDistanceUnit(unit);
  });
  lastRestartNoticeLanguage =
      localization::LocalizationManager::Get().ActiveLanguage();
  book->GetTreeCtrl()->ExpandAll();
  book->GetTreeCtrl()->SetMinSize(wxSize(book->GetTreeCtrl()->GetBestSize().x,
                                       FromDIP(160)));
  book->SetSelection(1);
  book->Bind(wxEVT_TREEBOOK_PAGE_CHANGED, [this, book, deferred](wxBookCtrlEvent &event) mutable {
    event.Skip();
    if (event.GetSelection() == wxNOT_FOUND)
      return;
    auto it = std::find(deferred.begin(), deferred.end(), book->GetPage(event.GetSelection()));
    if (it == deferred.end())
      return;
    auto *page = *it;
    deferred.erase(it);
    wxStopWatch init;
    page->LoadPreferences(this->preferences);
    pages.push_back(page);
    wxLogTrace("preferences", "Page %d initialized in %ld ms", event.GetSelection(), init.Time());
  });
  topSizer->Add(book, 1, wxEXPAND | wxALL, FromDIP(8));
  topSizer->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL | wxAPPLY), 0,
                wxALL | wxEXPAND, FromDIP(8));
  // Own these labels in Perastage instead of relying on the optional wxstd catalog.
  FindWindow(wxID_APPLY)->SetLabel(wxGetTranslation("Apply", "perastage"));
  FindWindow(wxID_OK)->SetLabel(wxGetTranslation("OK", "perastage"));
  FindWindow(wxID_CANCEL)->SetLabel(wxGetTranslation("Cancel", "perastage"));
  SetSizer(topSizer);
  SetMinSize(FromDIP(wxSize(760, 540)));
  SetSize(FromDIP(wxSize(940, 680)));
  Layout();
  CentreOnParent();
  wxLogTrace("preferences", "Dialog constructed in %ld ms", opening.Time());
  Bind(wxEVT_BUTTON, &PreferencesDialog::OnApplyButton, this, wxID_APPLY);
  Bind(wxEVT_BUTTON, &PreferencesDialog::OnOkButton, this, wxID_OK);
}

// Applies the dialog changes without closing when requested.
void PreferencesDialog::OnApplyButton(wxCommandEvent &WXUNUSED(event)) {
  if (!ApplyPreferences())
    return;
  NotifyUnitsChanged();
  NotifyPreferencesApplied();
}

// Applies the dialog changes and closes the dialog on success.
void PreferencesDialog::OnOkButton(wxCommandEvent &WXUNUSED(event)) {
  if (!ApplyPreferences())
    return;
  NotifyUnitsChanged();
  NotifyPreferencesApplied();
  EndModal(wxID_OK);
}

bool PreferencesDialog::ApplyPreferences() {
  constexpr auto key = perastage::tables::kPresentationPreferenceKey;
  const auto previous = preferences.GetValue(key);
  if (!tablePage->Stage(preferences)) {
    wxMessageBox(_("Could not save table preferences."), _("Preferences"),
                 wxOK | wxICON_ERROR, this);
    return false;
  }
  namespace focus = perastage::focus;
  const auto focusGeometry = [&] {
    return focus::Policy{focus::ParseMode(preferences.GetValue(focus::kMode).value_or("")),
                         preferences.GetValue(focus::kWholeModel) == "1"};
  };
  const auto previousFocus = focusGeometry();
  ObservedPreferences observed(preferences);
  const bool saved = commitPreferences([&] {
    for (auto *page : pages)
      page->ApplyPreferences(observed);
  });
  const bool tableChanged = preferences.GetValue(key) != previous;
  if (!saved) {
    if (tableChanged) {
      if (previous)
        preferences.SetValue(key, *previous);
      else
        preferences.RemoveKey(key);
    }
    wxMessageBox(_("Could not save preferences."), _("Preferences"),
                 wxOK | wxICON_ERROR, this);
    return false;
  }
  for (auto *page : pages)
    if (auto *cache = dynamic_cast<CachePreferencesPage *>(page))
      cache->CommitLimits(preferences);
  for (auto *page : pages)
    if (auto *control = dynamic_cast<ExternalControlPage *>(page))
      if (!control->Commit()) return false;
  tableOnlyApply = !observed.changed;
  focusGeometryChanged = previousFocus != focusGeometry();
  if (tableChanged)
    gui::scene_tables::RefreshTablePresentationControls(GetParent(), preferences);
  tablePage->LoadPreferences(preferences);
  ShowLanguageRestartNoticeIfNeeded(languagePage->SelectedLanguage());
  return true;
}

void PreferencesDialog::NotifyUnitsChanged() {
  if (!unitsPage->UnitsChanged())
    return;
  unitsPage->MarkApplied();
  wxCommandEvent event(EVT_UI_UNITS_CHANGED);
  wxPostEvent(GetParent(), event);
}

// Notifies the main window that preferences were applied successfully.
void PreferencesDialog::NotifyPreferencesApplied() {
  wxCommandEvent event(EVT_UI_PREFERENCES_APPLIED);
  event.SetInt(tableOnlyApply ? 1 : 0);
  event.SetExtraLong(focusGeometryChanged);
  wxPostEvent(GetParent(), event);
}

// Shows the restart-required language notification once for each selected
// change.
void PreferencesDialog::ShowLanguageRestartNoticeIfNeeded(
    localization::AppLanguage selectedLanguage) {
  const localization::AppLanguage activeLanguage =
      localization::LocalizationManager::Get().ActiveLanguage();
  if (selectedLanguage == activeLanguage ||
      selectedLanguage == lastRestartNoticeLanguage)
    return;
  lastRestartNoticeLanguage = selectedLanguage;
  wxMessageBox(
      _("Language changes will be applied after restarting Perastage."),
               _("Restart required"), wxOK | wxICON_INFORMATION, this);
}
