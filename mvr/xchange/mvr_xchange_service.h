#pragma once
#include "mvr_xchange_commit.h"
#include "mvr_xchange_mdns_discovery.h"
#include "mvr_xchange_mdns_service.h"
#include "mvr_xchange_settings.h"
#include "mvr_xchange_station_registry.h"
#include "mvr_xchange_tcp_client.h"
#include "mvr_xchange_tcp_server.h"
#include "../../core/background_stop_token.h"
#include <atomic>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

class MvrXchangeService {
public:
  using LogCallback = std::function<void(const std::string &)>;
  ~MvrXchangeService();
  bool Start(const MvrXchangeSettings &settings, perastage::BackgroundStopToken canceled = {});
  void RequestStop();
  void Stop();
  bool IsRunning() const;
  int Port() const;
  std::string AdvertisedIpAddress() const;
  struct PublicationResult {
    bool stored = false;
    int eligible = 0, acknowledged = 0, failed = 0, skipped = 0;
  };
  PublicationResult Publish(MvrXchangeCommit commit);
  std::optional<MvrXchangeCommit> CaptureCurrentScene(const std::string &comment, const std::string &fileNameBase = {});
  std::vector<MvrXchangeCommit> GetLocalCommits() const;
  std::vector<MvrXchangeRemoteStation> GetKnownStations() const;
  struct DiscoveryResult { bool sent = false; int added = 0, refreshed = 0; };
  DiscoveryResult DiscoverNow();
  void SetTrace(bool enabled) { trace_ = enabled; }
  std::string InterfaceDescription() const { return mdnsService_.SelectedInterfaceDescription(); }
  std::optional<MvrXchangeCommit> RequestRemoteCommit(const std::string &stationUuid, const std::string &fileUuid);
  void SetLogCallback(LogCallback callback);

private:
  void StopLocked();
  std::optional<MvrXchangeCommit> ResolveRequest(const std::string &fileUuid) const;
  std::string HandleIncomingJoin(MvrXchangeRemoteStation station, std::vector<MvrXchangeCommit> &inventory);
  std::vector<MvrXchangeCommit> InventoryLocked() const;
  std::string HandleIncomingLeave(const std::string &stationUuid);
  std::string HandleIncomingCommit(const MvrXchangeCommit &commit);
  void RefreshEndpoints();
  void ReconcileDiscoveredStations(bool requestQuery);
  void DiscoveryLoop();
  bool TryOutgoingJoin(const MvrXchangeRemoteStation &station);
  void LogStationCounts() const;
  PublicationResult SendCommitToJoinedStations(const MvrXchangeCommit &commit, const std::vector<MvrXchangeRemoteStation> &destinations);
  void Log(const std::string &message) const;

  MvrXchangeSettings settings_;
  MvrXchangeCommitStore commits_{5};
  MvrXchangeTcpServer tcpServer_;
  MvrXchangeMdnsService mdnsService_;
  MvrXchangeMdnsDiscovery mdnsDiscovery_;
  MvrXchangeStationRegistry stationRegistry_;
  MvrXchangeTcpClient tcpClient_;
  std::atomic<bool> sessionActive_{false};
  std::atomic<bool> discoveryStopRequested_{true};
  std::thread discoveryThread_;
  std::mutex wakeMutex_;
  std::condition_variable wake_;
  std::atomic<bool> manual_{false}, trace_{false};
  mutable std::mutex logCallbackMutex_;
  LogCallback logCallback_;
  mutable std::mutex mutex_;
  std::mutex lifecycleMutex_;
  std::mutex commandMutex_;
  std::mutex discoveryMutex_;
  std::unordered_map<std::string, std::chrono::steady_clock::time_point> joinRetryAfter_;
  mutable std::mutex statusLogMutex_;
  mutable std::string lastStationCountsLog_;
};
