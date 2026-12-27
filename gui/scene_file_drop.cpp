// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_file_drop.h"

#include "configmanager.h"
#include "diagnostics/DiagnosticLogger.h"
#include "filesystem_path_utils.h"
#include "fixture_insertion_context.h"
#include "guiconfigservices.h"
#include "mainwindow.h"
#include "services/window_tasks.h"
#include "ridertextdialog.h"
#include "scene_file_drop_plan.h"

#include <exception>
#include <fstream>
#include <memory>
#include <vector>
#include <wx/dnd.h>
#include <wx/msgdlg.h>
#include <wx/generic/msgdlgg.h>
#include <wx/statusbr.h>

namespace gui {
namespace {
using file_drop::Route;
using PathList = std::vector<std::filesystem::path>;

bool ReadableFile(const std::filesystem::path &path) {
  std::error_code error;
  return std::filesystem::is_regular_file(path, error) &&
         std::ifstream(path, std::ios::binary).is_open();
}

wxString InvalidBatchMessage(Route route) {
  switch (route) {
  case Route::Empty: return {};
  case Route::Unsupported:
  case Route::MultipleRiders:
  case Route::Mixed:
  case Route::MultipleProjects:
    return _("Drop one MVR, PSTG, TXT or PDF file, GDTF fixtures, or 3DS, GLB or OBJ models. Do not mix types.");
  default: return {};
  }
}
} // namespace

// Keeps a batch tied to the exact receiving canvas and project across dialogs.
class SceneFileDrop final : public std::enable_shared_from_this<SceneFileDrop> {
public:
  SceneFileDrop(MainWindow &owner, wxWindow &canvas, wxPoint position, wxArrayString files)
      : owner_(&owner), canvas_(&canvas), position_(position), filenames_(std::move(files)),
        epoch_(Config(owner).GetSceneEpoch()) {}

  static bool CanAccept(MainWindow &owner, wxWindow &canvas) {
    return owner.activeFileDrop.expired() && Ready(owner, canvas);
  }

  static bool Enqueue(MainWindow &owner, wxWindow &canvas, wxPoint position, const wxArrayString &files) {
    if (files.empty() || !CanAccept(owner, canvas)) return false;
    auto request = std::make_shared<SceneFileDrop>(owner, canvas, position, files);
    owner.activeFileDrop = request;
    request->Schedule();
    return true;
  }

private:
  static ConfigManager &Config(MainWindow &owner) {
    return owner.guiConfigServices->LegacyConfigManager();
  }

  static bool Ready(MainWindow &owner, wxWindow &canvas) {
    return owner.CanProcessExternalOpenPath() && owner.guiConfigServices &&
           !owner.IsStartupInitializationPending() && !owner.IsStartupProjectLoadPending() &&
           !owner.startupDeferredOpenInProgress && !owner.IsMvrImportPipelineActive() &&
           owner.viewportInteractionLockDepth == 0 && owner.IsEnabled() &&
           canvas.IsEnabled() && canvas.IsShownOnScreen() && !canvas.IsBeingDeleted() &&
           !wxWindow::GetCapture() && !Config(owner).HasScenePreview();
  }

  bool Ready() const {
    return owner_ && canvas_ && Ready(*owner_, *canvas_) &&
           Config(*owner_).GetSceneEpoch() == epoch_;
  }

  void Schedule() {
    if (owner_) owner_->CallAfter([self = shared_from_this()] { self->Process(); });
  }

  void Error(const wxString &message) const {
    if (owner_) wxMessageBox(message, _("File drop"), wxOK | wxICON_WARNING, owner_.get());
  }

  void Process() {
    if (!Ready()) return;
    try {
      if (next_ == 0) {
        files_.reserve(filenames_.size());
        for (const auto &filename : filenames_)
          files_.push_back(PathUtils::PathFromUtf8(filename.utf8_string()));
        filenames_.clear();
        route_ = file_drop::Plan(files_);
        const auto error = InvalidBatchMessage(route_);
        if (!error.empty()) {
          Error(error);
          return;
        }
        for (const auto &path : files_) {
          if (!ReadableFile(path)) {
            Error(wxString::Format(_("The dropped file could not be read: %s"),
                                   wxString::FromUTF8(PathUtils::PathToUtf8(path.filename()))));
            return;
          }
        }
      } else {
        wxGenericMessageDialog dialog(owner_.get(), route_ == Route::Models ? _("Import the next model?") : _("Import the next GDTF file?"),
                                      _("File drop"), wxOK | wxCANCEL | wxICON_QUESTION);
        if (dialog.ShowModal() != wxID_OK || !Ready()) return;
      }

      const auto path = PathUtils::PathToUtf8(files_.at(next_++));
      switch (route_) {
      case Route::Project: (void)owner_->OpenProjectAtRuntime(path); break;
      case Route::Mvr: (void)owner_->ImportMvrWithUserChoice(path); break;
      case Route::Fixtures: InsertFixture(path); break;
      case Route::Models: {
        const auto name = PathUtils::PathToUtf8(files_.at(next_ - 1).stem());
        FixtureInsertionContext context{canvas_, position_, {}};
        if (next_ < files_.size())
          context.placementEnded = [self = shared_from_this()] { self->Schedule(); };
        if (!owner_->InsertSceneObject(path, name, {}, &context) && next_ < files_.size())
          Schedule();
        break;
      }
      case Route::Rider:
        owner_->windowTasks->Start([path](perastage::BackgroundStopToken stop) {
          if (stop.StopRequested()) return std::string{};
          return RiderTextDialog::LoadSource(path, stop);
        }, [self = shared_from_this()](std::future<std::string> &result) {
          if (!self->Ready()) return;
          std::string raw;
          try {
            raw = result.get();
          } catch (...) {
            self->Error(_("Failed to import rider."));
            return;
          }
          const auto text = RiderTextDialog::DecodeSource(self->owner_.get(), raw);
          if (!text.empty() && self->Ready())
            self->owner_->OpenRiderEditor(text, wxString::FromUTF8(
                PathUtils::PathToUtf8(self->files_.front().filename())));
        });
        break;
      default: break;
      }
    } catch (const std::exception &error) {
      diagnostics::DiagnosticLogger::Error(std::string("File drop failed: ") + error.what());
      Error(_("The dropped file could not be imported."));
    }
  }

  void InsertFixture(const std::string &path) {
    const bool moreFiles = next_ < files_.size();
    FixtureInsertionContext context{canvas_, position_, {}};
    if (moreFiles)
      context.placementEnded = [self = shared_from_this()] { self->Schedule(); };
    const auto result = owner_->AddFixtureFromGdtfPath(path, {}, &context);
    if (moreFiles && result != FixtureInsertionResult::PlacementStarted)
      Schedule();
  }

  wxWeakRef<MainWindow> owner_;
  wxWeakRef<wxWindow> canvas_;
  wxPoint position_;
  wxArrayString filenames_;
  PathList files_;
  std::size_t epoch_;
  std::size_t next_ = 0;
  Route route_ = Route::Empty;
};

namespace {
class SceneFileDropTarget final : public wxFileDropTarget {
public:
  SceneFileDropTarget(MainWindow &owner, wxWindow &canvas)
      : owner_(&owner), canvas_(&canvas) {
    SetDefaultAction(wxDragCopy);
  }

  wxDragResult OnEnter(wxCoord x, wxCoord y, wxDragResult result) override {
    OnLeave();
    const auto action = OnDragOver(x, y, result);
    if (action == wxDragCopy && owner_->GetStatusBar()) {
      status_ = owner_->GetStatusBar();
      previousStatus_ = status_->GetStatusText(0);
      status_->SetStatusText(_("Drop MVR, PSTG, GDTF, 3DS, GLB, OBJ, TXT or PDF"), 0);
    }
    return action;
  }

  wxDragResult OnDragOver(wxCoord, wxCoord, wxDragResult result) override {
    return wxIsDragResultOk(result) && owner_ && canvas_ &&
                   SceneFileDrop::CanAccept(*owner_, *canvas_)
               ? wxDragCopy : wxDragNone;
  }

  void OnLeave() override {
    if (status_ && status_->GetStatusText(0) == _("Drop MVR, PSTG, GDTF, 3DS, GLB, OBJ, TXT or PDF"))
      status_->SetStatusText(previousStatus_, 0);
    status_.Release();
  }

  bool OnDrop(wxCoord x, wxCoord y) override {
    OnLeave();
    return wxFileDropTarget::OnDrop(x, y);
  }

  wxDragResult OnData(wxCoord x, wxCoord y, wxDragResult result) override {
    OnLeave();
    if (!wxIsDragResultOk(result)) return wxDragNone;
    return wxFileDropTarget::OnData(x, y, wxDragCopy);
  }

  bool OnDropFiles(wxCoord x, wxCoord y, const wxArrayString &filenames) override {
    if (!owner_ || !canvas_) return false;
    return SceneFileDrop::Enqueue(*owner_, *canvas_, {x, y}, filenames);
  }

private:
  wxWeakRef<MainWindow> owner_;
  wxWeakRef<wxWindow> canvas_;
  wxWeakRef<wxStatusBar> status_;
  wxString previousStatus_;
};
} // namespace

void InstallSceneFileDropTarget(MainWindow &owner, wxWindow &canvas) {
  canvas.SetDropTarget(new SceneFileDropTarget(owner, canvas));
}
} // namespace gui
