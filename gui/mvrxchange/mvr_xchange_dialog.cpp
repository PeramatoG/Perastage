#include "mvr_xchange_dialog.h"
#include "runtime_storage.h"
#include "diagnostics/DiagnosticLogger.h"
#include <wx/checkbox.h>
#include "../mainwindow.h"
#include "xchange/mvr_xchange_import.h"
#include "filesystem_path_utils.h"
#include <algorithm>
#include <wx/clipbrd.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/settings.h>
#include <wx/display.h>



namespace {

// Formats bytes for the MVR file list.
wxString FormatFileSize(std::uint64_t bytes) {
  if (bytes >= 1024u * 1024u)
    return wxString::Format("%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
  if (bytes >= 1024u)
    return wxString::Format("%.1f KB", static_cast<double>(bytes) / 1024.0);
  return wxString::Format("%llu B", static_cast<unsigned long long>(bytes));
}

// Returns the most useful display name for a remote station.
std::string StationDisplayName(const MvrXchangeRemoteStation &station) {
  if (!station.stationName.empty()) return station.stationName;
  if (!station.serviceInstanceName.empty()) return station.serviceInstanceName;
  if (!station.ipAddress.empty()) return station.ipAddress + ":" + std::to_string(station.port);
  return "Unknown station";
}

// Returns the most useful display name for an advertised MVR file.
std::string CommitDisplayName(const MvrXchangeCommit &commit) {
  if (!commit.fileName.empty()) return commit.fileName;
  if (!commit.comment.empty()) return commit.comment;
  return commit.fileUuid;
}

// Returns a filesystem-safe MVR filename from advertised commit metadata.
wxString RequestedMvrFileName(const std::string &fileName, const std::string &fileUuid) {
  wxString name = wxString::FromUTF8(fileName.empty() ? fileUuid : fileName);
  name.Trim(true).Trim(false);
  if (name.empty())
    name = "requested-mvr";

  for (wxString::iterator it = name.begin(); it != name.end(); ++it) {
    if (*it == '/' || *it == '\\' || *it == ':' || *it == '*' ||
        *it == '?' || *it == '"' || *it == '<' || *it == '>' ||
        *it == '|') {
      *it = '_';
    }
  }

  wxFileName filename(name);
  if (filename.GetExt().IsEmpty())
    filename.SetExt("mvr");
  return filename.GetFullName();
}

} // namespace

// Creates the MVR-xchange dialog and loads persisted settings.
MvrXchangeDialog::MvrXchangeDialog(wxWindow *parent, std::function<std::size_t()> sceneEpoch)
    : wxDialog(parent, wxID_ANY, "MVR-xchange", wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      sceneEpoch_(std::move(sceneEpoch)), settings_(LoadMvrXchangeSettings()), service_(std::make_unique<MvrXchangeService>()) {
  service_->SetLogCallback([this](const std::string &message) {
    std::lock_guard lock(pendingLogsMutex_);
    if (pendingLogs_.size() == 128) pendingLogs_.pop_front();
    pendingLogs_.push_back(message.substr(0, 2048));
  });
  Bind(wxEVT_TIMER, &MvrXchangeDialog::FlushLogs, this, logTimer_.GetId());
  logTimer_.Start(100);
  BuildLayout();
  for (const auto &line : diagnostics::DiagnosticLogger::RecentLines(256))
    if (line.find("MVR-xchange") != std::string::npos) AppendLog(wxString::FromUTF8(line));
  RefreshState();
}

// Detaches callbacks and stops the service before dialog controls are destroyed.
MvrXchangeDialog::~MvrXchangeDialog() {
  shuttingDown_ = true;
  logTimer_.Stop();
  if (service_) {
    sessionStop_.RequestStop();
    service_->RequestStop();
    tasks_.Shutdown();
    service_->SetLogCallback(nullptr);
    service_->Stop();
  }
  logCtrl_ = nullptr;
}

// Builds the dialog controls for service status, settings, file requests, and logging.
void MvrXchangeDialog::BuildLayout() {
  SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));

  auto *root = new wxBoxSizer(wxVERTICAL);
  auto *title = new wxStaticText(this, wxID_ANY, _("MVR-xchange"));
  wxFont titleFont = title->GetFont();
  titleFont.SetPointSize(titleFont.GetPointSize() + 4);
  titleFont.SetWeight(wxFONTWEIGHT_BOLD);
  title->SetFont(titleFont);
  auto *subtitle = new wxStaticText(
      this, wxID_ANY,
      _("Publish the current scene or request advertised MVR revisions from compatible TCP Mode stations."));
  subtitle->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
  root->Add(title, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(8));
  root->Add(subtitle, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));

  auto *settingsBox = new wxStaticBoxSizer(wxVERTICAL, this, _("Station settings"));
  statusText_ = new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Stopped"));
  stationNameCtrl_ = new wxTextCtrl(settingsBox->GetStaticBox(), wxID_ANY, wxString::FromUTF8(settings_.stationName));
  stationNameCtrl_->SetSelection(0, 0);
  stationNameCtrl_->SetInsertionPoint(0);
  stationNameCtrl_->ShowPosition(0);
  groupNameCtrl_ = new wxTextCtrl(settingsBox->GetStaticBox(), wxID_ANY, wxString::FromUTF8(settings_.groupName));
  stationUuidCtrl_ = new wxTextCtrl(settingsBox->GetStaticBox(), wxID_ANY, wxString::FromUTF8(settings_.stationUuid), wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
  portCtrl_ = new wxTextCtrl(settingsBox->GetStaticBox(), wxID_ANY, settings_.port > 0 ? wxString::Format("%d", settings_.port) : wxString("Auto"));
  interfaceChoice_ = new wxChoice(settingsBox->GetStaticBox(), wxID_ANY);
  RefreshInterfaces();
  auto *statusRow = new wxBoxSizer(wxHORIZONTAL);
  statusRow->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Status:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  statusRow->Add(statusText_, 1, wxALIGN_CENTER_VERTICAL);
  settingsBox->Add(statusRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(5));
  auto *settingsGrid = new wxFlexGridSizer(4, FromDIP(4), FromDIP(6));
  settingsGrid->AddGrowableCol(1, 1);
  settingsGrid->AddGrowableCol(3, 1);
  settingsGrid->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Station name:")), 0, wxALIGN_CENTER_VERTICAL); settingsGrid->Add(stationNameCtrl_, 1, wxEXPAND);
  settingsGrid->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Group name:")), 0, wxALIGN_CENTER_VERTICAL); settingsGrid->Add(groupNameCtrl_, 1, wxEXPAND);
  settingsGrid->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Station UUID:")), 0, wxALIGN_CENTER_VERTICAL); settingsGrid->Add(stationUuidCtrl_, 1, wxEXPAND);
  settingsGrid->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("TCP port:")), 0, wxALIGN_CENTER_VERTICAL); settingsGrid->Add(portCtrl_, 1, wxEXPAND);
  settingsBox->Add(settingsGrid, 0, wxEXPAND | wxALL, FromDIP(5));
  auto *interfaceRow = new wxBoxSizer(wxHORIZONTAL);
  interfaceRow->Add(new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY, _("Network interface:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  interfaceRow->Add(interfaceChoice_, 1, wxEXPAND);
  refreshButton_ = new wxButton(settingsBox->GetStaticBox(), wxID_ANY, _("Refresh"));
  refreshButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { RefreshInterfaces(); });
  interfaceRow->Add(refreshButton_, 0, wxLEFT, 6);
  auto *trace = new wxCheckBox(settingsBox->GetStaticBox(), wxID_ANY, _("Trace discovery"));
  trace->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &e) { service_->SetTrace(e.IsChecked()); });
  interfaceRow->Add(trace, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);
  settingsBox->Add(interfaceRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(5));
  auto *notice = new wxStaticText(settingsBox->GetStaticBox(), wxID_ANY,
      _("Use a trusted network. Anyone who can reach this service can download published files without signing in. Auto selects one IPv4 interface."));
  notice->Wrap(FromDIP(820));
  settingsBox->Add(notice, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(5));
  root->Add(settingsBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));

  auto *remoteBox = new wxStaticBoxSizer(wxVERTICAL, this, _("Remote stations and MVR files"));
  remoteStationsText_ = new wxStaticText(remoteBox->GetStaticBox(), wxID_ANY, _("0 discovered, 0 incoming joined, 0 outgoing joined"));
  remoteStationsText_->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
  remoteBox->Add(remoteStationsText_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(5));
  const int flags = wxDATAVIEW_COL_RESIZABLE | wxDATAVIEW_COL_SORTABLE;
  remoteBox->Add(new wxStaticText(remoteBox->GetStaticBox(), wxID_ANY, _("Stations")), 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(5));
  stationsList_ = new wxDataViewListCtrl(remoteBox->GetStaticBox(), wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 85)), wxDV_ROW_LINES | wxDV_SINGLE | wxVSCROLL);
  stationsList_->AppendTextColumn(_("Station"), wxDATAVIEW_CELL_INERT, FromDIP(210), wxALIGN_LEFT, flags);
  stationsList_->AppendTextColumn(_("Membership"), wxDATAVIEW_CELL_INERT, FromDIP(130), wxALIGN_LEFT, flags);
  stationsList_->AppendTextColumn(_("Endpoint"), wxDATAVIEW_CELL_INERT, FromDIP(155), wxALIGN_LEFT, flags);
  stationsList_->AppendTextColumn(_("Station UUID"), wxDATAVIEW_CELL_INERT, FromDIP(260), wxALIGN_LEFT, flags);
  stationsList_->SetMinSize(FromDIP(wxSize(-1, 65)));
  remoteBox->Add(stationsList_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(5));
  remoteBox->Add(new wxStaticText(remoteBox->GetStaticBox(), wxID_ANY, _("Advertised MVR files")), 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(5));
  availableFilesList_ = new wxDataViewListCtrl(remoteBox->GetStaticBox(), wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 100)), wxDV_ROW_LINES | wxDV_SINGLE | wxVSCROLL);
  availableFilesList_->AppendTextColumn(_("Station"), wxDATAVIEW_CELL_INERT, FromDIP(145), wxALIGN_LEFT, flags);
  availableFilesList_->AppendTextColumn(_("MVR file"), wxDATAVIEW_CELL_INERT, FromDIP(220), wxALIGN_LEFT, flags);
  availableFilesList_->AppendTextColumn(_("Size"), wxDATAVIEW_CELL_INERT, FromDIP(65), wxALIGN_LEFT, flags);
  availableFilesList_->AppendTextColumn(_("File UUID"), wxDATAVIEW_CELL_INERT, FromDIP(210), wxALIGN_LEFT, flags);
  availableFilesList_->AppendTextColumn(_("Comment"), wxDATAVIEW_CELL_INERT, FromDIP(180), wxALIGN_LEFT, flags);
  availableFilesList_->SetMinSize(FromDIP(wxSize(-1, 65)));
  remoteBox->Add(availableFilesList_, 1, wxEXPAND | wxALL, FromDIP(5));
  root->Add(remoteBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));

  auto *logBox = new wxStaticBoxSizer(wxVERTICAL, this, _("Log"));
  auto *logActions = new wxBoxSizer(wxHORIZONTAL);
  copyLogButton_ = new wxButton(logBox->GetStaticBox(), wxID_ANY, _("Copy Log"));
  logCtrl_ = new wxTextCtrl(logBox->GetStaticBox(), wxID_ANY, {}, wxDefaultPosition, FromDIP(wxSize(-1, 65)), wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
  ApplyConsoleLogStyle();
  logActions->Add(logCtrl_, 1, wxEXPAND | wxRIGHT, FromDIP(6));
  logActions->Add(copyLogButton_, 0, wxALIGN_TOP);
  logBox->Add(logActions, 0, wxEXPAND | wxALL, FromDIP(5));
  root->Add(logBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));

  auto *buttons = new wxBoxSizer(wxHORIZONTAL);
  startButton_ = new wxButton(this, wxID_ANY, _("Start"));
  stopButton_ = new wxButton(this, wxID_ANY, _("Stop"));
  discoverButton_ = new wxButton(this, wxID_ANY, _("Discover Now"));
  publishButton_ = new wxButton(this, wxID_ANY, _("Publish Current MVR"));
  requestButton_ = new wxButton(this, wxID_ANY, _("Request Selected MVR"));
  buttons->Add(startButton_, 0, wxRIGHT, 8);
  buttons->Add(stopButton_, 0, wxRIGHT, 8);
  buttons->Add(discoverButton_, 0, wxRIGHT, 8);
  buttons->AddStretchSpacer();
  buttons->Add(publishButton_, 0, wxRIGHT, 8);
  buttons->Add(requestButton_, 0, wxRIGHT, 8);
  buttons->Add(new wxButton(this, wxID_CLOSE, _("Close")), 0);
  root->Add(buttons, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));

  SetSizer(root);
  // Keep the initial dialog within the parent monitor's usable work area.
  const int displayIndex = wxDisplay::GetFromWindow(GetParent() ? GetParent() : this);
  const wxRect workArea = wxDisplay(displayIndex == wxNOT_FOUND ? 0 : displayIndex).GetClientArea();
  const wxSize minimum = ClientToWindowSize(root->CalcMin());
  SetMinSize(wxSize(std::min(minimum.x, workArea.width),
                    std::min(minimum.y, workArea.height)));
  const wxSize preferred = FromDIP(wxSize(1050, 680));
  SetSize(wxSize(std::min(workArea.width, std::max(minimum.x, preferred.x)),
                 std::min(workArea.height, std::max(minimum.y, preferred.y))));
  Move(workArea.x + (workArea.width - GetSize().x) / 2,
       workArea.y + (workArea.height - GetSize().y) / 2);
  Layout();
  startButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnStart, this);
  stopButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnStop, this);
  publishButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnPublish, this);
  requestButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnRequest, this);
  discoverButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnDiscover, this);
  copyLogButton_->Bind(wxEVT_BUTTON, &MvrXchangeDialog::OnCopyLog, this);
  availableFilesList_->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &MvrXchangeDialog::OnAvailableFileActivated, this);
  Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Close(); }, wxID_CLOSE);
  Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) { EndModal(wxID_CANCEL); });
  Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CANCEL); }, wxID_CANCEL);
  startButton_->SetFocus();
  CallAfter([this] {
    if (shuttingDown_ || IsBeingDeleted() || !stationNameCtrl_) return;
    stationNameCtrl_->SetInsertionPoint(0);
    stationNameCtrl_->ShowPosition(0);
  });
}

void MvrXchangeDialog::RefreshInterfaces() {
  const int index = interfaceChoice_->GetSelection();
  if (index >= 0) settings_.selectedInterfaceId = index ? interfaces_.at(index - 1).id : std::string{};
  interfaceChoice_->Clear();
  interfaceChoice_->Append(_("Auto / One IPv4 interface"));
  interfaces_ = ListMvrXchangeNetworkInterfaces();
  int selectedInterfaceIndex = 0;
  for (std::size_t i = 0; i < interfaces_.size(); ++i) {
    interfaceChoice_->Append(wxString::FromUTF8(FormatMvrXchangeNetworkInterface(interfaces_[i])));
    if (!settings_.selectedInterfaceId.empty() && (settings_.selectedInterfaceId == interfaces_[i].id || settings_.selectedInterfaceId == interfaces_[i].ipv4Address)) selectedInterfaceIndex = static_cast<int>(i + 1);
  }
  if (selectedInterfaceIndex == 0 && !settings_.selectedInterfaceId.empty()) {
    // Keep an unavailable saved interface selected until the user changes it.
    interfaces_.push_back({settings_.selectedInterfaceId, {}, {}, false, false});
    interfaceChoice_->Append(wxString::Format(
        _("%s (%s)"), wxString::FromUTF8(settings_.selectedInterfaceId), _("Unavailable")));
    selectedInterfaceIndex = static_cast<int>(interfaces_.size());
  }
  interfaceChoice_->SetSelection(selectedInterfaceIndex);
}

// Refreshes status labels, remote file rows, and button enablement from the service state.
void MvrXchangeDialog::RefreshState() {
  if (shuttingDown_ || IsBeingDeleted() || !statusText_) return;
  const bool idle = Idle();
  const bool configurable = idle && !service_->IsRunning();
  interfaceChoice_->Enable(configurable);
  refreshButton_->Enable(configurable);
  portCtrl_->Enable(configurable);
  stationNameCtrl_->Enable(configurable);
  groupNameCtrl_->Enable(configurable);
  if (!idle) {
    startButton_->Disable();
    requestButton_->Disable();
    publishButton_->Disable();
    discoverButton_->Disable();
    stopButton_->Enable(!activity_.Stopping());
    return;
  }
  const bool running = service_->IsRunning();
  const wxString endpoint = wxString::FromUTF8(service_->InterfaceDescription()) + wxString::Format(":%d", service_->Port());
  statusText_->SetLabel(running ? wxString(_("Running on ")) + endpoint : wxString(_("Stopped")));
  startButton_->Enable(!running);
  stopButton_->Enable(running);
  publishButton_->Enable(running);
  discoverButton_->Enable(running);
  const auto stations = service_->GetKnownStations();
  RefreshStations(stations);
  RefreshAvailableFiles(stations);
  requestButton_->Enable(running && SelectedAvailableFile().has_value());
  std::size_t discovered = 0;
  std::size_t incoming = 0;
  std::size_t outgoing = 0;
  for (const auto &station : stations) {
    if (station.discovered) ++discovered;
    if (station.incomingJoined) ++incoming;
    if (station.outgoingJoined) ++outgoing;
  }
  if (remoteStationsText_) {
    remoteStationsText_->SetLabel(wxString::Format(_("%zu discovered, %zu incoming joined, %zu outgoing joined"), discovered, incoming, outgoing));
  }
}

// Rebuilds the station list from discovery and protocol membership state.
void MvrXchangeDialog::RefreshStations(const std::vector<MvrXchangeRemoteStation> &stations) {
  if (!stationsList_) return;
  stationsList_->DeleteAllItems();
  for (const auto &station : stations) {
    std::string membership = station.left ? "Left" : station.incomingJoined && station.outgoingJoined ? "Joined both ways" :
                             station.incomingJoined ? "Incoming joined" : station.outgoingJoined ? "Outgoing joined" :
                             station.discovered ? "Discovered" : "Offline";
    const std::string endpoint = station.ipAddress.empty() ? std::string{} : station.ipAddress + (station.port > 0 ? ":" + std::to_string(station.port) : std::string{});
    wxVector<wxVariant> row;
    row.push_back(wxVariant(wxString::FromUTF8(StationDisplayName(station))));
    row.push_back(wxVariant(wxString::FromUTF8(membership)));
    row.push_back(wxVariant(wxString::FromUTF8(endpoint)));
    row.push_back(wxVariant(wxString::FromUTF8(station.stationUuid)));
    stationsList_->AppendItem(row);
  }
}

// Rebuilds the remote MVR file list from advertised station commit metadata.
void MvrXchangeDialog::RefreshAvailableFiles(const std::vector<MvrXchangeRemoteStation> &stations) {
  if (!availableFilesList_) return;
  const auto selected = SelectedAvailableFile();
  availableFiles_.clear();
  availableFilesList_->DeleteAllItems();
  for (const auto &station : stations) {
    if (station.left || !(station.incomingJoined || station.outgoingJoined)) continue;
    for (const auto &commit : station.commits) {
      AvailableMvrFile file;
      file.stationUuid = station.stationUuid;
      file.stationName = StationDisplayName(station);
      file.fileUuid = commit.fileUuid;
      file.fileName = CommitDisplayName(commit);
      file.comment = commit.comment;
      file.fileSize = commit.declaredFileSizeSpecified ? commit.declaredFileSize : commit.FileSize();
      availableFiles_.push_back(file);
      wxVector<wxVariant> row;
      row.push_back(wxVariant(wxString::FromUTF8(file.stationName)));
      row.push_back(wxVariant(wxString::FromUTF8(file.fileName)));
      row.push_back(wxVariant(FormatFileSize(file.fileSize)));
      row.push_back(wxVariant(wxString::FromUTF8(file.fileUuid)));
      row.push_back(wxVariant(wxString::FromUTF8(file.comment)));
      availableFilesList_->AppendItem(row);
    }
  }
  if (!availableFiles_.empty()) {
    const auto found = std::find_if(availableFiles_.begin(), availableFiles_.end(), [&](const auto &file) {
      return selected && file.stationUuid == selected->stationUuid && file.fileUuid == selected->fileUuid;
    });
    availableFilesList_->SelectRow(found == availableFiles_.end() ? 0 : found - availableFiles_.begin());
  }
}

// Applies the same font and color style used by the Console panel output.
void MvrXchangeDialog::ApplyConsoleLogStyle() {
  if (!logCtrl_) return;
  const wxFont consoleFont(10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
  const wxColour consoleText(0, 255, 0);
  logCtrl_->SetBackgroundColour(*wxBLACK);
  logCtrl_->SetForegroundColour(consoleText);
  logCtrl_->SetFont(consoleFont);
  logCtrl_->SetDefaultStyle(wxTextAttr(consoleText, *wxBLACK, consoleFont));
}

void MvrXchangeDialog::FlushLogs(wxTimerEvent &) {
  if (auto complete = tasks_.TakeReady()) {
    complete();
    if (closeCode_) return;
  }
  std::deque<std::string> logs;
  {
    std::lock_guard lock(pendingLogsMutex_);
    logs.swap(pendingLogs_);
  }
  if (logs.empty()) return;
  wxString batch;
  for (const auto &message : logs) batch += wxString::FromUTF8(message) + "\n";
  AppendLog(batch);
  RefreshState();
}

// Appends a status line to the dialog log area.
void MvrXchangeDialog::AppendLog(const wxString &message) {
  if (shuttingDown_ || IsBeingDeleted() || !logCtrl_) return;
  ApplyConsoleLogStyle();
  if (logCtrl_->GetLastPosition() > 256 * 1024)
    logCtrl_->Remove(0, logCtrl_->GetLastPosition() - 128 * 1024);
  logCtrl_->AppendText(message);
  if (!message.EndsWith("\n")) logCtrl_->AppendText("\n");
}

// Starts the MVR-xchange publisher with the current dialog settings.
void MvrXchangeDialog::OnStart(wxCommandEvent &) {
  if (!Idle()) return;
  settings_.stationName = stationNameCtrl_->GetValue().ToStdString();
  settings_.groupName = groupNameCtrl_->GetValue().ToStdString();
  long port = 0;
  if (portCtrl_->GetValue().ToLong(&port)) settings_.port = static_cast<int>(port); else settings_.port = 0;
  const int selectedInterfaceIndex = interfaceChoice_ ? interfaceChoice_->GetSelection() : 0;
  settings_.selectedInterfaceId = selectedInterfaceIndex > 0 && static_cast<std::size_t>(selectedInterfaceIndex - 1) < interfaces_.size() ? interfaces_[static_cast<std::size_t>(selectedInterfaceIndex - 1)].id : std::string{};
  SaveMvrXchangeSettings(settings_);
  sessionStop_ = {};
  Run(startButton_->GetLabel(), [service = service_.get(), settings = settings_,
                                 canceled = sessionStop_.GetToken()] {
    return service->Start(settings, canceled);
  });
}

// Deliver results only from the owner timer. A pending stop takes priority
// over every completion, including a download that already finished.
void MvrXchangeDialog::Run(const wxString &activity, std::function<bool()> work,
                            std::function<void()> complete) {
  if (!activity_.Begin()) return;
  statusText_->SetLabel(activity + _("..."));
  RefreshState();
  try {
    tasks_.Start([work = std::move(work)](auto) { return work(); },
                 [this, activity, complete = std::move(complete)](auto &result) {
      try {
        const bool ok = result.get();
        if (!activity_.Stopping() && !ok) AppendLog(activity + " - " + _("Error"));
        if (!activity_.Stopping() && ok && complete) complete();
      } catch (const std::exception &error) {
        AppendLog(wxString::FromUTF8(error.what()));
      } catch (...) {
        AppendLog(_("Error"));
      }
      if (activity_.FinishWork()) FinishStop();
      else RefreshState();
    });
  } catch (const std::exception &error) {
    if (activity_.FinishWork()) return FinishStop();
    AppendLog(wxString::FromUTF8(error.what()));
    RefreshState();
  }
}

void MvrXchangeDialog::EndModal(int code) {
  closeCode_ = code;
  StopSession();
}

void MvrXchangeDialog::StopSession() {
  if (activity_.Stopping()) return;
  const bool ready = activity_.RequestStop();
  statusText_->SetLabel(_("Canceling..."));
  RefreshState();
  sessionStop_.RequestStop();
  service_->RequestStop();
  if (ready) FinishStop();
}

void MvrXchangeDialog::FinishStop() {
  try {
    tasks_.Start([service = service_.get()](auto) { service->Stop(); },
                 [this](auto &result) {
      try {
        result.get();
      } catch (...) {
        AppendLog(_("Error"));
      }
      activity_.FinishStop();
      if (closeCode_) wxDialog::EndModal(*closeCode_);
      else RefreshState();
    });
  } catch (const std::exception &error) {
    activity_.FinishStop();
    closeCode_.reset();
    AppendLog(wxString::FromUTF8(error.what()));
    RefreshState();
  }
}

void MvrXchangeDialog::OnStop(wxCommandEvent &) { StopSession(); }

void MvrXchangeDialog::OnDiscover(wxCommandEvent &) {
  if (!Idle()) return;
  auto result = std::make_shared<MvrXchangeService::DiscoveryResult>();
  Run(discoverButton_->GetLabel(), [service = service_.get(), result] {
    *result = service->DiscoverNow();
    return result->sent;
  }, [this, result] {
    AppendLog(wxString::Format(_("Discovery complete. New %d, rediscovered %d."),
                               result->added, result->refreshed));
  });
}

void MvrXchangeDialog::OnPublish(wxCommandEvent &) {
  if (!activity_.Begin()) return;
  statusText_->SetLabel(publishButton_->GetLabel() + _("..."));
  RefreshState();
  std::optional<MvrXchangeCommit> snapshot;
  try {
    std::string name;
    if (auto *window = dynamic_cast<MainWindow *>(GetParent()))
      name = window->GetCurrentProjectDisplayName().ToStdString();
    snapshot = service_->CaptureCurrentScene("Manual publish from Perastage", name);
  } catch (const std::exception &error) {
    AppendLog(wxString::FromUTF8(error.what()));
  }
  if (activity_.FinishWork()) return FinishStop();
  if (!snapshot) return RefreshState();
  auto result = std::make_shared<MvrXchangeService::PublicationResult>();
  Run(publishButton_->GetLabel(), [service = service_.get(), result, commit = std::move(*snapshot)]() mutable {
    *result = service->Publish(std::move(commit));
    return result->stored;
  }, [this, result] {
    AppendLog(result->eligible == 0 ? wxString(_("Published locally. No eligible stations.")) :
              wxString::Format(_("Published locally. Notifications acknowledged by %d of %d stations."),
                               result->acknowledged, result->eligible));
  });
}

void MvrXchangeDialog::OnRequest(wxCommandEvent &) {
  if (!Idle()) return;
  const auto selected = SelectedAvailableFile();
  if (!selected) return;
  const auto epoch = sceneEpoch_();
  const auto name = PathUtils::PathFromUtf8(
      std::string(RequestedMvrFileName(selected->fileName, selected->fileUuid).ToUTF8()));
  struct Received {
    std::optional<MvrXchangeCommit> commit;
    std::optional<runtime_storage::TemporaryWorkspace> workspace;
  };
  auto received = std::make_shared<Received>();
  Run(requestButton_->GetLabel(), [service = service_.get(), file = *selected, received, name] {
    received->commit = service->RequestRemoteCommit(file.stationUuid, file.fileUuid);
    if (!received->commit || !service->IsRunning()) return false;
    received->workspace.emplace("mvr-xchange-receive");
    return received->workspace->IsValid() &&
           mvr::xchange::StageReceivedMvr(received->workspace->Path(), name,
                                          received->commit->payload.Bytes());
  }, [this, received, epoch, name] {
    if (!activity_.Accepts(epoch, sceneEpoch_())) {
      AppendLog("MVR-xchange discarded a download after the project changed.");
      return;
    }
    AppendLog(_("Transfer complete. Opening MVR import."));
    const auto utf8Path = PathUtils::PathToUtf8(received->workspace->Path() / name);
    if (auto *mainWindow = dynamic_cast<MainWindow *>(GetParent()))
      mainWindow->ImportMvrWithUserChoice(utf8Path);
  });
}

// Requests the activated remote MVR row.
void MvrXchangeDialog::OnAvailableFileActivated(wxDataViewEvent &) {
  wxCommandEvent event;
  OnRequest(event);
}

// Copies the complete protocol log to the system clipboard.
void MvrXchangeDialog::OnCopyLog(wxCommandEvent &) {
  if (!logCtrl_ || !wxTheClipboard->Open()) return;
  wxTheClipboard->SetData(new wxTextDataObject(logCtrl_->GetValue()));
  wxTheClipboard->Close();
}

// Returns metadata for the currently selected advertised MVR file.
std::optional<MvrXchangeDialog::AvailableMvrFile> MvrXchangeDialog::SelectedAvailableFile() const {
  if (!availableFilesList_) return std::nullopt;
  const int row = availableFilesList_->GetSelectedRow();
  if (row < 0 || static_cast<std::size_t>(row) >= availableFiles_.size()) return std::nullopt;
  return availableFiles_[static_cast<std::size_t>(row)];
}
