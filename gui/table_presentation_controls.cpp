// This file is part of Perastage. License: GPL-3.0-or-later.
#include "table_presentation_controls.h"

#include "columnutils.h"
#include "guiconfigservices.h"
#include "outline_icon.h"
#include "scene_table_columns.h"
#include "table_native_presentation.h"
#include "table_presentation_editor.h"
#include "table_presentation_preferences.h"

#include <algorithm>
#include <wx/choice.h>
#include <wx/headerctrl.h>
#include <wx/intl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/timer.h>

namespace gui::scene_tables {
using namespace perastage::tables;
namespace {

class PresentationControls : public wxPanel {
public:
  PresentationControls(wxDataViewListCtrl &table, Id id,
                       IGuiPreferencesService &preferences,
                       std::function<void()> beforeTransition);
  void RefreshIfOwned(const IGuiPreferencesService &service, PresentationSettings &settings);
  void Fit();

private:
  void Refresh(TablePresentation presentation, bool readOnly);
  void OnSelect(wxCommandEvent &event);
  void OnGear(wxCommandEvent &event);
  void OnResizeFinished(wxHeaderCtrlEvent &event);
  void OnColumnMoved(wxDataViewEvent &event);
  void OnSize(wxSizeEvent &event);
  void OnShow(wxShowEvent &event);
  void SaveNativeGesture(wxTimerEvent &event);
  bool SavePreset(std::string_view preset);
  void OpenEditor(EditorAction action);
  void Error();
  ColumnLayout CaptureCurrentWidths() const;

  wxDataViewListCtrl &table;
  const Schema &schema;
  IGuiPreferencesService &preferences;
  std::function<void()> beforeTransition;
  wxChoice *selector = nullptr;
  wxBitmapButton *gear = nullptr;
  wxTimer gestureTimer;
  std::vector<PresetChoice> choices;
  ColumnLayout applied;
  std::map<int, int> resized;
  bool orderChanged = false;
  bool applying = false;
  bool reorderable = false;
  bool nativeResize = false;
};

PresentationControls::PresentationControls(wxDataViewListCtrl &view, Id id,
      IGuiPreferencesService &prefs, std::function<void()> transition)
    : wxPanel(view.GetParent(), wxID_ANY), table(view), schema(GetSchema(id)),
      preferences(prefs), beforeTransition(std::move(transition)), gestureTimer(this),
      applied(NormalizeLayout(schema, {})) {
  SetName("TablePresentationControls");
  selector = new wxChoice(this, wxID_ANY);
  selector->SetName("tableQuickPreset");
  selector->SetToolTip(_("Table preset"));
  selector->SetMinSize(FromDIP(wxSize(84, -1)));
  gear = gui::CreateOutlineAction(this, wxID_ANY, _("Table settings"), "settings", wxART_LIST_VIEW);
  gear->SetLabel(_("Table settings"));
  auto *bar = new wxBoxSizer(wxHORIZONTAL);
  bar->Add(selector, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(5));
  bar->Add(gear, 0, wxALIGN_CENTER_VERTICAL);
  SetSizer(bar);

  for (auto *child : table.GetChildren()) {
    if (auto *header = wxDynamicCast(child, wxHeaderCtrl)) {
      nativeResize = true;
      header->Bind(wxEVT_HEADER_END_RESIZE, &PresentationControls::OnResizeFinished, this);
      break;
    }
  }
  reorderable = CanReorderNativeColumns(table);
  if (reorderable)
    table.Bind(wxEVT_DATAVIEW_COLUMN_REORDERED, &PresentationControls::OnColumnMoved, this);
  selector->Bind(wxEVT_CHOICE, &PresentationControls::OnSelect, this);
  gear->Bind(wxEVT_BUTTON, &PresentationControls::OnGear, this);
  Bind(wxEVT_TIMER, &PresentationControls::SaveNativeGesture, this, gestureTimer.GetId());
  if (schema.row == Row::Layer) {
    table.Bind(wxEVT_SIZE, &PresentationControls::OnSize, this);
    table.GetParent()->Bind(wxEVT_SHOW, &PresentationControls::OnShow, this);
  }

  auto settings = ReadTablePreferences(preferences);
  Refresh(settings.For(schema), settings.readOnly);
}

void PresentationControls::RefreshIfOwned(const IGuiPreferencesService &service,
                                           PresentationSettings &settings) {
  if (&service == &preferences)
    Refresh(settings.For(schema), settings.readOnly);
}

void PresentationControls::Refresh(TablePresentation presentation, bool readOnly) {
  const auto layout = NormalizeLayout(schema, presentation.working);
  if (layout != applied) {
    gestureTimer.Stop();
    resized.clear();
    orderChanged = false;
    applying = true;
    ApplyNativePresentation(table, schema, applied, layout, reorderable, beforeTransition);
    applied = layout;
    applying = false;
    Fit();
  }

  const auto presetChoices = PresetChoices(schema, presentation);
  const auto active = HasWorkingChanges(schema, presentation)
      ? kCustomWorking : std::string_view(presentation.activePreset);
  if (!std::equal(choices.begin(), choices.end(), presetChoices.begin(), presetChoices.end(),
                  [](const auto &a, const auto &b) { return a.id == b.id && a.label == b.label; })) {
    choices = presetChoices;
    selector->Clear();
    for (const auto &choice : choices)
      selector->Append(choice.label);
  }
  const auto index = std::ranges::find(choices, active, &PresetChoice::id) - choices.begin();
  if (static_cast<std::size_t>(index) < choices.size())
    selector->SetSelection(index);
  selector->Enable(!readOnly);
  gear->Enable(!readOnly);
  gear->SetToolTip(readOnly ? _("These settings were saved by an unsupported version.") : _("Table settings"));
}

void PresentationControls::OnSelect(wxCommandEvent &event) {
  const auto index = event.GetSelection();
  if (index >= 0 && static_cast<std::size_t>(index) < choices.size())
    SavePreset(choices[index].id);
}

void PresentationControls::OnGear(wxCommandEvent &) {
  wxMenu menu;
  auto *configure = menu.Append(wxID_ANY, _("Configure Columns..."));
  auto *saveAs = menu.Append(wxID_ANY, _("Save as Preset..."));
  auto *manage = menu.Append(wxID_ANY, _("Manage Presets..."));
  auto *reset = menu.Append(wxID_ANY, _("Reset to Defaults"));
  auto settings = ReadTablePreferences(preferences);
  const auto &presentation = settings.For(schema);
  saveAs->Enable(presentation.customPresets.size() < kCustomPresetLimit);
  reset->Enable(presentation.activePreset != kDefaultPreset || HasWorkingChanges(schema, presentation));
  const auto id = gear->GetPopupMenuSelectionFromUser(menu);
  if (id == configure->GetId()) OpenEditor(EditorAction::Configure);
  if (id == saveAs->GetId()) OpenEditor(EditorAction::SaveAs);
  if (id == manage->GetId()) OpenEditor(EditorAction::Manage);
  if (id == reset->GetId()) SavePreset(kDefaultPreset);
}

void PresentationControls::OnResizeFinished(wxHeaderCtrlEvent &event) {
  event.Skip();
  if (applying || event.GetColumn() >= table.GetColumnCount() || event.GetWidth() <= 0)
    return;
  if (auto *view = table.GetColumn(event.GetColumn())) {
    const int width = std::clamp(table.ToDIP(event.GetWidth()), kMinWidth, kMaxWidth);
    resized.insert_or_assign(static_cast<int>(view->GetModelColumn()), width);
    gestureTimer.StartOnce(200);
  }
}

void PresentationControls::OnColumnMoved(wxDataViewEvent &event) {
  event.Skip();
  if (!applying) {
    orderChanged = true;
    gestureTimer.StartOnce(200);
  }
}

void PresentationControls::OnSize(wxSizeEvent &event) {
  event.Skip();
  Fit();
}

void PresentationControls::OnShow(wxShowEvent &event) {
  event.Skip();
  if (event.IsShown())
    Fit();
}

void PresentationControls::Fit() {
  if (schema.row == Row::Layer && !applying && resized.empty())
    FitLayerColumns(table, applied);
}

void PresentationControls::SaveNativeGesture(wxTimerEvent &) {
  auto original = ReadTablePreferences(preferences);
  auto draft = original;
  auto &working = draft.For(schema).working;
  if (orderChanged)
    working = CaptureNativePresentation(table, schema, std::move(working), true);
  for (const auto &[model, width] : resized) {
    const auto *column = FindModelColumn(schema, model);
    if (!column)
      continue;
    const auto setting = std::ranges::find(working, column->id, &ColumnSetting::id);
    if (setting != working.end())
      setting->width = width;
  }
  resized.clear();
  orderChanged = false;
  if (CommitTablePreferences(preferences, original, draft)) {
    RefreshTablePresentationControls(this, preferences);
  } else {
    auto &originalLayout = original.For(schema).working;
    ApplyNativePresentation(table, schema, working, originalLayout, reorderable, beforeTransition);
    Fit();
    Error();
  }
}

bool PresentationControls::SavePreset(std::string_view preset) {
  if (preset == kCustomWorking)
    return true;
  auto original = ReadTablePreferences(preferences);
  auto draft = original;
  if (!ApplyPreset(schema, draft.For(schema), preset))
    return false;
  if (!CommitTablePreferences(preferences, original, draft)) {
    Refresh(original.For(schema), original.readOnly);
    Error();
    return false;
  }
  RefreshTablePresentationControls(this, preferences);
  return true;
}

ColumnLayout PresentationControls::CaptureCurrentWidths() const {
  auto layout = applied;
  if (nativeResize || schema.row == Row::Layer)
    return layout;
  int finalPosition = -1;
  for (unsigned index = 0; index < table.GetColumnCount(); ++index) {
    const auto *view = table.GetColumn(index);
    if (!view->IsHidden())
      finalPosition = std::max(finalPosition, table.GetColumnPosition(view));
  }
  for (unsigned index = 0; index < table.GetColumnCount(); ++index) {
    const auto *view = table.GetColumn(index);
    // Native controls may stretch their last visible column to fill the viewport.
    if (!view->IsHidden() && table.GetColumnPosition(view) != finalPosition) {
      const auto *field = FindModelColumn(schema, view->GetModelColumn());
      if (!field)
        continue;
      const auto baseline = std::ranges::find(layout, field->id, &ColumnSetting::id);
      if (baseline != layout.end() && view->GetWidth() > 0 &&
          table.ToDIP(view->GetWidth()) != baseline->width.value_or(field->width))
        layout = CaptureNativePresentation(table, schema, std::move(layout), false, field->modelIndex);
    }
  }
  return layout;
}

void PresentationControls::OpenEditor(EditorAction action) {
  auto native = action == EditorAction::SaveAs ? CaptureCurrentWidths() : ColumnLayout{};
  if (ShowTablePresentationEditor(wxGetTopLevelParent(this), preferences, schema.id, action, std::move(native)))
    RefreshTablePresentationControls(this, preferences);
}

void PresentationControls::Error() {
  wxMessageBox(_("Could not save table preferences."), _("Preferences"),
               wxOK | wxICON_ERROR, this);
}

void RefreshChildren(wxWindow &window, const IGuiPreferencesService &preferences,
                      PresentationSettings &settings) {
  if (auto *controls = dynamic_cast<PresentationControls *>(&window))
    return controls->RefreshIfOwned(preferences, settings);
  for (auto *child : window.GetChildren())
    RefreshChildren(*child, preferences, settings);
}
} // namespace

void AddTablePresentationControls(wxBoxSizer &sizer, wxDataViewListCtrl &table,
                                  Id id, IGuiPreferencesService &preferences,
                                  std::function<void()> beforeTransition) {
  auto *bar = new PresentationControls(table, id, preferences, std::move(beforeTransition));
  sizer.Add(bar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, table.FromDIP(5));
  bar->Fit();
}

void RefreshTablePresentationControls(wxWindow *window, const IGuiPreferencesService &preferences) {
  if (window) {
    auto settings = ReadTablePreferences(preferences);
    auto *root = wxGetTopLevelParent(window);
    RefreshChildren(root ? *root : *window, preferences, settings);
  }
}
} // namespace gui::scene_tables
