#pragma once
#include "mvr_xchange_commit.h"
#include "mvr_xchange_remote_station.h"
#include "mvr_xchange_settings.h"
#include <atomic>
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
  void Resume() { stopRequested_ = false; }

  bool SendJoin(const MvrXchangeRemoteStation &station, const MvrXchangeSettings &settings, const std::vector<MvrXchangeCommit> &localCommits, MvrXchangeRemoteStation &joinedStation, LogCallback logCallback);
  bool SendCommit(const MvrXchangeRemoteStation &station, const MvrXchangeCommit &commit, LogCallback logCallback);
  bool SendLeave(const MvrXchangeRemoteStation &station, const std::string &stationUuid, LogCallback logCallback);
  std::optional<MvrXchangeCommit> RequestCommit(const MvrXchangeRemoteStation &station, const std::string &fileUuid, const std::string &sourceStationUuid, LogCallback logCallback);

private:
  bool Connect(const MvrXchangeRemoteStation &station, std::intptr_t &fd, LogCallback logCallback);
  bool SendJson(std::intptr_t fd, const std::string &json);
  bool ReceiveJson(std::intptr_t fd, std::string &json);
  std::atomic<bool> stopRequested_{false};
  bool networkReady_ = true;
};
