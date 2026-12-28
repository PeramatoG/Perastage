#pragma once
#include "xchange/mvr_xchange_service.h"
#include "xchange/mvr_xchange_network_interfaces.h"
#include "background_tasks.h"
#include "mvr_xchange_activity.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <deque>
#include <mutex>
#include <wx/button.h>
#include <wx/choice.h>
#include <wx/dataview.h>
#include <wx/dialog.h>
#include <wx/event.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>

class MvrXchangeDialog : public wxDialog {
public:
  MvrXchangeDialog(wxWindow *parent, std::function<std::size_t()> sceneEpoch);
  ~MvrXchangeDialog() override;
  void EndModal(int code) override;

private:
  struct AvailableMvrFile {
    std::string stationUuid;
    std::string stationName;
    std::string fileUuid;
    std::string fileName;
    std::string comment;
    std::uint64_t fileSize = 0;
  };

  void BuildLayout();
  void RefreshInterfaces();
  void RefreshState();
  void RefreshStations(const std::vector<MvrXchangeRemoteStation> &stations);
  void RefreshAvailableFiles(const std::vector<MvrXchangeRemoteStation> &stations);
  void ApplyConsoleLogStyle();
  void FlushLogs(wxTimerEvent &event);
  void AppendLog(const wxString &message);
  void OnStart(wxCommandEvent &event);
  void OnStop(wxCommandEvent &event);
  void OnPublish(wxCommandEvent &event);
  void OnDiscover(wxCommandEvent &event);
  void OnRequest(wxCommandEvent &event);
  void OnAvailableFileActivated(wxDataViewEvent &event);
  void OnCopyLog(wxCommandEvent &event);
  std::optional<AvailableMvrFile> SelectedAvailableFile() const;
  void Run(const wxString &activity, std::function<bool()> work,
           std::function<void()> complete = {});
  void StopSession();
  void FinishStop();
  bool Idle() const { return activity_.Idle() && !closeCode_; }

  const std::function<std::size_t()> sceneEpoch_;
  perastage::BackgroundTasks tasks_;
  perastage::BackgroundStopSource sessionStop_;
  mvr::xchange::Activity activity_;
  std::optional<int> closeCode_;

  MvrXchangeSettings settings_;
  std::unique_ptr<MvrXchangeService> service_;
  wxTimer logTimer_{this};
  std::mutex pendingLogsMutex_;
  std::deque<std::string> pendingLogs_;
  bool shuttingDown_ = false;
  wxStaticText *statusText_ = nullptr;
  wxStaticText *remoteStationsText_ = nullptr;
  wxDataViewListCtrl *stationsList_ = nullptr;
  wxDataViewListCtrl *availableFilesList_ = nullptr;
  wxTextCtrl *stationNameCtrl_ = nullptr;
  wxTextCtrl *groupNameCtrl_ = nullptr;
  wxTextCtrl *stationUuidCtrl_ = nullptr;
  wxTextCtrl *portCtrl_ = nullptr;
  wxChoice *interfaceChoice_ = nullptr;
  std::vector<MvrXchangeNetworkInterface> interfaces_;
  std::vector<AvailableMvrFile> availableFiles_;
  wxTextCtrl *logCtrl_ = nullptr;
  wxButton *refreshButton_ = nullptr;
  wxButton *startButton_ = nullptr;
  wxButton *stopButton_ = nullptr;
  wxButton *publishButton_ = nullptr;
  wxButton *requestButton_ = nullptr;
  wxButton *discoverButton_ = nullptr;
  wxButton *copyLogButton_ = nullptr;
};
