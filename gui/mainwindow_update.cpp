// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mainwindow.h"

#include "DiagnosticLogger.h"
#include "guiconfigservices.h"
#include "services/window_tasks.h"
#include "update/app_update_service.h"
#include "update/update_check_preferences.h"
#include "update/update_notification_dialog.h"

#include <wx/busyinfo.h>
#include <wx/msgdlg.h>
#include <wx/utils.h>

void MainWindow::OnCheckForUpdates(wxCommandEvent &) {
  BeginUpdateCheck(true);
}

void MainWindow::StopBackgroundTasks() {
  if (windowTasks) windowTasks->Shutdown();
  manualUpdateBusyInfo.reset();
}

void MainWindow::BeginUpdateCheck(bool manual) {
  if (manualUpdateBusyInfo) return;
  if (manual)
    manualUpdateBusyInfo = std::make_unique<wxBusyInfo>(_("Checking for updates..."), this);

  using namespace gui::update;
  windowTasks->Start([](perastage::BackgroundStopToken stop) {
    return AppUpdateService().CheckForUpdates(stop);
  }, [this, manual](std::future<CheckResult> &task) {
    if (manual) manualUpdateBusyInfo.reset();
    const auto result = gui::ReadTaskResult(task, &CheckResult::errorMessage);
    if (!manual) {
      if (result.status == CheckStatus::CheckFailed && !result.errorMessage.empty())
        diagnostics::DiagnosticLogger::Info(result.errorMessage);
      if (result.status != CheckStatus::UpdateAvailable || manualUpdateBusyInfo) return;
      auto &preferences = GetDefaultGuiConfigServices().Preferences();
      if (!ShouldShowStartupUpdateReminder(preferences, result.latestVersion)) return;
      const auto choice = ShowAvailableUpdateDialog(this, result, true);
      if (choice.suppressVersionReminder) {
        WriteDismissedStartupReminderVersion(preferences, result.latestVersion);
        preferences.SaveUserConfig();
      }
      if (choice.openReleasePage)
        wxLaunchDefaultBrowser(wxString::FromUTF8(result.releaseUrl));
      return;
    }

    const wxString title = _("Perastage Updates");
    if (result.status == CheckStatus::CheckFailed) {
      wxString message = _("Could not check for updates.\n\n");
      message += result.errorMessage.empty()
                     ? _("Please verify your network connection and try again.")
                     : wxString::FromUTF8(result.errorMessage);
      wxMessageBox(message, title, wxOK | wxICON_WARNING, this);
      return;
    }
    if (result.status == CheckStatus::UpToDate) {
      const auto message = wxString::Format(
          _("Current version: %s\nLatest version: %s\n\n"),
          wxString::FromUTF8(result.currentVersion), wxString::FromUTF8(result.latestVersion));
      wxMessageBox(message + _("You are up to date."), title, wxOK | wxICON_INFORMATION, this);
      return;
    }
    if (ShowAvailableUpdateDialog(this, result, false).openReleasePage)
      wxLaunchDefaultBrowser(wxString::FromUTF8(result.releaseUrl));
  });
}
