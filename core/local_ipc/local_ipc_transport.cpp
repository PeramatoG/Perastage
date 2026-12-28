#include "local_ipc/local_ipc_transport.h"
#include "local_ipc/local_ipc_contract.h"

#include "credential.h"
#include <chrono>
#include <array>
#include <cstring>
#include <utility>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <poll.h>
#include <cerrno>
#include <netinet/in.h>
#ifdef __APPLE__
#include <netinet/tcp.h>
#endif
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace perastage::local_ipc {
namespace {

#if defined(_WIN32)
using SocketLength = int;
constexpr std::intptr_t kInvalidSocket = INVALID_SOCKET;
#else
using SocketLength = socklen_t;
constexpr std::intptr_t kInvalidSocket = -1;
#endif

// Initializes the platform socket runtime when required.
bool InitializeSockets() {
#if defined(_WIN32)
  static const bool ready = [] {
    WSADATA data{};
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
  }();
  return ready;
#else
  return true;
#endif
}

// Closes one native socket handle.
void CloseSocket(std::intptr_t socket) {
  if (socket == kInvalidSocket)
    return;
#if defined(_WIN32)
  closesocket(static_cast<SOCKET>(socket));
#else
  close(static_cast<int>(socket));
#endif
}

// Applies bounded send and receive waits to one connected socket.
void SetSocketTimeout(std::intptr_t socket) {
#if defined(_WIN32)
  const DWORD timeout = 3000;
  setsockopt(static_cast<SOCKET>(socket), SOL_SOCKET, SO_RCVTIMEO,
             reinterpret_cast<const char *>(&timeout), sizeof(timeout));
  setsockopt(static_cast<SOCKET>(socket), SOL_SOCKET, SO_SNDTIMEO,
             reinterpret_cast<const char *>(&timeout), sizeof(timeout));
#else
#ifdef __APPLE__
  const int blockPipe = 1;
  setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &blockPipe, sizeof(blockPipe));
#endif
  const timeval timeout{3, 0};
  setsockopt(static_cast<int>(socket), SOL_SOCKET, SO_RCVTIMEO, &timeout,
             sizeof(timeout));
  setsockopt(static_cast<int>(socket), SOL_SOCKET, SO_SNDTIMEO, &timeout,
             sizeof(timeout));
#endif
}

// Sends the complete byte sequence or reports a disconnected peer.
bool SendAll(std::intptr_t socket, const std::string &bytes) {
  std::size_t sent = 0;
#ifdef MSG_NOSIGNAL
  constexpr int flags = MSG_NOSIGNAL;
#else
  constexpr int flags = 0;
#endif
  while (sent < bytes.size()) {
    const int count = send(socket, bytes.data() + sent,
                           static_cast<int>(bytes.size() - sent), flags);
    if (count <= 0)
      return false;
    sent += static_cast<std::size_t>(count);
  }
  return true;
}

// Reads one bounded newline-terminated frame.
bool ReceiveFrame(std::intptr_t socket, std::string &frame,
                  std::size_t maximumBytes, const std::atomic<bool> *stop = nullptr) {
  frame.clear();
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  std::array<char, 4096> buffer{};
  while (frame.size() <= maximumBytes && (!stop || !*stop)) {
    if (std::chrono::steady_clock::now() >= deadline) return false;
    if (stop) {
#ifdef _WIN32
      WSAPOLLFD fd{static_cast<SOCKET>(socket), POLLRDNORM, 0};
      const int ready = WSAPoll(&fd, 1, 100);
#else
      pollfd fd{static_cast<int>(socket), POLLIN, 0};
      const int ready = poll(&fd, 1, 100);
#endif
      if (ready == 0) continue;
      if (ready < 0) return false;
    }
    const int count =
        recv(socket, buffer.data(), static_cast<int>(buffer.size()), 0);
    if (count <= 0)
      return false;
    const auto previousSize = frame.size();
    frame.append(buffer.data(), static_cast<std::size_t>(count));
    const auto newline = frame.find('\n', previousSize);
    if (newline != std::string::npos) {
      frame.resize(newline);
      return frame.size() <= maximumBytes;
    }
  }
  return false;
}

} // namespace

bool Server::Pair(const std::filesystem::path &file) {
  Revoke();
  if (!Port() || file.empty()) return false;
  auto key = RandomKey();
  if (key.empty()) return false;
  std::error_code ec;
  // A crash may leave a private file. Never adopt its contents.
  if (!ReadKey(file).empty() && !std::filesystem::remove(file, ec)) return false;
  if (!StoreKey(file, key)) return false;
  std::lock_guard lock(mutex_);
  key_ = std::move(key);
  file_ = file;
  return true;
}

void Server::Revoke() {
  std::lock_guard lock(mutex_);
  ++generation_;
  if (key_.empty()) return;
  auto old = std::move(key_);
  key_.clear();
  std::error_code ec;
  if (EqualProof(old, ReadKey(file_))) std::filesystem::remove(file_, ec);
  file_.clear();
}

bool Server::Current(uint64_t generation) const {
  std::lock_guard lock(mutex_);
  return !stopping_ && !key_.empty() && generation == generation_;
}

// Mutual proof on a single connection. The server proves possession first.
// The client proof covers both fresh challenges and the exact bounded frame.
bool Server::Authenticate(std::intptr_t socket, std::string &request, std::string &error) {
  std::string hello;
  error = "unsupported_version";
  if (!ReceiveFrame(socket, hello, 68, &stopping_) ||
      hello.size() != 68 || !hello.starts_with("PS2 ")) return false;
  std::string key;
  {
    std::lock_guard lock(mutex_);
    key = key_;
    authenticated_ = generation_;
  }
  error = "unauthorized";
  if (key.empty()) return false;
  const auto nonce = RandomKey();
  const auto challenge = hello + nonce;
  const auto proof = Proof(key, "server:" + challenge);
  std::string frame;
  if (nonce.empty() || proof.empty() || !SendAll(socket, nonce + proof + "\n") ||
      !ReceiveFrame(socket, frame, kMaximumMessageBytes + 64, &stopping_) ||
      frame.size() <= 64) return false;
  request = frame.substr(64);
  if (!EqualProof(std::string_view(frame).substr(0, 64), Proof(key, "client:" + challenge + request)))
    return false;
  error = "stale_session";
  return Current(authenticated_);
}

// Stops the worker before releasing transport state.
Server::~Server() { Stop(); }

// Starts a request server bound exclusively to the IPv4 loopback address.
bool Server::Start(std::uint16_t port, RequestHandler handler,
                   std::string &error) {
  if (worker_.joinable()) {
    error = "server_already_started";
    return false;
  }
  if (!InitializeSockets()) {
    error = "socket_initialization_failed";
    return false;
  }
  listenSocket_ = static_cast<std::intptr_t>(socket(AF_INET, SOCK_STREAM, 0));
  if (listenSocket_ == kInvalidSocket) {
    error = "socket_creation_failed";
    return false;
  }
#ifdef _WIN32
  const BOOL exclusive = TRUE;
  if (setsockopt(listenSocket_, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<const char *>(&exclusive), sizeof(exclusive))) {
    CloseSocket(listenSocket_);
    listenSocket_ = kInvalidSocket;
    error = "loopback_bind_failed";
    return false;
  }
#else
  // Permit immediate re-enabling after a previous client entered TIME_WAIT.
  const int reuse = 1;
  setsockopt(listenSocket_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
  if (bind(listenSocket_, reinterpret_cast<sockaddr *>(&address),
           sizeof(address)) != 0 ||
      listen(listenSocket_, 4) != 0) {
    CloseSocket(listenSocket_);
    listenSocket_ = kInvalidSocket;
    error = "loopback_bind_failed";
    return false;
  }
  SocketLength length = sizeof(address);
  getsockname(listenSocket_, reinterpret_cast<sockaddr *>(&address), &length);
  port_ = ntohs(address.sin_port);
  handler_ = std::move(handler);
  stopping_ = false;
  worker_ = std::thread(&Server::Run, this);
  return true;
}

// Stops accepting connections and waits for the worker to finish.
void Server::Stop() {
  Revoke();
  if (!worker_.joinable())
    return;
  stopping_ = true;
  worker_.join();
  CloseSocket(listenSocket_);
  listenSocket_ = kInvalidSocket;
  handler_ = {};
  port_ = 0;
}

// Accepts and serves bounded newline-framed requests until stopped.
void Server::Run() {
  while (!stopping_) {
    // A wake-up connection can block indefinitely behind a full listen queue.
#ifdef _WIN32
    WSAPOLLFD listener{static_cast<SOCKET>(listenSocket_), POLLRDNORM, 0};
    const int ready = WSAPoll(&listener, 1, 100);
#else
    pollfd listener{static_cast<int>(listenSocket_), POLLIN, 0};
    const int ready = poll(&listener, 1, 100);
    if (ready < 0 && errno == EINTR) continue;
#endif
    if (ready < 0 || stopping_) break;
    if (!ready) continue;
    sockaddr_in peer{};
    SocketLength length = sizeof(peer);
    const std::intptr_t connection = static_cast<std::intptr_t>(
        accept(listenSocket_, reinterpret_cast<sockaddr *>(&peer), &length));
    if (connection == kInvalidSocket)
      break;
    if (stopping_) {
      CloseSocket(connection);
      break;
    }
    SetSocketTimeout(connection);
    std::string request;
    std::string response;
    try {
      std::string error;
      if (!Authenticate(connection, request, error)) {
        response = ErrorResponse({}, error, "Pair this client in External Control using matching versions.");
      } else if (!stopping_) {
        response = handler_(request);
        if (!Current(authenticated_))
          response = ErrorResponse({}, "stale_session", "Authorization ended. Verify changes before retrying.");
      }
    } catch (...) {
      Request parsedRequest;
      std::string ignoredError;
      ParseRequest(request, parsedRequest, ignoredError);
      response = ErrorResponse(parsedRequest.requestId, "internal_error",
                               "The local live request handler failed unexpectedly.");
    }
    if (response.size() > kMaximumResponseBytes) {
      Request parsedRequest;
      std::string ignoredError;
      ParseRequest(request, parsedRequest, ignoredError);
      response = ErrorResponse(
          parsedRequest.requestId, "response_too_large",
          "The local live response exceeds the maximum response frame size.");
    }
    response.push_back('\n');
    if (!stopping_) SendAll(connection, response);
    CloseSocket(connection);
  }
}

// Sends one bounded request to a loopback server and receives one response.
bool Exchange(std::uint16_t port, const std::string &request,
              std::string &response, std::string &error) {
  if (request.size() > kMaximumMessageBytes) {
    error = "request_too_large";
    return false;
  }
  if (!InitializeSockets()) {
    error = "socket_initialization_failed";
    return false;
  }
  const std::intptr_t socketFd =
      static_cast<std::intptr_t>(socket(AF_INET, SOCK_STREAM, 0));
  if (socketFd == kInvalidSocket) {
    error = "socket_creation_failed";
    return false;
  }
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
#ifdef __APPLE__
  // Darwin may silently drop SYNs for a bound, non-listening loopback port.
  // Read/write deadlines only take effect after the connection is established.
  const int connectSeconds = 3;
  if (setsockopt(static_cast<int>(socketFd), IPPROTO_TCP, TCP_CONNECTIONTIMEOUT,
                 &connectSeconds, sizeof(connectSeconds)) != 0) {
    CloseSocket(socketFd);
    error = "connection_timeout_setup_failed";
    return false;
  }
#endif
  if (connect(socketFd, reinterpret_cast<sockaddr *>(&address),
              sizeof(address)) != 0) {
    CloseSocket(socketFd);
    error = "connection_failed";
    return false;
  }
  SetSocketTimeout(socketFd);
  const auto key = ReadKey(ClientKeyPath());
  const auto nonce = RandomKey();
  const std::string hello = "PS2 " + nonce;
  std::string answer;
  if (key.empty() || nonce.empty() || !SendAll(socketFd, hello + '\n') ||
      !ReceiveFrame(socketFd, answer, 512)) {
    CloseSocket(socketFd);
    error = key.empty() ? "unauthorized" : "unsupported_version";
    return false;
  }
  const auto challenge = hello + answer.substr(0, 64);
  if (answer.size() != 128 || !EqualProof(answer.substr(64), Proof(key, "server:" + challenge))) {
    CloseSocket(socketFd);
    error = answer.size() == 128 || answer.find("unauthorized") != answer.npos
        ? "unauthorized" : "unsupported_version";
    return false;
  }
  const auto proof = Proof(key, "client:" + challenge + request);
  const bool sent = !proof.empty() && SendAll(socketFd, proof + request + '\n');
  const bool received =
      sent && ReceiveFrame(socketFd, response, kMaximumResponseBytes);
  CloseSocket(socketFd);
  if (!received)
    error = sent ? "response_failed" : "request_failed";
  return received;
}

} // namespace perastage::local_ipc
