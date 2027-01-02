#include "new_definition_dialog.h"
#include "configservices.h"
#include "units/units.h"
#include <wx/wx.h>
#include <cmath>
#include <limits>

namespace gui {
gdtf::DefinitionResult PromptForDefinition(wxWindow *parent) {
  UserPreferencesStore prefs;
  prefs.LoadUserConfig();
  const auto distance = Units::ParseDistanceUnitSystem(prefs.GetValue("ui_distance_unit_system"));
  const auto weight = Units::ParseWeightUnitSystem(prefs.GetValue("ui_weight_unit_system"));
  const auto unit = " (" + wxString::FromUTF8(Units::DistanceUnitSuffix(distance)) + ")";
  const wxString size = distance == Units::DistanceUnitSystem::Imperial ? "1" : "0.1";

  wxDialog dialog(parent, wxID_ANY, _("New GDTF..."));
  auto *layout = new wxBoxSizer(wxVERTICAL);
  auto *grid = new wxFlexGridSizer(2, 6, 12);
  grid->AddGrowableCol(1);
  layout->Add(grid, 1, wxALL | wxEXPAND, 12);
  auto row = [&](const wxString &label, wxWindow *control) {
    grid->Add(new wxStaticText(&dialog, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(control, 1, wxEXPAND);
  };
  auto input = [&](const wxString &label, const wxString &value = {}) {
    auto *field = new wxTextCtrl(&dialog, wxID_ANY, value);
    row(label, field);
    return field;
  };
  using Profile = gdtf::BasicProfile;
  struct Option { Profile profile; wxString label, name, offsets; };
  const Option options[] = {
      {Profile::Passive, _("Passive device"), "Generic Passive", _("No DMX channels")},
      {Profile::Dimmer, _("Generic 1ch Dimmer"), "Generic Dimmer", "1 Dimmer"},
      {Profile::DimmerRgb, _("Generic Dimmer + RGB"), "Generic Dimmer RGB",
       "1 Dimmer    2 ColorAdd_R    3 ColorAdd_G    4 ColorAdd_B"}};
  auto *profiles = new wxChoice(&dialog, wxID_ANY);
  for (const auto &option : options) profiles->Append(option.label);
  profiles->SetSelection(1);
  row(_("Starting profile"), profiles);
  auto *preview = new wxStaticText(&dialog, wxID_ANY, options[2].offsets);
  preview->SetMinSize(preview->GetBestSize());
  row(_("DMX offsets"), preview);
  preview->SetLabel(options[1].offsets);
  auto *maker = input(_("Manufacturer"), "Generic");
  auto *name = input(_("Name"), options[1].name);
  auto *shortName = input(_("Short name"), options[1].name);
  auto *longName = input(_("Long name"), options[1].name);
  auto *description = input(_("Description"));
  row(_("Geometry"), new wxStaticText(&dialog, wxID_ANY, _("Box (GDTF Cube)")));
  auto *length = input(_("Length") + unit, size);
  auto *width = input(_("Width") + unit, size);
  auto *height = input(_("Height") + unit, size);
  auto *mass = input(_("Weight") + " (" + wxString::FromUTF8(Units::WeightUnitSuffix(weight)) + ")");
  mass->SetHint(_("Unknown"));
  layout->Add(new wxStaticText(&dialog, wxID_ANY, _("Input power is unknown until wiring is defined.")),
              0, wxLEFT | wxRIGHT, 12);
  layout->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 12);
  dialog.SetSizerAndFit(layout);
  dialog.CentreOnParent();

  int previous = 1;
  profiles->Bind(wxEVT_CHOICE, [&](wxCommandEvent &) {
    const auto index = profiles->GetSelection();
    for (auto *field : {name, shortName, longName})
      if (field->GetValue() == options[previous].name) field->ChangeValue(options[index].name);
    preview->SetLabel(options[index].offsets);
    previous = index;
    dialog.Layout();
  });
  gdtf::DefinitionResult result;
  dialog.Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
    auto read = [](wxTextCtrl *field) {
      return field->GetValue().Trim().Trim(false).ToStdString(wxConvUTF8);
    };
    auto reject = [&](wxTextCtrl *field, const wxString &message) {
      wxMessageBox(message, dialog.GetTitle(), wxOK | wxICON_ERROR, &dialog);
      field->SetFocus();
      field->SelectAll();
    };
    for (auto *field : {maker, name})
      if (read(field).empty()) return reject(field, _("Enter a manufacturer and name."));
    gdtf::BasicRequest request;
    request.profile = options[profiles->GetSelection()].profile;
    request.manufacturer = read(maker);
    request.name = read(name);
    request.shortName = read(shortName);
    request.longName = read(longName);
    request.description = read(description);
    for (auto [field, value] : {std::pair{length, &request.lengthMm},
                                {width, &request.widthMm}, {height, &request.heightMm}}) {
      auto mm = Units::ParseDistanceToMillimeters(read(field), distance);
      if (!mm || !std::isfinite(*mm) || *mm <= 0)
        return reject(field, _("Enter a dimension greater than zero."));
      *value = *mm;
    }
    if (!read(mass).empty()) {
      auto kg = Units::ParseWeightToKilograms(read(mass), weight);
      if (!kg || !std::isfinite(*kg) || *kg < 0 || *kg > std::numeric_limits<float>::max())
        return reject(mass, _("Enter a non-negative weight or leave it blank."));
      request.weightKg = static_cast<float>(*kg);
    }
    result = gdtf::GenerateBasicDefinition(request);
    if (!result.session)
      return reject(name, _("Check the GDTF fields.") + "\n" + wxString::FromUTF8(result.error));
    dialog.EndModal(wxID_OK);
  }, wxID_OK);
  if (dialog.ShowModal() != wxID_OK) return {};
  return result;
}
} // namespace gui
