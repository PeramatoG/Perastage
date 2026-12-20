/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "mvr_import_types.h"
#include <wx/log.h>
#include <wx/richmsgdlg.h>

namespace gui {
// Buffer native reader errors instead of letting wxLogGui flush a modal
// dialog at each progress update. Only a successful import can recover.
class MvrImportReport {
public:
  class Capture final : public wxLog {
  public:
    explicit Capture(MvrImportReport &report) : report(report) {
      previous = wxLog::GetActiveTarget();
      wxLog::SetActiveTarget(this);
    }
    ~Capture() override { wxLog::SetActiveTarget(previous); }

  private:
    void DoLogRecord(wxLogLevel level, const wxString &message,
                     const wxLogRecordInfo &info) override {
      if (level == wxLOG_Error)
        report.errors.push_back(message);
      else if (previous)
        previous->LogRecord(level, message, info);
    }
    MvrImportReport &report;
    wxLog *previous;
  };

  template<class Prompt>
  void Review(bool succeeded, Prompt prompt) const {
    if (!succeeded) return;
    for (size_t i = 0; i + 1 < errors.size(); ++i)
      if (prompt(errors[i])) break;
  }

  void Present(wxWindow *parent, bool succeeded, std::vector<MvrImportDiagnostic> &issues) const {
    for (const auto &message : errors)
      issues.push_back({"native_reader", message.ToStdString(wxConvUTF8)});
    if (issues.empty()) return;
    Review(succeeded, [&](const wxString &message) {
      wxRichMessageDialog warning(parent, message, _("MVR import"), wxOK | wxICON_WARNING);
      warning.ShowCheckBox(_("Ignore all subsequent errors"));
      warning.ShowModal();
      return warning.IsCheckBoxChecked();
    });
    wxString details;
    for (const auto &issue : issues)
      details += wxString::FromUTF8("[" + issue.code + "] " + issue.message + "\n");
    wxRichMessageDialog summary(parent,
        succeeded ? wxString::Format(_("MVR import completed. Findings: %d"), int(issues.size()))
                  : _("Failed to import MVR file."),
        _("MVR import"), wxOK | (succeeded ? wxICON_WARNING : wxICON_ERROR));
    summary.ShowDetailedText(details);
    summary.ShowModal();
  }
private:
  std::vector<wxString> errors;
};
} // namespace gui
