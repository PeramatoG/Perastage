#pragma once
#include "mvr_xchange_commit.h"
#include "mvr_xchange_settings.h"
#include "mvr_xchange_transport.h"
#include "mvr_xchange_remote_station.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
#include <memory>

class MvrXchangeTcpServer {
public:
  using CommitResolver = std::function<std::optional<MvrXchangeCommit>(const std::string &)>;
  using CommitListProvider = std::function<std::vector<MvrXchangeCommit>()>;
  using LogCallback = std::function<void(const std::string &)>;
  using JoinCallback = std::function<std::string(MvrXchangeRemoteStation, std::vector<MvrXchangeCommit> &)>;
  using LeaveCallback = std::function<std::string(const std::string &)>;
  using CommitCallback = std::function<std::string(const MvrXchangeCommit &)>;

  struct Options {
    std::size_t maxConnections = 16;
    mvr::xchange::TransferTiming receive{mvr::xchange::Milliseconds{120000}, mvr::xchange::Milliseconds{15000},
                                       mvr::xchange::Milliseconds{30000}, mvr::xchange::Milliseconds{1200000}};
    mvr::xchange::TransferTiming send{mvr::xchange::Milliseconds{5000}, mvr::xchange::Milliseconds{5000},
                                    mvr::xchange::Milliseconds{30000}, mvr::xchange::Milliseconds{1200000}};
    mvr::xchange::ByteBudget incoming = mvr::xchange::IncomingPayloadBudget();
    mvr::xchange::ByteBudget outgoing = mvr::xchange::OutgoingFileBudget();
  };

  MvrXchangeTcpServer();
  explicit MvrXchangeTcpServer(Options options);
  ~MvrXchangeTcpServer();
  bool Start(const MvrXchangeSettings &settings, CommitResolver resolver, CommitListProvider commitListProvider, LogCallback logCallback, JoinCallback joinCallback = {}, LeaveCallback leaveCallback = {}, CommitCallback commitCallback = {});
  void RequestStop() { stopRequested_ = true; }
  void Stop();
  bool IsRunning() const;
  int Port() const;
  std::string BoundAddress() const;

private:
  void Run();
  void HandleClient(std::intptr_t clientFd);
  bool SendJson(std::intptr_t fd, const std::string &json);
  bool RespondToRequest(std::intptr_t fd, const std::string &fileUuid);
  void Log(const std::string &message) const noexcept;
  void RemoveClient(std::intptr_t fd);
  void ReapCompletedTransactions();

  struct TransactionThread {
    std::thread thread;
    std::shared_ptr<std::atomic<bool>> complete;
  };

  const Options options_;
  MvrXchangeSettings settings_;
  CommitResolver resolver_;
  CommitListProvider commitListProvider_;
  LogCallback logCallback_;
  JoinCallback joinCallback_;
  LeaveCallback leaveCallback_;
  CommitCallback commitCallback_;
  std::atomic<bool> stopRequested_{true};
  std::intptr_t listenFd_ = -1;
  int port_ = 0;
  std::string boundAddress_;
  bool networkInitialized_ = false;
  std::thread thread_;
  mutable std::mutex logMutex_;
  mutable std::chrono::steady_clock::time_point logWindow_;
  mutable unsigned logCount_ = 0;
  mutable std::mutex clientsMutex_;
  std::vector<std::intptr_t> clientFds_;
  std::vector<TransactionThread> clientThreads_;
};
