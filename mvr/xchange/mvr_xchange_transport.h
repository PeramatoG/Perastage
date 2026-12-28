#pragma once

#include "mvr_xchange_packet.h"
#include "mvr_xchange_payload.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace mvr::xchange {

using Socket = std::intptr_t;
inline constexpr Socket kInvalidSocket = -1;
using Milliseconds = std::chrono::milliseconds;

void CloseSocket(Socket fd);
void ShutdownSocket(Socket fd);
bool ConfigureSocket(Socket fd);
bool WaitForListener(Socket fd, Milliseconds timeout);
bool ConfigureMulticast(Socket fd, const std::string &address);
bool BindSourceIpv4(Socket fd, const std::string &source);
std::string LocalEndpoint(Socket fd);
bool ConnectIpv4(Socket fd, const std::string &address, int port,
                 Milliseconds timeout, const std::atomic<bool> *stop);

class OwnedSocket {
public:
  explicit OwnedSocket(Socket fd) : fd_(fd) {}
  ~OwnedSocket() { if (fd_ != kInvalidSocket) CloseSocket(fd_); }
  OwnedSocket(const OwnedSocket &) = delete;
  OwnedSocket &operator=(const OwnedSocket &) = delete;
  Socket Get() const { return fd_; }
  Socket Release() { return std::exchange(fd_, kInvalidSocket); }

private:
  Socket fd_;
};

struct TransferTiming {
  Milliseconds firstByte{2000};
  Milliseconds progress{2000};
  Milliseconds control{30000};
  Milliseconds file{1200000};
  std::chrono::steady_clock::time_point cutoff = (std::chrono::steady_clock::time_point::max)();
};

struct ReceivedMessage {
  PacketType type;
  Payload payload;
};

const ByteBudget &IncomingPayloadBudget();
const ByteBudget &OutgoingFileBudget();

std::optional<ReceivedMessage> ReceiveFramedMessage(
    Socket fd, bool allowFiles, const ByteBudget &budget, const TransferTiming &timing,
    std::string &error, const std::atomic<bool> *stop = nullptr);

bool SendFramedMessage(Socket fd, PacketType type, std::span<const std::uint8_t> payload,
                 const TransferTiming &timing, std::string &error,
                 const std::atomic<bool> *stop = nullptr);

inline std::span<const std::uint8_t> JsonBytes(const std::string &json) {
  return {reinterpret_cast<const std::uint8_t *>(json.data()), json.size()};
}

} // namespace mvr::xchange
