#include "layout_content_dialog.h"
#include "organization/position_identity.h"
#include "layer_identity.h"
#include <unordered_set>
#include <map>
#include <wx/checklst.h>
#include <wx/wx.h>

namespace {
using Filter = layouts::LayoutContentFilter;
using Keys = std::vector<std::string>;
struct Section {
  wxString name;
  Keys Filter::*field;
  std::map<std::string, wxString> entries;
};

std::vector<Section> BuildSections(const MvrScene &scene, const Filter &draft) {
  std::vector<Section> sections{
      {_("Layers"), &Filter::hiddenLayers, {}},
      {_("Classes"), &Filter::classes, {}},
      {_("Groups"), &Filter::groups, {}},
      {_("Hang Positions"), &Filter::positions, {}},
      {_("Legacy positions"), &Filter::legacyPositions, {}},
      {_("Fixture types"), &Filter::hiddenFixtureTypes, {}},
      {_("Object categories"), &Filter::categories,
       {{"Fixture", _("Fixtures")}, {"Truss", _("Trusses")}, {"Support", _("Supports")},
        {"SceneObject", _("Scene objects")}, {"VideoScreen", _("Video Screens")},
        {"Projector", _("Projectors")}, {"FocusPoint", _("Focus Points")},
        {"Dimension", _("Dimensions")}}}};
  for (int i : {1, 2, 3}) sections[i].entries[""] = _("Unassigned");
  for (const auto &[id, layer] : scene.layers)
    sections[0].entries[id] = wxString::FromUTF8(layer.name);
  for (const auto &[id, cls] : scene.classes)
    sections[1].entries[id] = wxString::FromUTF8(cls.name.value_or(""));
  for (const auto &[id, group] : scene.groupObjects)
    sections[2].entries[id] = wxString::FromUTF8(group.name);
  for (const auto &[id, name] : scene.positions)
    sections[3].entries[id] = wxString::FromUTF8(name);
  using namespace perastage::organization;
  const PositionIndex positions(scene);
  auto legacy = [&](const auto &objects) {
    for (const auto &[id, object] : objects) {
      auto key = positions.For(object);
      if (key.state == PositionState::LegacyLabel)
        sections[4].entries[key.value] = wxString::FromUTF8(key.value);
    }
  };
  legacy(scene.fixtures);
  legacy(scene.trusses);
  legacy(scene.supports);
  for (const auto &[id, fixture] : scene.fixtures)
    sections[5].entries[fixture.typeName] = fixture.typeName.empty()
        ? _("Unassigned") : wxString::FromUTF8(fixture.typeName);
  for (auto &section : sections) {
    DefinitionIdentityLabels labels;
    for (const auto &[id, label] : section.entries) labels.Add(id, label.utf8_string());
    for (auto &[id, label] : section.entries)
      if (!id.empty() && (label.empty() || labels.NameIsDuplicate(label.utf8_string())))
        label += " [" + wxString::FromUTF8(labels.Disambiguator(id)) + "]";
    for (const auto &id : draft.*section.field)
      if (!section.entries.contains(id))
        section.entries[id] = wxString::Format(_("Missing: %s"), wxString::FromUTF8(id));
  }
  return sections;
}
} // namespace

bool EditLayoutContent(wxWindow *parent, const MvrScene &scene, Filter &filter) {
  Filter draft = filter;
  const auto sections = BuildSections(scene, draft);
  wxDialog dialog(parent, wxID_ANY, _("Content filters"), wxDefaultPosition,
                  wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  auto *box = new wxBoxSizer(wxVERTICAL);
  auto *category = new wxChoice(&dialog, wxID_ANY);
  for (const auto &section : sections) category->Append(section.name);
  category->SetSelection(0);
  auto *search = new wxTextCtrl(&dialog, wxID_ANY);
  search->SetHint(_("Search"));
  auto *list = new wxCheckListBox(&dialog, wxID_ANY, wxDefaultPosition,
                                  dialog.FromDIP(wxSize(390, 285)));
  auto *buttons = new wxBoxSizer(wxHORIZONTAL);
  auto *include = new wxButton(&dialog, wxID_ANY, _("Include all"));
  auto *exclude = new wxButton(&dialog, wxID_ANY, _("Exclude all"));
  auto *reset = new wxButton(&dialog, wxID_ANY, _("Reset filters"));
  for (auto *button : {include, exclude, reset}) buttons->Add(button, 0, wxRIGHT, 5);
  box->Add(category, 0, wxEXPAND | wxALL, 8);
  box->Add(search, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
  box->Add(list, 1, wxEXPAND | wxALL, 8);
  box->Add(buttons, 0, wxALL, 8);
  box->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 8);
  dialog.SetSizerAndFit(box);
  Keys ids;
  auto current = [&]() -> const Section & { return sections.at(category->GetSelection()); };
  auto rebuild = [&] {
    list->Freeze();
    list->Clear();
    ids.clear();
    const auto &values = draft.*current().field;
    const std::unordered_set<std::string> hidden(values.begin(), values.end());
    const auto query = search->GetValue().Lower();
    for (const auto &[id, name] : current().entries) {
      if (!name.Lower().Contains(query)) continue;
      ids.push_back(id);
      list->Check(list->Append(name), !hidden.contains(id));
    }
    list->Thaw();
  };
  category->Bind(wxEVT_CHOICE, [&](wxCommandEvent &) {
    search->ChangeValue({});
    rebuild();
  });
  search->Bind(wxEVT_TEXT, [&](wxCommandEvent &) { rebuild(); });
  list->Bind(wxEVT_CHECKLISTBOX, [&](wxCommandEvent &event) {
    auto &hidden = draft.*current().field;
    const auto &id = ids.at(event.GetInt());
    std::erase(hidden, id);
    if (!list->IsChecked(event.GetInt())) hidden.push_back(id);
  });
  include->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
    (draft.*current().field).clear();
    rebuild();
  });
  exclude->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
    auto &hidden = draft.*current().field;
    hidden.clear();
    for (const auto &[id, name] : current().entries) hidden.push_back(id);
    rebuild();
  });
  reset->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { draft = {}; rebuild(); });
  rebuild();
  if (dialog.ShowModal() != wxID_OK) return false;
  for (const auto &section : sections) {
    auto &result = draft.*section.field;
    auto original = filter.*section.field;
    if (result == original) continue;
    std::ranges::sort(original);
    std::ranges::sort(result);
    if (result == original) result = filter.*section.field;
  }
  filter = std::move(draft);
  return true;
}
