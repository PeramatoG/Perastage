/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "mvr_import_types.h"
#include "mvr_import_summary.h"
#include <wx/timer.h>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/log.h>
#include <wx/richmsgdlg.h>

namespace gui {
class ImportResultDialog final : public wxDialog {
public:
  explicit ImportResultDialog(wxWindow *parent)
      : wxDialog(parent, wxID_ANY, _("MVR import"), wxDefaultPosition,
                 wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), timer(this) {
    Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      if (!timer.IsRunning()) return;
      if (--remaining == 0) Close();
      else UpdateCountdown();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) {
      timer.Stop();
      Destroy();
    });
  }
  void StartCountdown(wxSizer &buttons) {
    countdown = new wxStaticText(this, wxID_ANY, {});
    UpdateCountdown();
    buttons.Insert(0, countdown, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);
    auto cancel = [this](wxEvent &event) { CancelCountdown(); event.Skip(); };
    Bind(wxEVT_CHAR_HOOK, cancel);
    auto watch = [&](wxWindow &window) {
      window.Bind(wxEVT_LEFT_DOWN, cancel);
      window.Bind(wxEVT_RIGHT_DOWN, cancel);
      window.Bind(wxEVT_MOUSEWHEEL, cancel);
    };
    watch(*this);
    for (auto *child : GetChildren()) watch(*child);
    timer.Start(1000);
  }
  void CancelCountdown() {
    timer.Stop();
    if (countdown) countdown->Hide();
  }
  bool IsCountingDown() const { return timer.IsRunning(); }
private:
  void UpdateCountdown() {
    countdown->SetLabel(wxString::Format(_("Closing in %d s"), remaining));
  }
  wxTimer timer;
  int remaining = 10;
  wxStaticText *countdown = nullptr;
};

inline wxString FindingLabel(mvr::Finding finding) {
  using enum mvr::Finding;
  switch (finding) {
    case Completed: return _("Missing IDs filled from the other ID field");
    case Conflict: return _("Conflicting text IDs replaced by numeric IDs");
    case Invalid: return _("Invalid numeric IDs left unassigned");
    case Empty: return _("Empty network or protocol entries removed");
    case Symbol: return _("Symbol references repaired");
    case Retained: return _("GDTF replacements retained");
    case Applied: return _("GDTF replacements validated and applied");
    case Missing: return _("Fixtures without an available GDTF");
    case Rejected: return _("Incompatible GDTF replacements skipped");
    case Error: return _("Errors requiring review");
    case Warning: return _("Other warnings");
  }
  return {};
}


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
        report.messages.push_back({level == wxLOG_Error ? "native_reader" : "native_warning",
                                   message.ToStdString(wxConvUTF8)});
      else if (previous)
        previous->LogRecord(level, message, info);
    }
    MvrImportReport &report;
    wxLog *previous;
  };

  ImportResultDialog *Present(wxWindow *parent, bool succeeded,
                    std::vector<MvrImportDiagnostic> &issues,
                    const MvrScene *scene = nullptr) const {
    issues.insert(issues.end(), messages.begin(), messages.end());
    if (issues.empty() && !scene) return nullptr;
    if (!succeeded) {
      wxRichMessageDialog failure(parent, _("Failed to import MVR file."),
                                  _("MVR import"), wxOK | wxICON_ERROR);
      failure.ShowDetailedText(Details(issues));
      failure.ShowModal();
      return nullptr;
    }

    auto *dialog = new ImportResultDialog(parent);
    auto *box = new wxBoxSizer(wxVERTICAL);
    const mvr::ImportSummary report(issues, scene);
    wxString summary = _("MVR import completed");
    if (scene)
      summary += "\n" + wxString::Format(_(L"Fixtures %d \u00B7 DMX assignments %d"),
                                           int(scene->fixtures.size()), report.assignments);
    for (const auto &[group, count] : report.counts)
      summary += "\n" + FindingLabel(group) + wxString::Format(" (%d)", count);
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
    if (!report.counts.contains(mvr::Finding::Error)) dialog->StartCountdown(*buttons);
    expand->Enable(!issues.empty());
    dialog->SetSizerAndFit(box);
    // Keep an independent copy. The import result expires before user interaction.
    expand->Bind(wxEVT_BUTTON, [dialog, details, expand, issues](wxCommandEvent &) {
      dialog->CancelCountdown();
      details->ChangeValue(Details(issues));
      details->Show();
      expand->Disable();
      dialog->Fit();
      dialog->Layout();
    });
    dialog->SetEscapeId(wxID_CLOSE);
    dialog->Bind(wxEVT_BUTTON, [dialog](wxCommandEvent &) { dialog->Close(); }, wxID_CLOSE);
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
  std::vector<MvrImportDiagnostic> messages;
};
} // namespace gui
