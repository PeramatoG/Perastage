/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "mvr_import_types.h"
#include <map>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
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
      if (level == wxLOG_Error || level == wxLOG_Warning)
        report.errors.push_back(message);
      else if (previous)
        previous->LogRecord(level, message, info);
    }
    MvrImportReport &report;
    wxLog *previous;
  };

  wxDialog *Present(wxWindow *parent, bool succeeded,
                    std::vector<MvrImportDiagnostic> &issues) const {
    for (const auto &message : errors)
      issues.push_back({"native_reader", message.ToStdString(wxConvUTF8)});
    if (issues.empty()) return nullptr;
    if (!succeeded) {
      wxRichMessageDialog failure(parent, _("Failed to import MVR file."),
                                  _("MVR import"), wxOK | wxICON_ERROR);
      failure.ShowDetailedText(Details(issues));
      failure.ShowModal();
      return nullptr;
    }

    auto *dialog = new wxDialog(parent, wxID_ANY, _("MVR import"),
        wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto *box = new wxBoxSizer(wxVERTICAL);
    wxString summary = wxString::Format(_("MVR import completed. Findings: %d"),
                                        int(issues.size()));
    std::map<std::string, int> counts;
    for (const auto &issue : issues) ++counts[issue.code];
    for (const auto &[code, count] : counts)
      summary += "\n" + wxString::FromUTF8(code) + wxString::Format(" (%d)", count);
    auto *label = new wxStaticText(dialog, wxID_ANY, summary, wxDefaultPosition,
                                   wxDefaultSize, wxST_NO_AUTORESIZE);
    box->Add(label, 0, wxALL, 12);
    auto *details = new wxTextCtrl(dialog, wxID_ANY, {}, wxDefaultPosition,
        dialog->FromDIP(wxSize(560, 260)), wxTE_READONLY | wxTE_MULTILINE | wxHSCROLL);
    box->Add(details, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);
    details->Hide();
    auto *buttons = new wxBoxSizer(wxHORIZONTAL);
    auto *expand = new wxButton(dialog, wxID_MORE, _("Details"));
    buttons->Add(expand, 0, wxRIGHT, 8);
    buttons->Add(new wxButton(dialog, wxID_CLOSE));
    box->Add(buttons, 0, wxALL | wxALIGN_RIGHT, 12);
    dialog->SetSizerAndFit(box);
    // Keep an independent copy. The import result expires before user interaction.
    expand->Bind(wxEVT_BUTTON, [dialog, details, expand, issues](wxCommandEvent &) {
      details->ChangeValue(Details(issues));
      details->Show();
      expand->Disable();
      dialog->Fit();
      dialog->Layout();
    });
    dialog->SetEscapeId(wxID_CLOSE);
    dialog->Bind(wxEVT_BUTTON, [dialog](wxCommandEvent &) { dialog->Close(); }, wxID_CLOSE);
    dialog->Bind(wxEVT_CLOSE_WINDOW, [dialog](wxCloseEvent &) { dialog->Destroy(); });
    dialog->ShowWithoutActivating();
    return dialog;
  }
private:
  static wxString Details(const std::vector<MvrImportDiagnostic> &issues) {
    wxString details;
    for (const auto &issue : issues)
      details += wxString::FromUTF8("[" + issue.code + "] " + issue.message + "\n");
    return details;
  }
  std::vector<wxString> errors;
};
} // namespace gui
