// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "../../gui/preferencesdialog.h"
#include "configmanager.h"
#include "fixturetablepanel.h"
#include "layerpanel.h"
#include "sceneobjecttablepanel.h"
#include "supporttablepanel.h"
#include "tables/table_presentation_settings.h"
#include "trusstablepanel.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <wx/aui/aui.h>
#include <wx/choice.h>
#include <wx/dcmemory.h>
#include <wx/dcscreen.h>
#include <wx/notebook.h>
#include <wx/treebook.h>
#include <wx/timer.h>

namespace table_presentation_probe {
inline void Require(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}

inline void SaveScreenshot(wxWindow &window, const std::string &filename,
                           int maximumHeight = 0) {
  if (std::filesystem::exists(filename))
    return;
  window.Update();
  wxTheApp->Yield();
  auto size = window.GetSize();
  if (maximumHeight > 0)
    size.y = std::min(size.y, window.FromDIP(maximumHeight));
  const auto position = window.GetScreenPosition();
  wxBitmap bitmap(size);
  wxMemoryDC target(bitmap);
  wxScreenDC source;
  target.Blit(0, 0, size.x, size.y, &source, position.x, position.y);
  target.SelectObject(wxNullBitmap);
  Require(bitmap.SaveFile(wxString::FromUTF8(filename), wxBITMAP_TYPE_PNG),
          "Could not capture the table presentation");
}

inline void SelectPreset(wxWindow &panel, const wxString &name) {
  auto *choice = dynamic_cast<wxChoice *>(
      wxWindow::FindWindowByName("tableQuickPreset", &panel));
  Require(choice != nullptr, "Main table has no quick preset selector");
  const auto index = choice->FindString(name);
  Require(index != wxNOT_FOUND, "Factory preset is missing from the quick selector");
  choice->SetSelection(index);
  wxCommandEvent event(wxEVT_CHOICE, choice->GetId());
  event.SetEventObject(choice);
  event.SetInt(index);
  choice->ProcessWindowEvent(event);
}

inline void Check(wxWindow &frame, ConfigManager &config) {
  using namespace perastage::tables;
  const auto dirty = config.CaptureDirtyState();
  const auto renderRevision = config.GetRenderRevision();
  const bool hadHistory = config.CanUndo();
  auto &fixtures = *FixtureTablePanel::Instance();
  auto &trusses = *TrussTablePanel::Instance();
  auto &supports = *SupportTablePanel::Instance();
  auto &objects = *SceneObjectTablePanel::Instance();
  auto &layers = *LayerPanel::Instance();
  const auto fixtureCount = fixtures.GetTableCtrl()->GetItemCount();
  const auto *model = fixtures.GetTableCtrl()->GetModel();
  const auto selection = config.GetSelectedFixtures();
  SelectPreset(fixtures, "Patch");
  SelectPreset(fixtures, "Geometry");
  SelectPreset(trusses, "Geometry");
  SelectPreset(supports, "Geometry");
  SelectPreset(objects, "Geometry");
  SelectPreset(layers, "Essential");
  const auto settings = ReadPresentationSettings(
      config.GetValue(kPresentationPreferenceKey).value_or(""));
  Require(settings.tables.at("fixtures").activePreset == "geometry" &&
              settings.tables.at("layers").activePreset == "essential",
          "Quick presets failed to persist");
  Require(fixtures.GetTableCtrl()->GetItemCount() == fixtureCount &&
              fixtures.GetTableCtrl()->GetModel() == model &&
              config.GetSelectedFixtures() == selection &&
              config.CaptureDirtyState().revision == dirty.revision &&
              config.GetRenderRevision() == renderRevision &&
              config.CanUndo() == hadHistory,
          "Changing a table preset disturbed the project or backing model");
  LayerPanel contextual(&frame, false, &config);
  Require(contextual.GetChildren().GetCount() == 1, "A contextual layer picker gained quick controls");

  if (const char *base = std::getenv("PERASTAGE_TABLE_SCREENSHOT")) {
    if (auto *aui = wxAuiManager::GetManager(&frame)) {
      aui->GetPane("DataNotebook").Show();
      aui->Update();
    }
    if (auto *book = wxDynamicCast(fixtures.GetParent(), wxNotebook)) {
      const auto page = book->FindPage(&fixtures);
      if (page != wxNOT_FOUND)
        book->ChangeSelection(page);
    }
    if (fixtures.IsShownOnScreen())
      SaveScreenshot(fixtures, std::string(base) + "-quick.png", 140);

    PreferencesDialog dialog(&frame);
    auto *book = wxDynamicCast(dialog.GetChildren().GetFirst()->GetData(), wxTreebook);
    Require(book != nullptr, "Preferences tree not found");
    for (std::size_t i = 0; i < book->GetPageCount(); ++i)
      if (book->GetPageText(i) == "Tables")
        book->SetSelection(i);
    wxTimer capture(&dialog);
    dialog.Bind(wxEVT_TIMER, [&](wxTimerEvent &) {
      dialog.Raise();
      SaveScreenshot(dialog, std::string(base) + "-preferences.png");
      dialog.EndModal(wxID_CANCEL);
    }, capture.GetId());
    capture.StartOnce(120);
    dialog.ShowModal();
  }
}
} // namespace table_presentation_probe
