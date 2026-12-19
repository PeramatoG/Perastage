#include "preferences/rider_import_preferences_page.h"
#include "guiconfigservices.h"
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/radiobut.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/statline.h>
#include <wx/textctrl.h>
#include "units/units.h"

RiderImportPreferencesPage::RiderImportPreferencesPage(wxWindow *parent)
    : PreferencesPage(parent) {
  wxBoxSizer *riderSizer = new wxBoxSizer(wxVERTICAL);
  autopatchCheck =
      new wxCheckBox(this, wxID_ANY, _("Auto patch after import"));
  riderSizer->Add(autopatchCheck, 0, wxALL, 10);
  layerPosRadio = new wxRadioButton(
      this, wxID_ANY, _("Auto-create layers by position"),
      wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
  layerTypeRadio = new wxRadioButton(this, wxID_ANY,
                                     _("Auto-create layers by fixture type"));
  riderSizer->Add(layerPosRadio, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
  riderSizer->Add(layerTypeRadio, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
  auto *grid = new wxFlexGridSizer(4, FromDIP(5), FromDIP(10));
  grid->AddSpacer(1);
  for (auto &label : headers) {
    label = new wxStaticText(this, wxID_ANY, {});
    grid->Add(label, 0, wxALIGN_CENTER_HORIZONTAL);
  }
  for (int i = 0; i < 6; ++i) {
    const auto row = wxString::Format("LX%d", i + 1);
    grid->Add(new wxStaticText(this, wxID_ANY, row), 0, wxALIGN_CENTER_VERTICAL);
    for (auto **field : {&lxHeightCtrls[i], &lxPosCtrls[i], &lxMarginCtrls[i]}) {
      *field = new wxTextCtrl(this, wxID_ANY, {}, wxDefaultPosition, FromDIP(wxSize(106, -1)));
      grid->Add(*field, 0, wxEXPAND);
    }
  }
  riderSizer->Add(grid, 0, wxALL, FromDIP(10));
  SetSizer(riderSizer);

  PrepareLayout();
}

void RiderImportPreferencesPage::LoadPreferences(const IGuiPreferencesService &cfg) {
  auto autoVal = cfg.GetValue("rider_autopatch");
  autopatchCheck->SetValue(!autoVal || *autoVal != "0");
  auto modeVal = cfg.GetValue("rider_layer_mode");
  bool byType = modeVal && *modeVal == "type";
  layerTypeRadio->SetValue(byType);
  layerPosRadio->SetValue(!byType);
  const auto riderDistanceUnit =
      Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
  displayedDistanceUnit = riderDistanceUnit;
  for (int i = 0; i < 6; ++i) {
    lxHeightCtrls[i]->SetValue(wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
        cfg.GetFloat("rider_lx" + std::to_string(i + 1) + "_height") * 1000.0,
        displayedDistanceUnit, Units::ValueFormatContext::Label)));
    lxPosCtrls[i]->SetValue(wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
        cfg.GetFloat("rider_lx" + std::to_string(i + 1) + "_pos") * 1000.0,
        displayedDistanceUnit, Units::ValueFormatContext::Label)));
    lxMarginCtrls[i]->SetValue(wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
        cfg.GetFloat("rider_lx" + std::to_string(i + 1) + "_margin") * 1000.0,
        displayedDistanceUnit, Units::ValueFormatContext::Label)));
  }
  RefreshDistanceLabels();
}

void RiderImportPreferencesPage::ApplyPreferences(IGuiPreferencesService &cfg) {
  const auto distanceUnitSystem =
      displayedDistanceUnit;
  for (int i = 0; i < 6; ++i) {
    const auto heightMm = Units::ParseDistanceToMillimeters(
        std::string(lxHeightCtrls[i]->GetValue().ToUTF8()), distanceUnitSystem);
    const double v = heightMm.has_value() ? (*heightMm / 1000.0) : 0.0;
    cfg.SetFloat("rider_lx" + std::to_string(i + 1) + "_height",
                 static_cast<float>(v));
    const auto posMm = Units::ParseDistanceToMillimeters(
        std::string(lxPosCtrls[i]->GetValue().ToUTF8()), distanceUnitSystem);
    const double p = posMm.has_value() ? (*posMm / 1000.0) : 0.0;
    cfg.SetFloat("rider_lx" + std::to_string(i + 1) + "_pos",
                 static_cast<float>(p));
    const auto marginMm = Units::ParseDistanceToMillimeters(
        std::string(lxMarginCtrls[i]->GetValue().ToUTF8()), distanceUnitSystem);
    const double m = marginMm.has_value() ? (*marginMm / 1000.0) : 0.0;
    cfg.SetFloat("rider_lx" + std::to_string(i + 1) + "_margin",
                 static_cast<float>(m));
  }

  cfg.SetValue("rider_autopatch", autopatchCheck->GetValue() ? "1" : "0");
  cfg.SetValue("rider_layer_mode",
               layerTypeRadio->GetValue() ? "type" : "position");
}

void RiderImportPreferencesPage::RefreshDistanceLabels() {
  const auto unitSystem = displayedDistanceUnit;
  const wxString unitSuffix =
      wxString::FromUTF8(Units::DistanceUnitSuffix(unitSystem));
  headers[0]->SetLabel(wxString::Format(_("Height (%s)"), unitSuffix));
  headers[1]->SetLabel(wxString::Format(_("Position (%s)"), unitSuffix));
  headers[2]->SetLabel(wxString::Format(_("Margin (%s)"), unitSuffix));
  for (size_t i = 0; i < lxHeightCtrls.size(); ++i) {
    const auto row = wxString::Format("LX%d ", static_cast<int>(i + 1));
    lxHeightCtrls[i]->SetName(row + headers[0]->GetLabel());
    lxPosCtrls[i]->SetName(row + headers[1]->GetLabel());
    lxMarginCtrls[i]->SetName(row + headers[2]->GetLabel());
  }
  Layout();
}

void RiderImportPreferencesPage::SetDistanceUnit(Units::DistanceUnitSystem unit) {
  if (unit == displayedDistanceUnit)
    return;
  auto convert = [&](wxTextCtrl *control) {
    const auto parsed = Units::ParseDistanceToMillimeters(
        std::string(control->GetValue().ToUTF8()), displayedDistanceUnit);
    if (parsed)
      control->ChangeValue(wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
          *parsed, unit, Units::ValueFormatContext::Label)));
  };
  for (int i = 0; i < 6; ++i) {
    convert(lxHeightCtrls[i]);
    convert(lxPosCtrls[i]);
    convert(lxMarginCtrls[i]);
  }
  displayedDistanceUnit = unit;
  RefreshDistanceLabels();
}
