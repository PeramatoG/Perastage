#include "preferences/gdtf_preferences_page.h"
#include "guiconfigservices.h"
#include "gdtf_matching_policy.h"
#include <wx/stattext.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/radiobut.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/statline.h>
#include <wx/textctrl.h>
#include "preferences/gdtf_credentials_panel.h"

GdtfPreferencesPage::GdtfPreferencesPage(wxWindow *parent)
    : PreferencesPage(parent) {
  auto *gdtfSizer = new wxBoxSizer(wxVERTICAL);
  gdtfCredentialsPanel = new GdtfCredentialsPanel(this);
  gdtfSizer->Add(gdtfCredentialsPanel, 0, wxEXPAND);
  auto *grid = new wxFlexGridSizer(2, FromDIP(6), FromDIP(10));
  grid->AddGrowableCol(1);
  auto add = [&](int i, const wxString &label, const wxArrayString &values) {
    grid->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    choices[i] = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, values);
    grid->Add(choices[i], 1, wxEXPAND);
  };
  add(0, _("Revision priority"), {_("Latest compatible"), _("Prefer manufacturer"),
                                  _("Manufacturer only"), _("Highest rating")});
  add(1, _("Matching"), {_("Strict"), _("Balanced"), _("Extended suggestions")});
  add(2, _("Review"), {_("Automatic when safe"), _("Ask when uncertain"), _("Always review")});
  add(3, _("Result detail"), {_("Compact"), _("Standard"), _("Detailed")});
  gdtfSizer->Add(grid, 0, wxALL | wxEXPAND, FromDIP(10));
  preselect = new wxCheckBox(this, wxID_ANY, _("Preselect and apply best matches requiring review"));
  gdtfSizer->Add(preselect, 0, wxALL, FromDIP(10));
  remember = new wxCheckBox(this, wxID_ANY, _("Remember confirmed mappings on project save"));
  gdtfSizer->Add(remember, 0, wxALL, FromDIP(10));
  infer = new wxCheckBox(this, wxID_ANY, _("Infer compatible DMX modes"));
  refresh = new wxCheckBox(this, wxID_ANY, _("Refresh the catalog on every MVR download request"));
  gdtfSizer->Add(infer, 0, wxALL, FromDIP(10));
  gdtfSizer->Add(refresh, 0, wxALL, FromDIP(10));
  SetSizer(gdtfSizer);

  PrepareLayout();
}

void GdtfPreferencesPage::LoadPreferences(const IGuiPreferencesService &cfg) {
  const auto policy = mvr::gdtf_catalog_matcher::ReadPolicy(cfg);
  choices[0]->SetSelection(static_cast<int>(policy.priority));
  choices[1]->SetSelection(static_cast<int>(policy.acceptance));
  choices[2]->SetSelection(static_cast<int>(policy.review));
  choices[3]->SetSelection(static_cast<int>(policy.detail));
  preselect->SetValue(policy.preselect);
  remember->SetValue(policy.remember);
  infer->SetValue(policy.infer);
  refresh->SetValue(policy.refresh);
  gdtfCredentialsPanel->LoadCredentials();
}

void GdtfPreferencesPage::ApplyPreferences(IGuiPreferencesService &cfg) {
  using namespace mvr::gdtf_catalog_matcher;
  for (size_t i = 0; i < 4; ++i)
    cfg.SetValue(keys[i], std::to_string(choices[i]->GetSelection()));
  cfg.SetValue(keys[4], remember->GetValue() ? "1" : "0");
  cfg.SetValue(keys[5], infer->GetValue() ? "1" : "0");
  cfg.SetValue(keys[7], preselect->GetValue() ? "1" : "0");
  cfg.SetValue(keys[6], refresh->GetValue() ? "1" : "0");
  gdtfCredentialsPanel->ApplyCredentials();
}
