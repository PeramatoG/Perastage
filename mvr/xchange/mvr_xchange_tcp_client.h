#pragma once
#include "mvr_xchange_commit.h"
#include "mvr_xchange_remote_station.h"
#include "mvr_xchange_settings.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class MvrXchangeTcpClient {
public:
  using LogCallback = std::function<void(const std::string &)>;
  MvrXchangeTcpClient();
  ~MvrXchangeTcpClient();
  void RequestStop() { stopRequested_ = true; }
  void SetSourceAddress(const std::string &ip) { source_ = ip; }
  void Resume() { stopRequested_ = false; }

  bool SendJoin(const MvrXchangeRemoteStation &station, const MvrXchangeSettings &settings, const std::vector<MvrXchangeCommit> &localCommits, MvrXchangeRemoteStation &joinedStation, LogCallback logCallback);
  bool SendCommit(const MvrXchangeRemoteStation &station, const MvrXchangeCommit &commit, LogCallback logCallback);
  using Clock = std::chrono::steady_clock;
  bool SendLeave(const MvrXchangeRemoteStation &station, const std::string &stationUuid,
                 LogCallback logCallback, Clock::time_point cutoff = (Clock::time_point::max)());
  static void NotifyDeparture(const std::vector<MvrXchangeRemoteStation> &members,
                              const std::string &localUuid, LogCallback log, const std::string &source = {});
  std::optional<MvrXchangeCommit> RequestCommit(const MvrXchangeRemoteStation &station, const std::string &fileUuid, const std::string &sourceStationUuid, LogCallback logCallback);

private:
  bool Connect(const MvrXchangeRemoteStation &station, std::intptr_t &fd, LogCallback logCallback,
               std::chrono::milliseconds timeout = std::chrono::milliseconds{2000});
  bool SendJson(std::intptr_t fd, const std::string &json, std::string &error);
  bool ReceiveJson(std::intptr_t fd, std::string &json, std::string &error);
  std::atomic<bool> stopRequested_{false};
  std::string source_;
  bool networkReady_ = true;
};

MvrXchangeRemoteStation ResolveOutgoingEndpoint(MvrXchangeRemoteStation station);
