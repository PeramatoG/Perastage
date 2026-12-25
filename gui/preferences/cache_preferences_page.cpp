#include "preferences/cache_preferences_page.h"
#include "apppaths.h"
#include "cache_service.h"
#include "filesystem_path_utils.h"
#include "guiconfigservices.h"
#include <wx/button.h>
#include <wx/choice.h>
#include <wx/checkbox.h>
#include <wx/spinctrl.h>
#include <array>
#include <algorithm>

#include <wx/filename.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>
#include <wx/utils.h>

namespace {
constexpr std::array<int, 5> sizes{1024, 2048, 5120, 10240, 20480};
constexpr int customIndex = sizes.size();
constexpr int unlimitedIndex = customIndex + 1;
// Closing Preferences only cancels observation. The cache worker owns cleanup.
auto Observe(std::future<CacheService::Result> future) {
  return [result = future.share()](const std::function<bool()> &stop) {
    while (!stop()) {
      if (result.wait_for(std::chrono::milliseconds(15)) == std::future_status::ready)
        return result.get();
    }
    return CacheService::Result{};
  };
}
} // namespace

CachePreferencesPage::CachePreferencesPage(wxWindow *parent)
    : PreferencesPage(parent) {
  auto *layout = new wxBoxSizer(wxVERTICAL);
  layout->Add(new wxStaticText(this, wxID_ANY, _("Cache location:")),
              0, wxALL, FromDIP(10));
  auto *location = new wxTextCtrl(this, wxID_ANY,
      wxString::FromUTF8(PathUtils::PathToUtf8(AppPaths::GetCacheRoot())),
      wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
  location->SetMinSize(wxSize(FromDIP(100), -1));
  layout->Add(location, 0, wxLEFT | wxRIGHT | wxEXPAND, FromDIP(10));
  sizeLabel = new wxStaticText(this, wxID_ANY, wxEmptyString);
  sizeLabel->SetName("cache-statistics");
  layout->Add(sizeLabel, 0, wxALL, FromDIP(10));
  auto *grid = new wxFlexGridSizer(2, FromDIP(6), FromDIP(10));
  grid->AddGrowableCol(1);
  const auto row = [&](const wxString &label, wxWindow *control) {
    grid->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(control, 1, wxEXPAND);
  };
  preset = new wxChoice(this, wxID_ANY);
  preset->SetName("cache-limit");
  for (int mib : sizes) preset->Append(wxString::Format(_("%d GB"), mib / 1024));
  preset->Append(_("Custom"));
  preset->Append(_("Unlimited"));
  row(_("Maximum cache size"), preset);
  custom = new wxSpinCtrl(this, wxID_ANY);
  custom->SetRange(1, 1048576);
  row(_("Custom size (MiB)"), custom);
  policy = new wxChoice(this, wxID_ANY);
  policy->SetName("cache-policy");
  policy->Append(_("Least recently used (LRU)"));
  policy->Append(_("Oldest first (FIFO)"));
  policy->Append(_("Stop caching"));
  row(_("Cache limit policy"), policy);
  layout->Add(grid, 0, wxALL | wxEXPAND, FromDIP(10));
  warnings = new wxCheckBox(this, wxID_ANY, _("Warn when the cache limit is reached"));
  layout->Add(warnings, 0, wxALL, FromDIP(10));
  preset->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { UpdateControls(); });
  auto *buttons = new wxBoxSizer(wxHORIZONTAL);
  clear = new wxButton(this, wxID_ANY, _("Clear Cache..."));
  auto *open = new wxButton(this, wxID_ANY, _("Open Cache Folder"));
  buttons->Add(clear, 0, wxRIGHT, FromDIP(10));
  buttons->Add(open);
  layout->Add(buttons, 0, wxALL, FromDIP(10));
  layout->Add(new wxStaticText(this, wxID_ANY,
      _("Cache maintenance takes effect immediately. Cached geometry and the GDTF catalog will be regenerated when needed.")),
      0, wxALL | wxEXPAND, FromDIP(10));
  SetSizer(layout);
  clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { ClearCache(); });
  open->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { OpenFolder(); });
  PrepareLayout();
}

void CachePreferencesPage::UpdateControls() {
  custom->Enable(preset->GetSelection() == customIndex);
  policy->Enable(preset->GetSelection() != unlimitedIndex);
  warnings->Enable(policy->IsEnabled());
}

void CachePreferencesPage::LoadPreferences(const IGuiPreferencesService &prefs) {
  const auto limits = CacheService::ReadLimits(prefs);
  applied = limits;
  const int mib = static_cast<int>(limits.bytes / CacheService::MiB);
  const auto match = std::find(sizes.begin(), sizes.end(), mib);
  preset->SetSelection(mib ? static_cast<int>(match - sizes.begin()) : unlimitedIndex);
  custom->SetValue(mib ? mib : 5120);
  policy->SetSelection(static_cast<int>(limits.policy));
  warnings->SetValue(limits.warnings);
  UpdateControls();
  RefreshSize();
}

void CachePreferencesPage::ApplyPreferences(IGuiPreferencesService &prefs) {
  const auto selection = preset->GetSelection();
  const int mib = selection == unlimitedIndex ? 0 :
                  selection == customIndex ? custom->GetValue() : sizes.at(selection);
  CacheService::WriteLimits(prefs, {mib * CacheService::MiB,
      static_cast<CacheService::Policy>(policy->GetSelection()), warnings->GetValue()});
}

void CachePreferencesPage::CommitLimits(const IGuiPreferencesService &prefs) {
  const auto limits = CacheService::ReadLimits(prefs);
  if (limits.bytes == applied.bytes && limits.policy == applied.policy &&
      limits.warnings == applied.warnings) return;
  applied = limits;
  CacheService::Configure(limits);
  if (clear->IsEnabled()) RefreshSize();
}

void CachePreferencesPage::RefreshSize() {
  task.StartTask(Observe(CacheService::RequestStatistics()),
      [this](const CacheService::Result &statistics) {
    const auto size = wxFileName::GetHumanReadableSize(wxULongLong(statistics.bytes));
    sizeLabel->SetLabel(wxString::Format(
        statistics.Succeeded() ? _("Total cache size: %s")
                               : _("Total cache size: %s (some files could not be read)"), size));
    Layout();
  });
}

void CachePreferencesPage::ClearCache() {
  if (wxMessageBox(
          _("Clear all Perastage caches? Geometry will be regenerated and the GDTF catalog will be downloaded again when online. Your settings, libraries and projects will be preserved."),
          _("Clear Cache"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
    return;
  clear->Disable();
  task.StartTask(Observe(CacheService::RequestClear()),
      [this](const CacheService::Result &result) {
    clear->Enable();
    if (!result.Succeeded()) {
      wxString details;
      for (const auto &error : result.errors)
        details += wxString::FromUTF8(error) + "\n";
      wxMessageBox(wxString::Format(
          _("Some cache contents could not be cleared:\n%s"), details),
          _("Clear Cache"), wxOK | wxICON_WARNING, this);
    }
    RefreshSize();
  });
}

void CachePreferencesPage::OpenFolder() {
  if (!CacheService::EnsureDirectories() ||
      !wxLaunchDefaultApplication(wxString::FromUTF8(
          PathUtils::PathToUtf8(AppPaths::GetCacheRoot()))))
    wxMessageBox(_("The cache folder could not be opened."), _("Cache"),
                 wxOK | wxICON_WARNING, this);
}
