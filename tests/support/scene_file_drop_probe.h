// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "addfixturedialog.h"
#include "addsceneobjectdialog.h"
#include "ridertextdialog.h"
#include <fstream>
#include <wx/evtloop.h>
#include <wx/timer.h>
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "mainwindow.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <wx/aui/aui.h>
#include <wx/choicdlg.h>
#include <wx/dnd.h>
#include <wx/msgdlg.h>
#include <wx/generic/msgdlgg.h>
#include <wx/spinctrl.h>

namespace scene_file_drop_probe {
inline void Check(MainWindow &window, ConfigManager &config, const std::filesystem::path &scratch) {
  namespace fs = std::filesystem;
  const auto require = [](bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
  };
  wxCommandEvent view(wxEVT_MENU, ID_View_Layout_Default);
  window.ProcessWindowEvent(view);
  auto *manager = wxAuiManager::GetManager(&window);
  manager->GetPane("2DViewport").Left().Show();
  manager->Update();
  wxTheApp->ProcessPendingEvents();

  auto *twoD = Viewer2DPanel::Instance();
  auto *threeD = Viewer3DPanel::Instance();
  require(twoD && threeD && twoD->IsShownOnScreen() && threeD->IsShownOnScreen(),
          "The drop test needs both scene viewers");
  const auto &scene = config.GetScene();
  const auto external = scratch / fs::path(u8"Éclairage 演出.GdTf");
  const auto source = PathUtils::ResolveSceneResourcePath(
      scene.fixtures.begin()->second.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath));
  fs::copy_file(source, external, fs::copy_options::overwrite_existing);
  const auto count = scene.fixtures.size();

  const auto targetFor = [&](wxWindow &canvas) {
    auto *target = dynamic_cast<wxFileDropTarget *>(canvas.GetDropTarget());
    require(target, "The viewer owns no native file target");
    return target;
  };
  const auto drop = [&](wxWindow &canvas, int dialogResult, bool continuous, bool batch = false) {
    auto *target = targetFor(canvas);
    const auto center = canvas.GetClientSize() / 2;
    const auto position = wxPoint(center.x + 30, center.y + 20);
    const auto dirty = config.CaptureDirtyState();
    require(target->OnDragOver(position.x, position.y, wxDragMove) == wxDragCopy,
            "The native target must advertise a copy");
    const auto filename = wxString::FromUTF8(PathUtils::PathToUtf8(external));
    wxArrayString files{filename};
    if (batch) files.Add(filename);
    require(target->OnDropFiles(position.x, position.y, files),
            "The native target rejected a valid GDTF drop");
    require(scene.fixtures.size() == count && config.CaptureDirtyState().revision == dirty.revision,
            "The native callback changed the project before deferred dispatch");
    bool dialogSeen = false;
    bool continuousDefault = false;
    wxTheApp->CallAfter([&] {
      for (auto *top : wxTopLevelWindows) {
        auto *dialog = dynamic_cast<AddFixtureDialog *>(top);
        if (!dialog || !dialog->IsModal()) continue;
        dialogSeen = true;
        continuousDefault = dialog->IsContinuousPlacementEnabled();
        if (!continuous)
          for (auto *child : dialog->GetChildren())
            if (auto *check = dynamic_cast<wxCheckBox *>(child))
              check->SetValue(false);
        dialog->EndModal(dialogResult);
        return;
      }
    });
    wxTheApp->ProcessPendingEvents();
    require(dialogSeen && continuousDefault, "A drop must open Add Fixture with continuous placement enabled");
    return position;
  };

  const auto dirty = config.CaptureDirtyState();
  const auto selection = config.GetSelectedFixtures();
  drop(*twoD, wxID_CANCEL, true);
  require(scene.fixtures.size() == count && !config.HasScenePreview() &&
              config.CaptureDirtyState().revision == dirty.revision &&
              config.GetSelectedFixtures() == selection,
          "Cancelling Add Fixture changed the project");

  const auto mvr = scratch / "labels-after.mvr";
  bool mvrChoiceShown = false;
  require(targetFor(*twoD)->OnDropFiles(10, 10, {wxString::FromUTF8(PathUtils::PathToUtf8(mvr))}),
          "The native target rejected the MVR");
  wxTheApp->CallAfter([&] {
    for (auto *top : wxTopLevelWindows) {
      auto *dialog = dynamic_cast<wxSingleChoiceDialog *>(top);
      if (dialog && dialog->IsModal()) {
        mvrChoiceShown = true;
        dialog->EndModal(wxID_CANCEL);
        return;
      }
    }
  });
  wxTheApp->ProcessPendingEvents();
  require(mvrChoiceShown && config.CaptureDirtyState().revision == dirty.revision,
          "The MVR drop did not reuse the cancellable import choice");

  const auto leases = scene.runtimeResourceLeases.size();
  drop(*twoD, wxID_OK, true);
  require(scene.fixtures.size() == count + 1 && config.HasScenePreview(),
          "Dropping into 2D did not start a provisional fixture");
  config.CancelScenePreview();
  require(scene.fixtures.size() == count && scene.runtimeResourceLeases.size() == leases,
          "Cancelling placement left a fixture or a resource lease");

  for (const int response : {wxID_OK, wxID_CANCEL}) {
    drop(*twoD, wxID_OK, true, true);
    require(config.HasScenePreview(), "The queue did not start its first placement");
    config.CancelScenePreview();
    bool continuationShown = false;
    bool secondFixtureShown = false;
    wxTheApp->CallAfter([&] {
      for (auto *top : wxTopLevelWindows) {
        auto *dialog = dynamic_cast<wxGenericMessageDialog *>(top);
        if (!dialog || !dialog->IsModal()) continue;
        continuationShown = true;
        dialog->EndModal(response);
        if (response == wxID_OK) {
          wxTheApp->CallAfter([&] {
            for (auto *next : wxTopLevelWindows) {
              auto *fixture = dynamic_cast<AddFixtureDialog *>(next);
              if (fixture && fixture->IsModal()) {
                secondFixtureShown = true;
                fixture->EndModal(wxID_CANCEL);
                return;
              }
            }
          });
        }
        return;
      }
    });
    wxTheApp->ProcessPendingEvents();
    require(continuationShown && secondFixtureShown == (response == wxID_OK) &&
                !config.HasScenePreview() && scene.fixtures.size() == count,
            "The fixture queue did not respect its continuation decision");
  }

  drop(*twoD, wxID_OK, false);
  require(scene.fixtures.size() == count + 1 && !config.HasScenePreview(),
          "Clearing continuous placement should insert a fixed quantity");
  require(!config.Undo().empty() && scene.fixtures.size() == count,
          "Undo did not remove the fixed-quantity insertion");

  const auto click = [](wxWindow &canvas, wxPoint point) {
    wxMouseEvent down(wxEVT_LEFT_DOWN);
    down.SetPosition(point);
    down.m_leftDown = true;
    canvas.ProcessWindowEvent(down);
    wxMouseEvent up(wxEVT_LEFT_UP);
    up.SetPosition(point);
    canvas.ProcessWindowEvent(up);
  };
  const auto model = scratch / fs::path(u8"escena ü.OBJ");
  std::ofstream(model) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
  const auto rider = scratch / "drop.TxT";
  std::ofstream(rider) << "1 PIPE 12 m BACKDROP";
  const auto objects = scene.sceneObjects.size();
  for (wxWindow *view : {static_cast<wxWindow *>(twoD), static_cast<wxWindow *>(threeD)}) {
    const auto revision = config.CaptureDirtyState().revision;
    const auto resources = scene.runtimeResourceLeases.size();
    require(targetFor(*view)->OnDropFiles(12, 14, {wxString::FromUTF8(PathUtils::PathToUtf8(model))}),
            "Model drop rejected");
    bool seen = false;
    wxTheApp->CallAfter([&] {
      for (auto *top : wxTopLevelWindows) {
        auto *dialog = dynamic_cast<AddSceneObjectDialog *>(top);
        if (!dialog || !dialog->IsModal()) continue;
        seen = dialog->GetRequest().continuousPlacement;
        dialog->EndModal(wxID_OK);
        return;
      }
    });
    wxTheApp->ProcessPendingEvents();
    require(seen && config.HasScenePreview() && scene.sceneObjects.size() == objects + 1,
            "Dropped model did not start continuous placement");
    config.CancelScenePreview();
    require(scene.sceneObjects.size() == objects && scene.runtimeResourceLeases.size() == resources &&
            config.CaptureDirtyState().revision == revision, "Cancelled model leaked state");

    // Pump native events until the managed worker presents the editor.
    wxGUIEventLoop loop;
    wxTimer poll;
    wxTimer deadline;
    deadline.Bind(wxEVT_TIMER, [&](wxTimerEvent &) { loop.ScheduleExit(); });
    bool reviewed = false;
    poll.Bind(wxEVT_TIMER, [&](wxTimerEvent &) {
      for (auto *top : wxTopLevelWindows) {
        auto *editor = dynamic_cast<RiderTextDialog *>(top);
        if (!editor || !editor->IsModal()) continue;
        reviewed = editor->GetLoadedFileTitle() == "drop" && !editor->IsCurrentTextFilteredPreview();
        poll.Stop();
        editor->EndModal(wxID_CANCEL);
        loop.ScheduleExit();
        return;
      }
    });
    require(targetFor(*view)->OnDropFiles(12, 14, {wxString::FromUTF8(PathUtils::PathToUtf8(rider))}),
            "Text drop rejected");
    deadline.StartOnce(10000);
    poll.Start(20);
    loop.Run();
    require(reviewed && config.CaptureDirtyState().revision == revision,
            "Rider drop did not preserve the source or cancellation");
  }
  const auto position = drop(*threeD, wxID_OK, true);
  require(!targetFor(*twoD)->OnDropFiles(10, 10, {wxString::FromUTF8(PathUtils::PathToUtf8(external))}),
          "A native drop cannot interrupt an active placement");
  require(config.HasScenePreview(), "Dropping into 3D did not start placement");
  click(*threeD, position);
  config.CancelScenePreview();
  require(scene.fixtures.size() == count + 1, "The fixture must commit in 3D even with 2D visible");

  require(!config.Undo().empty() && scene.fixtures.size() == count, "Undo did not remove the dropped fixture");
  require(!config.Redo().empty() && scene.fixtures.size() == count + 1, "Redo did not restore the dropped fixture");
  const auto staged = std::ranges::find_if(scene.fixtures, [](const auto &row) {
    return row.second.gdtfSpec.find("dropped-gdtf") != std::string::npos;
  });
  require(staged != scene.fixtures.end(), "The fixture does not reference project-owned GDTF bytes");
  const auto uuid = staged->first;
  const auto output = scratch / "file-drop.pstg";
  require(config.SaveProject(PathUtils::PathToUtf8(output)), "Could not save the dropped fixture");
  fs::remove(external);
  const auto epoch = config.GetSceneEpoch();
  require(targetFor(*threeD)->OnDropFiles(10, 10, {wxString::FromUTF8(PathUtils::PathToUtf8(output))}),
          "The native target rejected the saved PSTG");
  wxTheApp->ProcessPendingEvents();
  require(config.GetSceneEpoch() != epoch,
          "Could not reopen the saved PSTG through a drop after deleting the external GDTF");
  const auto &reopened = config.GetScene();
  require(fs::is_regular_file(PathUtils::ResolveSceneResourcePath(
              reopened.fixtures.at(uuid).gdtfSpec, PathUtils::PathFromUtf8(reopened.basePath))),
          "The saved project did not include the dropped GDTF");
}
} // namespace scene_file_drop_probe
