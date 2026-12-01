// This file is part of Perastage. License: GPL-3.0-or-later.
#include "table_presentation_editor.h"

#include "guiconfigservices.h"
#include "properties/scene_properties.h"
#include "scene_table_columns.h"
#include "table_presentation_preferences.h"

#include <algorithm>
#include <wx/button.h>
#include <wx/checklst.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/intl.h>
#include <wx/listbox.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/srchctrl.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textdlg.h>
#include <wx/wrapsizer.h>

namespace gui::scene_tables {
using namespace perastage::tables;
namespace {
wxString Category(const Column &column) {
  using perastage::query::Category;
  const auto *property = perastage::query::FindProperty(column.property);
  if (!property)
    return {};
  switch (property->category) {
  case Category::Identity: return _("Identity");
  case Category::Organization: return _("Organization");
  case Category::Transform: return _("Transform");
  case Category::Resource: return _("Resources");
  case Category::Patch: return _("Patch");
  case Category::Physical: return _("Technical");
  case Category::Appearance: return _("Appearance");
  }
  return {};
}

bool Ask(wxWindow *parent, const wxString &message) {
  return wxMessageBox(message, _("Table presets"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, parent) == wxYES;
}

wxString NameError(PresetNameResult result) {
  switch (result) {
  case PresetNameResult::Accepted: return {};
  case PresetNameResult::Invalid: return _("Enter a preset name of 1 to 64 characters.");
  case PresetNameResult::Duplicate: return _("That preset name is already in use.");
  case PresetNameResult::Reserved: return _("That name is reserved for a built-in preset.");
  case PresetNameResult::Limit: return _("Delete a custom preset to make room for a new one.");
  }
  return {};
}
} // namespace

std::vector<PresetChoice> PresetChoices(const perastage::tables::Schema &schema,
                                       const TablePresentation &table) {
  std::vector<PresetChoice> choices;
  if (HasWorkingChanges(schema, table))
    choices.push_back({std::string(kCustomWorking), _("Custom")});
  for (const auto &preset : FactoryPresets(schema))
    choices.push_back({std::string(preset.id), wxGetTranslation(wxString::FromUTF8(preset.label))});
  for (const auto &preset : table.customPresets)
    choices.push_back({preset.id, wxString::Format(_("User preset (%s)"), wxString::FromUTF8(preset.name))});
  return choices;
}

TablePresentationEditor::TablePresentationEditor(wxWindow *parent, bool chooseTable)
    : wxPanel(parent, wxID_ANY) {
  SetName("TablePresentationEditor");
  auto *root = new wxBoxSizer(wxVERTICAL);
  auto *selectors = new wxFlexGridSizer(2, FromDIP(6), FromDIP(8));
  selectors->AddGrowableCol(1);
  auto makeChoice = [&](const wxString &label, const char *name) {
    selectors->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto *choice = new wxChoice(this, wxID_ANY);
    choice->SetName(name);
    choice->SetToolTip(label);
    selectors->Add(choice, 1, wxEXPAND);
    return choice;
  };
  if (chooseTable) {
    tableChoice = makeChoice(_("Table"), "tablePresentationTable");
    for (const auto &schema : Registry())
      tableChoice->Append(Title(schema.id));
    tableChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent &event) {
      tableIndex = event.GetSelection();
      search->ChangeValue(wxString{});
      RefreshControls();
    });
  }
  presetChoice = makeChoice(_("Preset"), "tablePresentationPreset");
  presetChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent &event) { ChangePreset(event.GetSelection()); });
  root->Add(selectors, 0, wxEXPAND | wxBOTTOM, FromDIP(8));

  search = new wxSearchCtrl(this, wxID_ANY);
  search->SetName("tablePresentationSearch");
  search->SetDescriptiveText(_("Find columns"));
  search->SetToolTip(_("Find columns"));
  root->Add(search, 0, wxEXPAND | wxBOTTOM, FromDIP(6));
  search->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { RefreshControls(SelectedColumn()); });

  auto *lists = new wxBoxSizer(wxHORIZONTAL);
  auto *columnGroup = new wxStaticBoxSizer(wxVERTICAL, this, _("Columns in display order"));
  columns = new wxCheckListBox(columnGroup->GetStaticBox(), wxID_ANY);
  columns->SetName("tablePresentationColumns");
  columns->SetMinSize(FromDIP(wxSize(220, 150)));
  columnGroup->Add(columns, 1, wxEXPAND | wxALL, FromDIP(5));
  columns->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent &event) { ToggleColumn(event.GetInt()); });
  columns->Bind(wxEVT_LISTBOX, [this](wxCommandEvent &) { RefreshSelectedColumn(); });
  lists->Add(columnGroup, 3, wxEXPAND | wxRIGHT, FromDIP(8));
  auto *previewGroup = new wxStaticBoxSizer(wxVERTICAL, this, _("Visible headers"));
  preview = new wxListBox(previewGroup->GetStaticBox(), wxID_ANY);
  preview->SetName("tablePresentationVisibleHeaders");
  preview->SetMinSize(FromDIP(wxSize(115, 150)));
  previewGroup->Add(preview, 1, wxEXPAND | wxALL, FromDIP(5));
  lists->Add(previewGroup, 2, wxEXPAND);
  root->Add(lists, 1, wxEXPAND | wxBOTTOM, FromDIP(8));

  auto makeButton = [&](wxSizer &sizer, const wxString &label, auto action) {
    auto *button = new wxButton(this, wxID_ANY, label);
    button->Bind(wxEVT_BUTTON, [action](wxCommandEvent &) { action(); });
    sizer.Add(button, 0, wxALIGN_CENTER_VERTICAL);
    return button;
  };
  auto *geometry = new wxWrapSizer(wxHORIZONTAL);
  up = makeButton(*geometry, _("Up"), [this] { MoveColumn(-1); });
  down = makeButton(*geometry, _("Down"), [this] { MoveColumn(1); });
  geometry->AddSpacer(FromDIP(10));
  geometry->Add(new wxStaticText(this, wxID_ANY, _("Width (DIP)")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(4));
  width = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition,
                         wxDefaultSize, wxSP_ARROW_KEYS, kMinWidth, kMaxWidth);
  width->SetMinSize(FromDIP(wxSize(100, -1)));
  width->SetName("tablePresentationWidth");
  width->SetToolTip(wxString::Format(_("Column width from %d to %d logical pixels."), kMinWidth, kMaxWidth));
  geometry->Add(width, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(4));
  width->Bind(wxEVT_TEXT, [this](wxCommandEvent &event) {
    long value = 0;
    if (event.GetString().ToLong(&value) && value >= kMinWidth && value <= kMaxWidth)
      SetWidth(static_cast<int>(value));
  });
  width->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &event) { SetWidth(event.GetValue()); });
  resetWidth = makeButton(*geometry, _("Default width"), [this] { SetWidth({}); RefreshSelectedColumn(); });
  root->Add(geometry, 0, wxEXPAND | wxBOTTOM, FromDIP(8));

  auto *actions = new wxGridSizer(2, 3, FromDIP(4), FromDIP(4));
  saveAs = makeButton(*actions, _("Save As..."), [this] { NamePreset(); });
  duplicateButton = makeButton(*actions, _("Duplicate"), [this] { NamePreset(true); });
  renameButton = makeButton(*actions, _("Rename"), [this] { NamePreset(false, true); });
  update = makeButton(*actions, _("Update preset"), [this] { UpdatePreset(); });
  remove = makeButton(*actions, _("Delete"), [this] { DeletePreset(); });
  reset = makeButton(*actions, _("Reset to Defaults"), [this] { ResetPreset(); });
  root->Add(actions, 0, wxEXPAND | wxBOTTOM, FromDIP(6));
  status = new wxStaticText(this, wxID_ANY, " ", wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
  status->SetMinSize(FromDIP(wxSize(300, 32)));
  root->Add(status, 0, wxEXPAND);
  SetSizer(root);
}

void TablePresentationEditor::Load(const IGuiPreferencesService &service, std::optional<Id> table) {
  preferences = &service;
  if (table) {
    const auto schemas = Registry();
    tableIndex = std::ranges::find(schemas, *table, &perastage::tables::Schema::id) - schemas.begin();
  }
  original = ReadTablePreferences(service);
  draft = original;
  if (tableChoice)
    tableChoice->SetSelection(tableIndex);
  RefreshControls();
}

bool TablePresentationEditor::Stage(IGuiPreferencesService &service) const {
  return StageTablePreferences(service, original, draft);
}

bool TablePresentationEditor::Save(IGuiPreferencesService &service) const {
  return CommitTablePreferences(service, original, draft);
}

const perastage::tables::Schema &TablePresentationEditor::Schema() const {
  return Registry()[tableIndex];
}

TablePresentation &TablePresentationEditor::Current() { return draft.For(Schema()); }

std::string TablePresentationEditor::SelectedColumn() const {
  const auto index = columns->GetSelection();
  return index == wxNOT_FOUND ? std::string() : displayedColumns[index];
}

void TablePresentationEditor::RefreshControls(std::string_view selected) {
  if (!preferences)
    return;
  const std::string selectedId(selected);
  const auto &schema = Schema();
  const auto filter = search->GetValue().Lower();
  const auto labels = Labels(schema.id,
      Units::ParseDistanceUnitSystem(preferences->GetValue("ui_distance_unit_system")),
      Units::ParseWeightUnitSystem(preferences->GetValue("ui_weight_unit_system")));
  columns->Freeze();
  columns->Clear();
  displayedColumns.clear();
  for (const auto &entry : Current().working) {
    const auto *column = FindColumn(schema, entry.id);
    if (!column)
      continue;
    const auto category = Category(*column);
    const auto label = labels[column->modelIndex];
    if (!filter.empty() && !label.Lower().Contains(filter) && !category.Lower().Contains(filter))
      continue;
    const auto row = columns->Append(category.empty() ? label : wxString::Format(_("%s (%s)"), label, category));
    displayedColumns.push_back(entry.id);
    columns->Check(row, entry.visible);
    if (entry.id == selectedId)
      columns->SetSelection(row);
  }
  if (columns->GetSelection() == wxNOT_FOUND && !displayedColumns.empty())
    columns->SetSelection(0);
  columns->Thaw();
  columns->Enable(!draft.readOnly);
  RefreshPresetChoice();
  RefreshSelectedColumn();
  RefreshPreview();
  RefreshActions();
  if (draft.readOnly)
    SetStatus(_("These settings were saved by an unsupported version."));
  else if (HasWorkingChanges(schema, Current()))
    SetStatus(_("Custom working layout. Switching presets replaces these edits."));
  else
    SetStatus(wxString{});
}

void TablePresentationEditor::RefreshPresetChoice() {
  const auto &current = Current();
  const auto active = HasWorkingChanges(Schema(), current) ? kCustomWorking : std::string_view(current.activePreset);
  presets = PresetChoices(Schema(), current);
  presetChoice->Clear();
  for (const auto &preset : presets) {
    const auto index = presetChoice->Append(preset.label);
    if (preset.id == active)
      presetChoice->SetSelection(index);
  }
  presetChoice->Enable(!draft.readOnly);
}

void TablePresentationEditor::RefreshPreview() {
  const auto labels = Labels(Schema().id,
      Units::ParseDistanceUnitSystem(preferences->GetValue("ui_distance_unit_system")),
      Units::ParseWeightUnitSystem(preferences->GetValue("ui_weight_unit_system")));
  preview->Freeze();
  preview->Clear();
  for (const auto &entry : Current().working)
    if (const auto *column = FindColumn(Schema(), entry.id); column && entry.visible)
      preview->Append(labels[column->modelIndex]);
  preview->Thaw();
}

void TablePresentationEditor::RefreshSelectedColumn() {
  const auto selected = SelectedColumn();
  const auto *field = FindColumn(Schema(), selected);
  const auto &working = Current().working;
  const auto setting = std::ranges::find(working, selected, &ColumnSetting::id);
  const bool enabled = field && setting != working.end() && !draft.readOnly;
  width->Enable(enabled);
  resetWidth->Enable(enabled && setting->width.has_value());
  up->Enable(enabled && setting != working.begin());
  down->Enable(enabled && std::next(setting) != working.end() && FindColumn(Schema(), std::next(setting)->id));
  if (enabled) {
    filling = true;
    width->SetValue(setting->width.value_or(field->width));
    filling = false;
  }
}

void TablePresentationEditor::RefreshActions() {
  const auto &current = Current();
  const bool named = FindCustomPreset(current, current.activePreset);
  const bool canCreate = !draft.readOnly && current.customPresets.size() < kCustomPresetLimit;
  saveAs->Enable(canCreate);
  duplicateButton->Enable(canCreate);
  if (!draft.readOnly && !canCreate) {
    const auto tip = NameError(PresetNameResult::Limit);
    saveAs->SetToolTip(tip);
    duplicateButton->SetToolTip(tip);
  } else {
    saveAs->UnsetToolTip();
    duplicateButton->UnsetToolTip();
  }
  renameButton->Enable(!draft.readOnly && named);
  update->Enable(!draft.readOnly && named && HasWorkingChanges(Schema(), current));
  remove->Enable(!draft.readOnly && named);
  reset->Enable(!draft.readOnly && (current.activePreset != kDefaultPreset ||
                                  HasWorkingChanges(Schema(), current)));
}

void TablePresentationEditor::SetStatus(const wxString &message) {
  status->SetLabel(message.empty() ? wxString(" ") : message);
  status->Wrap(std::max(FromDIP(290), GetClientSize().x));
}

void TablePresentationEditor::ToggleColumn(int row) {
  if (draft.readOnly || row < 0 || static_cast<std::size_t>(row) >= displayedColumns.size())
    return;
  const auto id = displayedColumns[row];
  const bool visible = columns->IsChecked(row);
  if (!SetColumnVisible(Schema(), Current(), id, visible)) {
    columns->Check(row, !visible);
    const auto message = Schema().row == Row::Layer && id == "layer.name"
        ? _("The layer name must remain visible.")
        : _("Keep at least one column visible.");
    SetStatus(message);
    return;
  }
  RefreshControls(id);
}

void TablePresentationEditor::MoveColumn(int direction) {
  if (draft.readOnly)
    return;
  const auto id = SelectedColumn();
  auto &working = Current().working;
  const auto it = std::ranges::find(working, id, &ColumnSetting::id);
  if (it == working.end() || (direction < 0 && it == working.begin()) ||
      (direction > 0 && (std::next(it) == working.end() || !FindColumn(Schema(), std::next(it)->id))))
    return;
  std::iter_swap(it, it + direction);
  RefreshControls(id);
}

void TablePresentationEditor::SetWidth(std::optional<int> value) {
  if (filling || draft.readOnly)
    return;
  const auto id = SelectedColumn();
  auto &working = Current().working;
  const auto it = std::ranges::find(working, id, &ColumnSetting::id);
  if (it == working.end() || it->width == value)
    return;
  it->width = value;
  resetWidth->Enable(value.has_value());
  RefreshPresetChoice();
  RefreshActions();
  SetStatus(HasWorkingChanges(Schema(), Current()) ?
            _("Custom working layout. Switching presets replaces these edits.") : wxString{});
}

void TablePresentationEditor::ChangePreset(int row) {
  if (draft.readOnly || row < 0 || static_cast<std::size_t>(row) >= presets.size())
    return;
  const auto id = presets[row].id;
  if (ApplyPreset(Schema(), Current(), id))
    RefreshControls(SelectedColumn());
}

bool TablePresentationEditor::NamePreset(bool duplicate, bool rename) {
  if (draft.readOnly || (!rename && Current().customPresets.size() >= kCustomPresetLimit))
    return false;
  auto &current = Current();
  const auto *named = FindCustomPreset(current, current.activePreset);
  if (rename && !named)
    return false;
  wxString value = rename ? wxString::FromUTF8(named->name) : wxString{};
  const auto renameId = rename ? named->id : std::string{};
  std::vector<std::string> reserved{std::string(_("Custom").ToUTF8())};
  for (const auto &preset : FactoryPresets(Schema()))
    reserved.emplace_back(wxGetTranslation(wxString::FromUTF8(preset.label)).ToUTF8());

  for (;;) {
    wxTextEntryDialog dialog(this, _("Preset name"), rename ? _("Rename") : _("Save As..."), value);
    if (dialog.ShowModal() != wxID_OK)
      return false;
    value = dialog.GetValue();
    auto candidate = current;
    if (duplicate)
      ApplyPreset(Schema(), candidate, candidate.activePreset);
    const auto result = SaveNamedPreset(Schema(), candidate,
        std::string(value.ToUTF8()), renameId, reserved);
    if (result == PresetNameResult::Accepted) {
      current = std::move(candidate);
      RefreshControls(SelectedColumn());
      return true;
    }
    wxMessageBox(NameError(result), _("Table presets"), wxOK | wxICON_WARNING, this);
  }
}

void TablePresentationEditor::DeletePreset() {
  if (!draft.readOnly && Ask(this, _("Delete this saved preset?"))) {
    DeleteCustomPreset(Current(), Current().activePreset);
    RefreshControls(SelectedColumn());
  }
}

void TablePresentationEditor::UpdatePreset() {
  if (!draft.readOnly && Ask(this, _("Replace the saved preset with the current columns?"))) {
    UpdateCustomPreset(Current(), Current().activePreset);
    RefreshControls(SelectedColumn());
  }
}

void TablePresentationEditor::ResetPreset() {
  if (!draft.readOnly) {
    ApplyPreset(Schema(), Current(), kDefaultPreset);
    RefreshControls();
  }
}

void TablePresentationEditor::UseCurrentWidths(ColumnLayout layout) {
  if (!draft.readOnly && !layout.empty()) {
    Current().working = NormalizeLayout(Schema(), layout);
    RefreshControls();
  }
}

bool ShowTablePresentationEditor(wxWindow *parent, IGuiPreferencesService &preferences,
                                 Id table, EditorAction action, ColumnLayout nativeWidths) {
  wxDialog dialog(parent, wxID_ANY, action == EditorAction::Manage ? _("Manage Presets...") : _("Configure Columns..."),
                  wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  auto *sizer = new wxBoxSizer(wxVERTICAL);
  auto *editor = new TablePresentationEditor(&dialog, false);
  editor->Load(preferences, table);
  editor->UseCurrentWidths(std::move(nativeWidths));
  sizer->Add(editor, 1, wxALL | wxEXPAND, dialog.FromDIP(12));
  sizer->Add(dialog.CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, dialog.FromDIP(8));
  dialog.SetSizerAndFit(sizer);
  dialog.SetMinSize(dialog.FromDIP(wxSize(540, 450)));
  dialog.SetSize(dialog.FromDIP(wxSize(600, 510)));
  dialog.CentreOnParent();
  auto apply = [&] {
    if (!editor->Save(preferences)) {
      wxMessageBox(_("Could not save table preferences."), _("Preferences"), wxOK | wxICON_ERROR, &dialog);
      return;
    }
    dialog.EndModal(wxID_OK);
  };
  dialog.Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { apply(); }, wxID_OK);
  if (action == EditorAction::SaveAs)
    dialog.CallAfter([&] {
      if (editor->NamePreset())
        apply();
      else
        dialog.EndModal(wxID_CANCEL);
    });
  return dialog.ShowModal() == wxID_OK;
}
} // namespace gui::scene_tables
