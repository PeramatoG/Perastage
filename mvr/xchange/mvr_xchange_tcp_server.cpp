#include "mvr_xchange_tcp_server.h"
#include "mvr_xchange_message.h"
#include "mvr_xchange_network_interfaces.h"
#include <system_error>
#include <algorithm>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

using namespace mvr::xchange;

namespace {
#ifdef _WIN32
using SocketLength = int;
#else
using SocketLength = socklen_t;
#endif

std::string PeerAddress(Socket fd) {
  sockaddr_in address{};
  SocketLength length = sizeof(address);
  char text[INET_ADDRSTRLEN]{};
  if (getpeername(fd, reinterpret_cast<sockaddr *>(&address), &length) != 0 ||
      !inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text)))
    return {};
  return text;
}
} // namespace

MvrXchangeTcpServer::MvrXchangeTcpServer() : MvrXchangeTcpServer(Options{}) {}
MvrXchangeTcpServer::MvrXchangeTcpServer(Options options) : options_(std::move(options)) {}
MvrXchangeTcpServer::~MvrXchangeTcpServer() { Stop(); }

bool MvrXchangeTcpServer::Start(const MvrXchangeSettings &settings, CommitResolver resolver,
                               CommitListProvider commitListProvider, LogCallback logCallback,
                               JoinCallback joinCallback, LeaveCallback leaveCallback,
                               CommitCallback commitCallback) {
  if (IsRunning()) return true;
  logCallback_ = std::move(logCallback);
  logCount_ = 0;
  boundAddress_ = "0.0.0.0";
  if (!settings.selectedInterfaceId.empty()) {
    const auto selected = SelectMvrXchangeNetworkInterface(settings.selectedInterfaceId);
    if (!selected.isUp || selected.ipv4Address.empty()) {
      Log("MVR-xchange TCP listen failed: the selected interface is unavailable.");
      return false;
    }
    boundAddress_ = selected.ipv4Address;
  }
  if (settings.port < 0 || settings.port > 65535) return false;

  clientFds_.reserve(options_.maxConnections);
  clientThreads_.reserve(options_.maxConnections);
  settings_ = settings;
  resolver_ = std::move(resolver);
  commitListProvider_ = std::move(commitListProvider);
  joinCallback_ = std::move(joinCallback);
  leaveCallback_ = std::move(leaveCallback);
  commitCallback_ = std::move(commitCallback);
#ifdef _WIN32
  WSADATA data;
  if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
  networkInitialized_ = true;
#endif
  listenFd_ = static_cast<Socket>(socket(AF_INET, SOCK_STREAM, 0));
  if (listenFd_ == kInvalidSocket) {
    Stop();
    return false;
  }
#ifdef _WIN32
  constexpr int reuse = SO_EXCLUSIVEADDRUSE;
#else
  constexpr int reuse = SO_REUSEADDR;
#endif
  const int enabled = 1;
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(static_cast<std::uint16_t>(settings.port));
  SocketLength length = sizeof(address);
  if (!ConfigureSocket(listenFd_) ||
      setsockopt(listenFd_, SOL_SOCKET, reuse, reinterpret_cast<const char *>(&enabled), sizeof(enabled)) != 0 ||
      inet_pton(AF_INET, boundAddress_.c_str(), &address.sin_addr) != 1 ||
      bind(listenFd_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 ||
      listen(listenFd_, 8) != 0 ||
      getsockname(listenFd_, reinterpret_cast<sockaddr *>(&address), &length) != 0) {
    Stop();
    return false;
  }
  port_ = ntohs(address.sin_port);
  stopRequested_ = false;
  try {
    thread_ = std::thread(&MvrXchangeTcpServer::Run, this);
  } catch (const std::system_error &) {
    Stop();
    return false;
  }
  return true;
}

void MvrXchangeTcpServer::Stop() {
  stopRequested_ = true;
  {
    std::lock_guard lock(clientsMutex_);
    for (const auto fd : clientFds_) ShutdownSocket(fd);
  }
  if (thread_.joinable()) thread_.join();
  if (listenFd_ != kInvalidSocket) CloseSocket(std::exchange(listenFd_, kInvalidSocket));
  for (auto &client : clientThreads_) client.thread.join();
  clientThreads_.clear();
#ifdef _WIN32
  if (networkInitialized_) WSACleanup();
  networkInitialized_ = false;
#endif
}

bool MvrXchangeTcpServer::IsRunning() const { return !stopRequested_; }
int MvrXchangeTcpServer::Port() const { return IsRunning() ? port_ : 0; }
std::string MvrXchangeTcpServer::BoundAddress() const {
  return IsRunning() ? boundAddress_ : std::string{};
}

void MvrXchangeTcpServer::Run() {
  while (!stopRequested_) {
    ReapCompletedTransactions();
    if (!WaitForListener(listenFd_, Milliseconds{200}) || stopRequested_) continue;
    OwnedSocket peer(static_cast<Socket>(accept(listenFd_, nullptr, nullptr)));
    const Socket fd = peer.Get();
    if (fd == kInvalidSocket || !ConfigureSocket(fd)) continue;
    ReapCompletedTransactions();
    if (clientThreads_.size() >= options_.maxConnections) {
      Log("MVR-xchange rejected a TCP connection because the connection limit was reached.");
      continue;
    }
    {
      std::lock_guard lock(clientsMutex_);
      if (stopRequested_) break;
      clientFds_.push_back(fd);
    }
    try {
      auto complete = std::make_shared<std::atomic<bool>>(false);
      auto worker = std::thread([this, fd, complete] {
        const OwnedSocket socket(fd);
        try {
          HandleClient(fd);
        } catch (...) {
          Log("MVR-xchange TCP transaction failed with an unexpected error.");
        }
        RemoveClient(fd);
        *complete = true;
      });
      peer.Release();
      clientThreads_.push_back({std::move(worker), std::move(complete)});
    } catch (const std::exception &) {
      RemoveClient(fd);
      Log("MVR-xchange could not start a TCP transaction worker.");
    }
  }
}

void MvrXchangeTcpServer::HandleClient(Socket fd) {
  const auto address = PeerAddress(fd);
  Log("MVR-xchange TCP client connected from " + address + ".");
  while (!stopRequested_) {
    std::string error;
    auto packet = ReceiveFramedMessage(fd, false, options_.incoming, options_.receive, error, &stopRequested_);
    if (!packet) {
      if (!stopRequested_) Log("MVR-xchange TCP connection closed (" + address + "): " + error);
      return;
    }
    const auto bytes = packet->payload.Bytes();
    auto msg = ParseMessage(std::string(bytes.begin(), bytes.end()));
    if (!msg) {
      if (!SendJson(fd, BuildRequestError("Malformed JSON message."))) return;
      continue;
    }
    error = ValidateMessage(*msg);
    if (!error.empty()) {
      SendJson(fd, BuildTypedErrorResponse(msg->type, settings_.stationUuid, settings_.stationName, error));
      return;
    }
    if (msg->type == "MVR_JOIN") {
      MvrXchangeRemoteStation station;
      station.stationUuid = msg->stationUuid;
      station.stationName = msg->stationName;
      station.provider = msg->provider;
      station.verMajor = msg->verMajor;
      station.verMinor = msg->verMinor;
      station.ipAddress = address;
      station.incomingJoined = true;
      station.inventorySpecified = msg->inventoryPresence != InventoryPresence::Absent;
      station.commits = std::move(msg->commits);
      if (joinCallback_) {
        error = joinCallback_(std::move(station));
        if (!error.empty()) {
          SendJson(fd, BuildTypedErrorResponse(msg->type, settings_.stationUuid, settings_.stationName, error));
          return;
        }
      }
      const auto commits = commitListProvider_ ? commitListProvider_() : std::vector<MvrXchangeCommit>{};
      if (!SendJson(fd, BuildJoinRet(settings_.stationUuid, settings_.stationName, commits))) return;
      Log("MVR-xchange sent MVR_JOIN_RET to " + address + ".");
    } else if (msg->type == "MVR_LEAVE") {
      const auto &sender = msg->fromStationUuid.empty() ? msg->stationUuid : msg->fromStationUuid;
      error = leaveCallback_ ? leaveCallback_(sender) : "Station membership is unavailable.";
      SendJson(fd, BuildLeaveRet(error.empty(), error));
      return;
    } else if (msg->type == "MVR_COMMIT") {
      error = commitCallback_ && !msg->commits.empty() ? commitCallback_(msg->commits.front())
                                                       : "Incoming commits are not accepted.";
      if (!SendJson(fd, BuildCommitRet(error.empty(), error))) return;
    } else if (msg->type == "MVR_REQUEST") {
      if (!RespondToRequest(fd, msg->fileUuid)) return;
    } else if (!SendJson(fd, BuildRequestError("Unsupported MVR-xchange message."))) {
      return;
    }
  }
}

bool MvrXchangeTcpServer::RespondToRequest(Socket fd, const std::string &fileUuid) {
  auto commit = resolver_ ? resolver_(fileUuid) : std::nullopt;
  if (!commit || commit->payload.Bytes().empty())
    return SendJson(fd, BuildRequestError("The MVR is not available on this client"));
  const auto reservation = options_.outgoing.TryReserve(commit->payload.StorageBytes());
  if (!reservation) {
    commit.reset();
    return SendJson(fd, BuildRequestError("The MVR transfer budget is busy. Try again later."));
  }
  std::string error;
  if (!SendFramedMessage(fd, PacketType::MvrFile, commit->payload.Bytes(), options_.send, error, &stopRequested_)) {
    Log("MVR-xchange could not send FileUUID=" + commit->fileUuid + ": " + error);
    return false;
  }
  Log("MVR-xchange sent MVR binary payload, FileUUID=" + commit->fileUuid +
      ", bytes=" + std::to_string(commit->FileSize()) + ".");
  return true;
}

bool MvrXchangeTcpServer::SendJson(Socket fd, const std::string &json) {
  std::string error;
  if (SendFramedMessage(fd, PacketType::Json, JsonBytes(json), options_.send, error, &stopRequested_)) return true;
  Log("MVR-xchange could not send JSON: " + error);
  return false;
}

void MvrXchangeTcpServer::Log(const std::string &message) const noexcept {
  try {
    if (!logCallback_) return;
    {
      std::lock_guard lock(logMutex_);
      const auto now = std::chrono::steady_clock::now();
      if (now - logWindow_ >= std::chrono::seconds(1)) {
        logWindow_ = now;
        logCount_ = 0;
      }
      if (logCount_ >= 128) return;
      ++logCount_;
    }
    logCallback_(message);
  } catch (...) {
    // Diagnostics must not interrupt worker cleanup.
  }
}

void MvrXchangeTcpServer::RemoveClient(Socket fd) {
  std::lock_guard lock(clientsMutex_);
  clientFds_.erase(std::remove(clientFds_.begin(), clientFds_.end(), fd), clientFds_.end());
}

void MvrXchangeTcpServer::ReapCompletedTransactions() {
  for (auto it = clientThreads_.begin(); it != clientThreads_.end();) {
    if (!*it->complete) { ++it; continue; }
    it->thread.join();
    it = clientThreads_.erase(it);
  }
}
