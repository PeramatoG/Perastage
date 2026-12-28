#include "mvr_xchange_transport.h"

#include <algorithm>
#include <cstring>
#include <new>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#endif

namespace mvr::xchange {
namespace {
using Clock = std::chrono::steady_clock;

#ifdef _WIN32
using NativeSocket = SOCKET;
using SocketLength = int;
#else
using NativeSocket = int;
using SocketLength = socklen_t;
#endif

NativeSocket Native(Socket fd) { return static_cast<NativeSocket>(fd); }

bool Interrupted() {
#ifdef _WIN32
  return WSAGetLastError() == WSAEINTR;
#else
  return errno == EINTR;
#endif
}

bool WouldBlock() {
#ifdef _WIN32
  return WSAGetLastError() == WSAEWOULDBLOCK;
#else
  return errno == EAGAIN || errno == EWOULDBLOCK;
#endif
}

bool ConnectPending() {
#ifdef _WIN32
  const auto error = WSAGetLastError();
  return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEALREADY;
#else
  return errno == EINPROGRESS;
#endif
}

// Poll against a fixed deadline, including after interrupted system calls.
enum class Ready { Yes, Timeout, Error, Stopped };

Ready Wait(Socket fd, bool writing, Clock::time_point deadline,
           const std::atomic<bool> *stop = nullptr) {
  while (!stop || !stop->load()) {
    const auto now = Clock::now();
    if (now >= deadline) return Ready::Timeout;
    auto remaining = std::min(std::chrono::ceil<Milliseconds>(deadline - now), Milliseconds{200});
#ifdef _WIN32
    fd_set set, errors;
    FD_ZERO(&set);
    FD_ZERO(&errors);
    FD_SET(Native(fd), &set);
    FD_SET(Native(fd), &errors);
    timeval time{0, static_cast<long>(remaining.count() * 1000)};
    const int result = select(0, writing ? nullptr : &set,
                              writing ? &set : nullptr, &errors, &time);
#else
    pollfd item{Native(fd), static_cast<short>(writing ? POLLOUT : POLLIN), 0};
    const int result = poll(&item, 1, static_cast<int>(remaining.count()));
#endif
    if (result > 0) return Ready::Yes;
    if (result < 0 && !Interrupted()) return Ready::Error;
  }
  return Ready::Stopped;
}

class Deadline {
public:
  explicit Deadline(const TransferTiming &timing)
      : first_(Clock::now() + timing.firstByte), progress_(timing.progress),
        total_(timing.file), cutoff_(timing.cutoff) {}
  void LimitTotal(Milliseconds total) { total_ = total; }
  void Progress() {
    last_ = Clock::now();
    if (!start_) start_ = last_;
  }
  Clock::time_point End() const {
    return std::min(cutoff_, start_ ? std::min(*start_ + total_, last_ + progress_) : first_);
  }
private:
  Clock::time_point first_;
  Clock::time_point last_;
  std::optional<Clock::time_point> start_;
  Milliseconds progress_, total_;
  Clock::time_point cutoff_;
};

bool CheckReady(Ready ready, std::string &error) {
  switch (ready) {
  case Ready::Yes: return true;
  case Ready::Timeout: error = "TCP transaction timed out."; break;
  case Ready::Stopped: error = "TCP transaction canceled."; break;
  case Ready::Error: error = "TCP socket readiness failed."; break;
  }
  return false;
}

bool ReceiveExact(Socket fd, std::span<std::uint8_t> bytes, Deadline &deadline,
                  std::string &error, const std::atomic<bool> *stop) {
  const auto expected = bytes.size();
  while (!bytes.empty()) {
    if (!CheckReady(Wait(fd, false, deadline.End(), stop), error)) {
      error += " received=" + std::to_string(expected - bytes.size()) + "/" + std::to_string(expected);
      return false;
    }
    const auto length = static_cast<int>(std::min<std::size_t>(bytes.size(), 64 * 1024));
    const auto count = recv(Native(fd), reinterpret_cast<char *>(bytes.data()), length, 0);
    if (count < 0 && (Interrupted() || WouldBlock())) continue;
    if (count <= 0) {
      if (count == 0) error = "TCP orderly EOF";
      else {
#ifdef _WIN32
        const int code = WSAGetLastError();
        const bool reset = code == WSAECONNRESET;
#else
        const int code = errno;
        const bool reset = code == ECONNRESET;
#endif
        error = std::string(reset ? "TCP connection reset" : "TCP receive failed") + " code=" + std::to_string(code);
      }
      if (expected != bytes.size()) error += " partial=" + std::to_string(expected - bytes.size()) + "/" + std::to_string(expected);
      return false;
    }
    bytes = bytes.subspan(static_cast<std::size_t>(count));
    deadline.Progress();
  }
  return true;
}

bool SendExact(Socket fd, std::span<const std::uint8_t> bytes, Deadline &deadline,
               std::string &error, const std::atomic<bool> *stop) {
#ifdef MSG_NOSIGNAL
  constexpr int flags = MSG_NOSIGNAL;
#else
  constexpr int flags = 0;
#endif
  while (!bytes.empty()) {
    if (!CheckReady(Wait(fd, true, deadline.End(), stop), error)) return false;
    const auto length = static_cast<int>(std::min<std::size_t>(bytes.size(), 64 * 1024));
    const auto count = send(Native(fd), reinterpret_cast<const char *>(bytes.data()), length, flags);
    if (count < 0 && (Interrupted() || WouldBlock())) continue;
    if (count <= 0) {
      error = "TCP peer disconnected or the socket failed while sending.";
      return false;
    }
    bytes = bytes.subspan(static_cast<std::size_t>(count));
    deadline.Progress();
  }
  return true;
}
} // namespace

class PayloadBuffer {
public:
  explicit PayloadBuffer(const ByteBudget &budget) : budget_(budget) {}

  bool Append(Socket fd, std::size_t length, std::size_t limit,
              Deadline &deadline, std::string &error, const std::atomic<bool> *stop) {
    if (!length) return true;
    const auto size = payload_.size_ + length;
    if (size > payload_.capacity_) {
      const auto capacity = std::max(size, std::min(limit, payload_.capacity_ * 2));
      auto reservation = budget_.TryReserve(capacity);
      if (!reservation) {
        error = "Concurrent receive memory budget exhausted.";
        return false;
      }
      auto owner = std::make_shared<Storage>(std::move(reservation), capacity);
      if (payload_.size_) std::memcpy(owner->bytes.get(), payload_.data_.get(), payload_.size_);
      buffer_ = owner->bytes.get();
      payload_.data_ = std::shared_ptr<const std::uint8_t>(std::move(owner), buffer_);
      payload_.capacity_ = capacity;
    }
    if (!ReceiveExact(fd, {buffer_ + payload_.size_, length}, deadline, error, stop))
      return false;
    payload_.size_ = size;
    return true;
  }

  std::size_t Size() const { return payload_.size_; }
  Payload Complete() { return std::move(payload_); }

private:
  struct Storage {
    Storage(ByteBudget::Reservation reservation, std::size_t capacity)
        : reservation(std::move(reservation)), bytes(new std::uint8_t[capacity]) {}
    ByteBudget::Reservation reservation;
    std::unique_ptr<std::uint8_t[]> bytes;
  };
  const ByteBudget &budget_;
  Payload payload_;
  std::uint8_t *buffer_ = nullptr;
};

void CloseSocket(Socket fd) {
#ifdef _WIN32
  closesocket(Native(fd));
#else
  close(Native(fd));
#endif
}

void ShutdownSocket(Socket fd) {
#ifdef _WIN32
  shutdown(Native(fd), SD_BOTH);
#else
  shutdown(Native(fd), SHUT_RDWR);
#endif
}

bool ConfigureSocket(Socket fd) {
#ifdef SO_NOSIGPIPE
  const int enabled = 1;
  if (setsockopt(Native(fd), SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) != 0)
    return false;
#endif
#ifdef _WIN32
  u_long nonblocking = 1;
  return ioctlsocket(Native(fd), FIONBIO, &nonblocking) == 0;
#else
  const int flags = fcntl(Native(fd), F_GETFL, 0);
  return flags >= 0 && fcntl(Native(fd), F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

bool WaitForListener(Socket fd, Milliseconds timeout) {
  return Wait(fd, false, Clock::now() + timeout) == Ready::Yes;
}

bool ConfigureMulticast(Socket fd, const std::string &address) {
  in_addr local{};
  if (inet_pton(AF_INET, address.c_str(), &local) != 1) return false;
#ifdef IP_MULTICAST_ALL
  const int off = 0;
  if (setsockopt(Native(fd), IPPROTO_IP, IP_MULTICAST_ALL,
                 reinterpret_cast<const char *>(&off), sizeof(off))) return false;
#endif
#ifdef _WIN32
  const DWORD loop = 1, ttl = 255;
#else
  const unsigned char loop = 1, ttl = 255;
#endif
  const auto set = [&](int option, const auto &value) {
    return setsockopt(Native(fd), IPPROTO_IP, option,
                      reinterpret_cast<const char *>(&value), sizeof(value)) == 0;
  };
  return set(IP_MULTICAST_IF, local) && set(IP_MULTICAST_LOOP, loop) &&
         set(IP_MULTICAST_TTL, ttl);
}

bool BindSourceIpv4(Socket fd, const std::string &source) {
  sockaddr_in local{};
  local.sin_family = AF_INET;
  return inet_pton(AF_INET, source.c_str(), &local.sin_addr) == 1 &&
         local.sin_addr.s_addr != INADDR_ANY &&
         bind(Native(fd), reinterpret_cast<sockaddr *>(&local), sizeof(local)) == 0;
}

std::string LocalEndpoint(Socket fd) {
  sockaddr_in local{};
  SocketLength length = sizeof(local);
  char ip[INET_ADDRSTRLEN]{};
  if (getsockname(Native(fd), reinterpret_cast<sockaddr *>(&local), &length) ||
      !inet_ntop(AF_INET, &local.sin_addr, ip, sizeof(ip))) return "unknown";
  return std::string(ip) + ":" + std::to_string(ntohs(local.sin_port));
}

bool ConnectIpv4(Socket fd, const std::string &address, int port,
                 Milliseconds timeout, const std::atomic<bool> *stop) {
  if (port <= 0 || port > 65535 || (stop && stop->load())) return false;
  sockaddr_in target{};
  target.sin_family = AF_INET;
  target.sin_port = htons(static_cast<std::uint16_t>(port));
  if (inet_pton(AF_INET, address.c_str(), &target.sin_addr) != 1) return false;
  if (connect(Native(fd), reinterpret_cast<sockaddr *>(&target), sizeof(target)) == 0)
    return true;
  if ((!ConnectPending() && !Interrupted()) ||
      Wait(fd, true, Clock::now() + timeout, stop) != Ready::Yes)
    return false;
  int error = 0;
  SocketLength length = sizeof(error);
  return getsockopt(Native(fd), SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &length) == 0
         && error == 0;
}

const ByteBudget &IncomingPayloadBudget() {
  static const ByteBudget budget(2 * kMaxMvrPayloadBytes);
  return budget;
}

const ByteBudget &OutgoingFileBudget() {
  static const ByteBudget budget(2 * kMaxMvrPayloadBytes);
  return budget;
}

std::optional<ReceivedMessage> ReceiveFramedMessage(
    Socket fd, bool allowFiles, const ByteBudget &budget, const TransferTiming &timing,
    std::string &error, const std::atomic<bool> *stop) {
  Deadline deadline(timing);
  if (!allowFiles) deadline.LimitTotal(timing.control);
  PayloadBuffer payload(budget);
  PacketHeader first{};
  try {
    for (std::uint32_t index = 0;; ++index) {
      PacketHeaderBytes bytes;
      if (!ReceiveExact(fd, bytes, deadline, error, stop)) {
        if (!index && error == "TCP orderly EOF") error += " before header.";
        else if (!index && error.find("timed out. received=0/") != error.npos) error = "TCP first-byte timeout.";
        else error = "TCP header part " + std::to_string(index) + ": " + error;
        return {};
      }
      PacketHeader header;
      if (!DecodePacketHeader(bytes, allowFiles, header, error)) return {};
      if (!index) {
        first = header;
        if (header.type == PacketType::Json) deadline.LimitTotal(timing.control);
      }
      if (header.number != index || header.count != first.count || header.type != first.type) {
        error = "Invalid multipart message sequence.";
        return {};
      }
      const auto limit = PayloadLimit(first.type);
      if (header.length > limit - payload.Size()) {
        error = "Reassembled payload exceeds the configured limit.";
        return {};
      }
      if (!payload.Append(fd, header.length, limit, deadline, error, stop)) {
        error = "TCP payload part " + std::to_string(index) + ": " + error;
        return {};
      }
      if (index + 1 == first.count) return ReceivedMessage{first.type, payload.Complete()};
    }
  } catch (const std::bad_alloc &) {
    error = "Could not allocate TCP receive storage.";
    return {};
  }
}

bool SendFramedMessage(Socket fd, PacketType type, std::span<const std::uint8_t> payload,
                 const TransferTiming &timing, std::string &error,
                 const std::atomic<bool> *stop) {
  if (payload.size() > PayloadLimit(type)) {
    error = "Outgoing payload exceeds the configured limit.";
    return false;
  }
  const auto header = EncodePacketHeader(type, payload.size());
  Deadline deadline(timing);
  if (type == PacketType::Json) deadline.LimitTotal(timing.control);
  return SendExact(fd, header, deadline, error, stop) &&
         SendExact(fd, payload, deadline, error, stop);
}

} // namespace mvr::xchange
