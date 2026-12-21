/* This file is part of Perastage. */
#include "project_save_ui.h"
#include "project_save_progress.h"
#include <wx/gauge.h>
#include <wx/app.h>
#include <wx/evtloop.h>
#include <wx/scopeguard.h>
#include <exception>
#include <memory>
#include <wx/dialog.h>
#include <wx/intl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/utils.h>
#include <wx/richmsgdlg.h>

namespace project_save_ui {
namespace {
thread_local bool saving = false;

wxString StageLabel(project_save::Stage stage) {
  using project_save::Stage;
  switch (stage) {
  case Stage::Config: return _("Saving settings");
  case Stage::Prepare: return _("Preparing scene");
  case Stage::Repair: return _("Checking source data");
  case Stage::Xml: return _("Generating scene XML");
  case Stage::Project: return _("Restoring scene hierarchy");
  case Stage::Resources: return _("Preparing resources and GDTF");
  case Stage::Validate: return _("Validating scene");
  case Stage::Archive: return _("Packaging MVR");
  case Stage::Write: return _("Writing project archive");
  case Stage::Finalize: return _("Finalizing project");
  }
  return _("Saving project...");
}

class ScopedSaveOverlay {
  using Clock = std::chrono::steady_clock;
public:
  explicit ScopedSaveOverlay(wxWindow &owner) {
    // Owned by this application window, with no system-wide topmost style.
    overlay_ = std::make_unique<wxDialog>(&owner, wxID_ANY, wxString(),
        wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE);
    auto *sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(new wxStaticText(overlay_.get(), wxID_ANY, _("Saving project...")),
               0, wxALL, 20);
    label_ = new wxStaticText(overlay_.get(), wxID_ANY, {}, wxDefaultPosition,
                              overlay_->FromDIP(wxSize(390, -1)), wxST_NO_AUTORESIZE);
    gauge_ = new wxGauge(overlay_.get(), wxID_ANY, 1000);
    sizer->Add(label_, 0, wxLEFT | wxRIGHT | wxEXPAND, 20);
    sizer->Add(gauge_, 0, wxALL | wxEXPAND, 20);
    overlay_->SetSizerAndFit(sizer);
    overlay_->CentreOnParent();
    disabler_ = std::make_unique<wxWindowDisabler>(overlay_.get());
    overlay_->Show();
    // Paint synchronously without dispatching arbitrary pending GUI commands.
    overlay_->Update();
  }
  void Update(project_save::Stage stage, size_t done, size_t total) {
    const auto now = Clock::now();
    if (stage == lastStage_ && total == lastTotal_ && done != total &&
        now - lastPaint_ < std::chrono::milliseconds(50))
      return;
    lastStage_ = stage;
    lastTotal_ = total;
    lastPaint_ = now;
    auto text = StageLabel(stage);
    if (total) {
      text += wxString::Format("  %zu / %zu", done, total);
      gauge_->SetValue(static_cast<int>(1000.0 * done / total));
    } else {
      gauge_->Pulse();
    }
    label_->SetLabel(text);
#ifdef __WXGTK__
    // GTK maps and paints new windows through its frame clock. Limit the
    // native loop to UI events and defer queued commands, including CallAfter.
    if (auto *loop = wxEventLoopBase::GetActive(); loop && !loop->IsYielding()) {
      wxTheApp->SuspendProcessingOfPendingEvents();
      const auto resume = [] { wxTheApp->ResumeProcessingOfPendingEvents(); };
      wxON_BLOCK_EXIT0(resume);
      loop->YieldFor(wxEVT_CATEGORY_UI);
    }
#endif
    label_->Update();
    gauge_->Update();
    overlay_->Update();
  }
  ~ScopedSaveOverlay() {
      auto* owner = overlay_->GetParent();

      overlay_->Hide();

      // Restore application windows while the overlay is still valid.
      disabler_.reset();

      overlay_.reset();

    #ifdef __WXGTK__
      // Restore keyboard focus after closing the save overlay.
      if (owner && owner->IsShownOnScreen() && owner->IsEnabled()) {
          owner->SetFocus();
      }
    #endif
  }
private:
  wxStaticText *label_;
  wxGauge *gauge_;
  Clock::time_point lastPaint_{};
  project_save::Stage lastStage_ = project_save::Stage::Config;
  size_t lastTotal_ = 0;
  std::unique_ptr<wxDialog> overlay_;
  std::unique_ptr<wxWindowDisabler> disabler_;
};
} // namespace

bool IsSaving() { return saving; }

Result Run(wxWindow &owner, const std::function<bool()> &save) {
  if (saving) return {false, false, {}};
  saving = true;
  wxON_BLOCK_EXIT_SET(saving, false);
  try {
    ScopedSaveOverlay busy(owner);
    project_save::Observer progress([&](auto stage, auto done, auto total) {
      busy.Update(stage, done, total);
    });
    return {save(), false, {}};
  } catch (const std::exception &error) {
    return {false, true, error.what()};
  } catch (...) {
    return {false, true, "Unknown exception during project save."};
  }
}

void ShowFailure(wxWindow &owner, const wxString &message,
                  const std::string &details) {
  wxRichMessageDialog dialog(&owner, _("Failed to save project.\n\n") + message,
                              _("Error"), wxOK | wxICON_ERROR);
  dialog.ShowDetailedText(wxString::FromUTF8(details));
  dialog.ShowModal();
}

void ShowRecovery(wxWindow &owner, const std::string &path,
                  const std::string &canonicalError) {
  const wxString message = wxString::Format(
      _("A recovery project contains your current work. To continue from the copy, open this file:\n\n%s"),
      wxString::FromUTF8(path));
  wxRichMessageDialog dialog(&owner, message, _("Project recovery"),
                            wxOK | wxICON_WARNING);
  dialog.ShowDetailedText(wxString::FromUTF8(canonicalError));
  dialog.ShowModal();
}

wxString FailureMessage(ProjectSaveFailureKind kind) {
  switch (kind) {
  case ProjectSaveFailureKind::MvrPreservation:
    return _("The project contains MVR information that cannot yet be saved without loss. The previous file was kept. See the diagnostic log for the affected content.");
  case ProjectSaveFailureKind::Resource:
    return _("Required project resources could not be saved. See the diagnostic log for details.");
  case ProjectSaveFailureKind::ArchiveIo:
    return _("The project archive could not be written. Check the destination and available disk space. See the diagnostic log for details.");
  case ProjectSaveFailureKind::Serialization:
    return _("Project data could not be serialized. See the diagnostic log for details.");
  default:
    return _("An unexpected error interrupted project saving. See the diagnostic log for details.");
  }
}
} // namespace project_save_ui
