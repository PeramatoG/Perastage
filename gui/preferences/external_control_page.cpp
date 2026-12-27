#include "preferences/external_control_page.h"
#include "filesystem_path_utils.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "update/update_channel.h"

#include "guiconfigservices.h"

#include <array>
#include <wx/app.h>
#include <wx/choice.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/process.h>
#include <wx/sizer.h>
#include <wx/stdpaths.h>

namespace {
using local_access::Client;
constexpr std::array keys{"codex", "claude", "vscode", "lmstudio", "generic"};
constexpr auto clientKey = "ui_mcp_client";

std::filesystem::path StoreAlias() {
#ifdef _WIN32
  wxString local;
  if (!wxGetEnv("LOCALAPPDATA", &local) || local.empty()) return {};
  auto path = std::filesystem::path(local.ToStdWstring()) /
              L"Microsoft/WindowsApps/perastage-cli.exe";
  // Inspect the alias itself, without executing a PATH candidate.
  WIN32_FIND_DATAW data{};
  HANDLE find = FindFirstFileW(path.c_str(), &data);
  if (find == INVALID_HANDLE_VALUE) return {};
  FindClose(find);
  if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
      data.dwReserved0 == IO_REPARSE_TAG_APPEXECLINK) return path;
#endif
  return {};
}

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
  const auto channel = gui::update::ProcessChannel();
  return local_access::Detect(
      PathUtils::PathFromUtf8(wxStandardPaths::Get().GetExecutablePath().ToStdString(wxConvUTF8)),
      PathUtils::PathFromUtf8(image.ToStdString(wxConvUTF8)),
      channel != gui::update::Channel::Direct,
      channel == gui::update::Channel::Store ? StoreAlias() : std::filesystem::path{});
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
  if (installation_.aliasMissing)
    add(new wxStaticText(this, wxID_ANY, _("MSIX alias missing or disabled. Check App execution aliases in Windows Settings.")));
  else if (installation_.command.empty())
    add(new wxStaticText(this, wxID_ANY, _("External launch unavailable. Check the installation and executable paths.")));
  add(new wxStaticText(this, wxID_ANY, _("MCP client")));
  client_ = new wxChoice(this, wxID_ANY);
  for (const auto *name : {"Codex Desktop / CLI", "Claude Desktop", "Visual Studio Code",
                           "LM Studio", "JSON (mcpServers)"})
    client_->Append(wxString::FromUTF8(name));
  client_->SetSelection(0);
  add(client_);
  hint_ = new wxStaticText(this, wxID_ANY, {});
  add(hint_);
  client_->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { UpdateHint(); });
  auto *copy = new wxButton(this, wxID_ANY, _("Copy configuration"));
  add(copy);
  copy->Enable(!installation_.command.empty());
  copy->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
    const auto config = installation_.Configuration(static_cast<Client>(client_->GetSelection()));
    wxClipboardLocker clipboard;
    const bool copied = !!clipboard && wxTheClipboard->SetData(
        new wxTextDataObject(wxString::FromUTF8(config)));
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
  help->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
    wxCommandEvent event(wxEVT_MENU, ID_Help_Help);
    event.SetString("mcp");
    event.SetEventObject(this);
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

void ExternalControlPage::LoadPreferences(const IGuiPreferencesService &prefs) {
  const auto key = prefs.GetValue(clientKey);
  for (size_t i = 0; i < keys.size(); ++i)
    if (key == keys[i]) client_->SetSelection(static_cast<int>(i));
  UpdateHint();
  UpdateStatus();
}

void ExternalControlPage::ApplyPreferences(IGuiPreferencesService &prefs) {
  const auto key = keys.at(client_->GetSelection());
  if (prefs.GetValue(clientKey).value_or(keys.front()) != key)
    prefs.SetValue(clientKey, key);
}

void ExternalControlPage::UpdateHint() {
  wxString destination;
  switch (static_cast<Client>(client_->GetSelection())) {
  case Client::Codex: destination = "~/.codex/config.toml"; break;
  case Client::Claude: destination = "claude_desktop_config.json"; break;
  case Client::VSCode: destination = "MCP: Open User Configuration (mcp.json)"; break;
  case Client::LMStudio: destination = "Program > Install > Edit mcp.json"; break;
  case Client::Generic: destination = "mcpServers"; break;
  }
  hint_->SetLabel(wxString::Format(_("Merge into %s"), destination));
  hint_->Wrap(FromDIP(480));
  result_->SetLabel({});
  Layout();
  FitInside();
}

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
  result_->SetLabel(ok ? _("Test passed") : _("Communication failed. Check the executables and local access."));
  Layout();
}
