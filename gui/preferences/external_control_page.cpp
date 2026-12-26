#include "preferences/external_control_page.h"
#include "filesystem_path_utils.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "update/update_channel.h"

#include <wx/app.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/process.h>
#include <wx/sizer.h>
#include <wx/stdpaths.h>

namespace {
local_access::Installation Installed() {
  wxString image;
#ifdef __linux__
  // An AppImage mount disappears at exit. Never copy a path inside it.
  wxString mount;
  if (wxGetEnv("APPDIR", &mount) && !mount.empty() &&
      wxStandardPaths::Get().GetExecutablePath().StartsWith(mount + "/") &&
      !wxGetEnv("APPIMAGE", &image))
    image = mount; // Detect rejects a directory as a launch command.
#endif
  return local_access::Detect(
      PathUtils::PathFromUtf8(wxStandardPaths::Get().GetExecutablePath().ToStdString(wxConvUTF8)),
      PathUtils::PathFromUtf8(image.ToStdString(wxConvUTF8)),
      gui::update::ProcessChannel() != gui::update::Channel::Direct);
}
} // namespace

ExternalControlPage::ExternalControlPage(wxWindow *parent, local_access::Session &session)
    : PreferencesPage(parent), session_(session), installation_(Installed()) {
  auto *box = new wxBoxSizer(wxVERTICAL);
  auto add = [&](wxWindow *control) { box->Add(control, 0, wxALL, FromDIP(6)); };
  allow_ = new wxCheckBox(this, wxID_ANY, _("Allow local CLI/MCP access"));
  add(allow_);
  add(new wxStaticText(this, wxID_ANY, _("Experimental. Applies only to this session. Any local process can read or edit the active project without authentication.")));
  status_ = new wxStaticText(this, wxID_ANY, {});
  add(status_);
  add(new wxStaticText(this, wxID_ANY, installation_.adapter.empty() ?
      _("MCP adapter missing") : _("MCP adapter installed")));
  add(new wxStaticText(this, wxID_ANY, installation_.cli.empty() ?
      _("CLI missing") : _("CLI installed")));
  if (installation_.configuration.empty())
    add(new wxStaticText(this, wxID_ANY, _("Use the standalone desktop distribution to configure a local MCP client.")));
  auto *copy = new wxButton(this, wxID_ANY, _("Copy configuration"));
  add(copy);
  copy->Enable(!installation_.configuration.empty());
  copy->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
    wxClipboardLocker clipboard;
    const bool copied = !!clipboard && wxTheClipboard->SetData(
        new wxTextDataObject(wxString::FromUTF8(installation_.configuration)));
    if (copied) wxTheClipboard->Flush();
    result_->SetLabel(copied ? _("Configuration copied") : _("Clipboard unavailable"));
    Layout();
  });
  test_ = new wxButton(this, wxID_ANY, _("Test installation"));
  add(test_);
  test_->Enable(!installation_.adapter.empty() && !installation_.cli.empty());
  test_->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Probe(true); });
  result_ = new wxStaticText(this, wxID_ANY, {});
  add(result_);
  auto *help = new wxButton(this, wxID_ANY, _("Help"));
  add(help);
  help->Bind(wxEVT_BUTTON, [](wxCommandEvent &) {
    wxCommandEvent event(wxEVT_MENU, ID_Help_Help);
    wxTheApp->GetTopWindow()->GetEventHandler()->ProcessEvent(event);
  });
  Bind(wxEVT_END_PROCESS, [this](wxProcessEvent &event) {
    if (!process_ || event.GetPid() != process_->GetPid()) return;
    timer_.Stop();
    delete process_;
    process_ = nullptr;
    if (event.GetExitCode() == 0 && checkingAdapter_) Probe(false);
    else Finish(event.GetExitCode() == 0);
  });
  Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
    if (!process_) return;
    StopProbe();
    Finish(false);
  }, timer_.GetId());
  SetSizer(box);
  PrepareLayout();
}

ExternalControlPage::~ExternalControlPage() { StopProbe(); }

void ExternalControlPage::StopProbe() {
  timer_.Stop();
  if (process_) {
    const auto pid = process_->GetPid();
    process_->Detach();
    process_ = nullptr;
    wxProcess::Kill(pid, wxSIGKILL);
  }
}

void ExternalControlPage::LoadPreferences(const IGuiPreferencesService &) { UpdateStatus(); }

void ExternalControlPage::UpdateStatus() {
  using local_access::State;
  const auto state = session_.Current();
  allow_->SetValue(state == State::Listening);
  status_->SetLabel(state == State::Listening ? _("Listening on 127.0.0.1:49155") :
      state == State::Disabled ? _("Disabled") : _("Unavailable. Check whether port 49155 is in use."));
  Layout();
}

bool ExternalControlPage::Commit() {
  const bool ok = session_.Set(allow_->GetValue());
  UpdateStatus();
  result_->SetLabel({});
  return ok;
}

// Direct argv only. Probe the running instance only when this session owns the port.
void ExternalControlPage::Probe(bool adapter) {
  checkingAdapter_ = adapter;
  test_->Disable();
  const auto file = wxString::FromUTF8(PathUtils::PathToUtf8(adapter ? installation_.adapter : installation_.cli)).ToStdWstring();
  const bool live = !adapter && session_.Current() == local_access::State::Listening;
  const wchar_t *args[] = {file.c_str(), live ? L"live" : L"--version",
                          live ? L"query" : nullptr, live ? L"scene.summary" : nullptr, nullptr};
  process_ = new wxProcess(this);
  process_->Redirect();
  if (wxExecute(args, wxEXEC_ASYNC | wxEXEC_HIDE_CONSOLE, process_) <= 0) {
    delete process_;
    process_ = nullptr;
    Finish(false);
    return;
  }
  timer_.StartOnce(6000);
}

void ExternalControlPage::Finish(bool ok) {
  test_->Enable();
  result_->SetLabel(ok ? _("Test passed") : _("Test failed"));
  Layout();
}
