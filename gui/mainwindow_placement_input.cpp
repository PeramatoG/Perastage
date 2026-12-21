// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mainwindow.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "organization/placement_coordinates.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include <wx/numformatter.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/weakref.h>

namespace {
wxString FirstCharacter(const wxKeyEvent &event) {
  const int key = event.GetKeyCode();
  if (key >= WXK_NUMPAD0 && key <= WXK_NUMPAD9)
    return wxString::Format("%d", key - WXK_NUMPAD0);
  if (key == WXK_NUMPAD_DECIMAL || key == WXK_NUMPAD_SEPARATOR)
    return wxString(wxNumberFormatter::GetDecimalSeparator());
  if (key == WXK_NUMPAD_SUBTRACT) return "-";
  const auto ch = event.GetUnicodeKey() == WXK_NONE ? key : event.GetUnicodeKey();
  if ((ch >= '0' && ch <= '9') || ch == '-' || ch == '.' || ch == ',' || ch == '+')
    return wxString(static_cast<wxChar>(ch));
  return {};
}
} // namespace

// Keep editing in a native control so selection, paste and local undo work.
bool MainWindow::StartPlacementInput(wxKeyEvent &event, wxWindow *focus) {
  using namespace continuous_placement;
  if (event.ControlDown() || event.AltDown() || event.MetaDown()) return false;
  const bool in2D = focus && focus == viewport2DPanel;
  if (!in2D && (!focus || focus != viewportPanel)) return false;
  const auto first = FirstCharacter(event);
  if (first.empty()) return false;
  const auto target = in2D ? viewport2DPanel->PlacementTarget() : viewportPanel->PlacementTarget();
  if (target.empty()) return false;

  auto &config = guiConfigServices->LegacyConfigManager();
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  auto *bar = new wxPanel(this);
  auto *line = new wxBoxSizer(wxHORIZONTAL);
  auto *hint = new wxStaticText(bar, wxID_ANY,
      wxString::Format(_("X; Y; Z (%s)"), wxString::FromUTF8(Units::DistanceUnitSuffix(units))));
  auto *input = new wxTextCtrl(bar, wxID_ANY, first, wxDefaultPosition,
                               FromDIP(wxSize(190, -1)), wxTE_PROCESS_ENTER);
  input->SetName(hint->GetLabel());
  line->Add(hint, 0, wxALIGN_CENTER_VERTICAL | wxALL, FromDIP(4));
  line->Add(input, 1, wxALL, FromDIP(4));
  bar->SetSizerAndFit(line);
  bar->Move(ScreenToClient(focus->ClientToScreen(FromDIP(wxPoint(8, 8)))));
  bar->Raise();
  input->Bind(wxEVT_KILL_FOCUS, [bar](wxFocusEvent &change) {
    bar->Hide();
    bar->CallAfter([bar] { bar->Destroy(); });
    change.Skip();
  });
  input->Bind(wxEVT_CHAR_HOOK, [this, input, hint, bar, units, in2D, target, &config,
                               owner = wxWeakRef<wxWindow>(focus)](wxKeyEvent &key) {
    const bool escape = key.GetKeyCode() == WXK_ESCAPE;
    if (!escape && key.GetKeyCode() != WXK_RETURN && key.GetKeyCode() != WXK_NUMPAD_ENTER) {
      key.DoAllowNextEvent();
      return;
    }
    const auto position = ParseCoordinates(input->GetValue().ToStdString(wxConvUTF8), units);
    switch (ResolveEntry(escape, input->IsEmpty(), position.has_value())) {
    case EntryAction::Clear:
      input->Clear();
      hint->SetLabel(input->GetName());
      bar->Fit();
      return;
    case EntryAction::Correct:
      hint->SetLabel(_("Enter three coordinates"));
      bar->Fit();
      return;
    default: break;
    }
    if (!owner || (in2D ? owner.get() != viewport2DPanel : owner.get() != viewportPanel))
      return;
    if ((in2D ? viewport2DPanel->PlacementTarget() : viewportPanel->PlacementTarget()) != target) {
      owner->SetFocus();
      return;
    }
    owner->SetFocus();
    if (escape) config.CancelScenePreview();
    else if (in2D) viewport2DPanel->PlaceAtCoordinates(config, target, *position);
    else viewportPanel->PlaceAtCoordinates(config, target, *position);
  });
  input->SetFocus();
  input->SetInsertionPointEnd();
  return true;
}
