#include "mvr_xchange_packet.h"
#include <algorithm>

namespace mvr::xchange {
namespace {
constexpr uint32_t kHeader = 778682;
constexpr uint32_t kVersion = 1;
// Reads a 32-bit integer in network byte order.
uint32_t ReadU32(std::span<const std::uint8_t> buffer, std::size_t offset) {
  return (static_cast<uint32_t>(buffer[offset]) << 24) |
         (static_cast<uint32_t>(buffer[offset + 1]) << 16) |
         (static_cast<uint32_t>(buffer[offset + 2]) << 8) |
         static_cast<uint32_t>(buffer[offset + 3]);
}

// Reads a 64-bit integer in network byte order.
uint64_t ReadU64(std::span<const std::uint8_t> buffer, std::size_t offset) {
  uint64_t value = 0;
  for (int i = 0; i < 8; ++i)
    value = (value << 8) | buffer[offset + i];
  return value;
}
}

PacketHeaderBytes EncodePacketHeader(PacketType type, std::size_t length) {
  PacketHeaderBytes bytes{};
  const auto put32 = [&](std::size_t offset, std::uint32_t value) {
    for (std::size_t index = 0; index < 4; ++index)
      bytes[offset + index] = static_cast<std::uint8_t>(value >> (24 - 8 * index));
  };
  put32(0, kHeader);
  put32(4, kVersion);
  put32(12, 1);
  put32(16, static_cast<std::uint32_t>(type));
  const auto size = static_cast<std::uint64_t>(length);
  for (std::size_t index = 0; index < 8; ++index)
    bytes[20 + index] = static_cast<std::uint8_t>(size >> (56 - 8 * index));
  return bytes;
}

bool DecodePacketHeader(std::span<const std::uint8_t, kPacketHeaderBytes> bytes,
                        bool allowFiles, PacketHeader &header, std::string &error) {
  if (ReadU32(bytes, 0) != kHeader || ReadU32(bytes, 4) != kVersion) {
    error = "Invalid package header or version.";
    return false;
  }
  const auto number = ReadU32(bytes, 8);
  const auto count = ReadU32(bytes, 12);
  const auto rawType = ReadU32(bytes, 16);
  if (count == 0 || number >= count || count > kMaxPackageCount) {
    error = "Invalid package number or count.";
    return false;
  }
  if (rawType > static_cast<std::uint32_t>(PacketType::MvrFile) ||
      (!allowFiles && rawType != static_cast<std::uint32_t>(PacketType::Json))) {
    error = "Unsupported package payload type for this connection.";
    return false;
  }
  const auto type = static_cast<PacketType>(rawType);
  const auto length = ReadU64(bytes, 20);
  if (length > PayloadLimit(type)) {
    error = "Package payload exceeds the configured limit.";
    return false;
  }
  header = {type, number, count, static_cast<std::size_t>(length)};
  return true;
}

std::vector<uint8_t> EncodePacket(PacketType type, const std::vector<uint8_t> &payload) {
  const auto bytes = EncodePacketHeader(type, payload.size());
  std::vector<uint8_t> out;
  out.reserve(bytes.size() + payload.size());
  out.insert(out.end(), bytes.begin(), bytes.end());
  out.insert(out.end(), payload.begin(), payload.end());
  return out;
}

// Decodes the first complete MVR-xchange TCP packet from a byte buffer.
std::optional<Packet> TryDecodePacket(std::vector<uint8_t> &buffer) {
  Packet packet;
  std::string error;
  if (DecodePacket(buffer, packet, error) != DecodeStatus::Complete) return std::nullopt;
  return packet;
}

// Validates and decodes one bounded TCP Mode package fragment.
DecodeStatus DecodePacket(std::vector<uint8_t> &buffer, Packet &packet, std::string &error) {
  if (buffer.size() < kPacketHeaderBytes) return DecodeStatus::NeedMoreData;
  PacketHeader header;
  if (!DecodePacketHeader(std::span(buffer).first<kPacketHeaderBytes>(), true, header, error))
    return DecodeStatus::Invalid;
  const auto total = kPacketHeaderBytes + header.length;
  if (buffer.size() < total) return DecodeStatus::NeedMoreData;
  packet.type = header.type;
  packet.packageNumber = header.number;
  packet.packageCount = header.count;
  packet.payload.assign(buffer.begin() + kPacketHeaderBytes, buffer.begin() + total);
  buffer.erase(buffer.begin(), buffer.begin() + total);
  return DecodeStatus::Complete;
}

// Adds one ordered package fragment to a bounded transaction reassembly.
DecodeStatus PacketReassembler::Add(Packet fragment, Packet &complete, std::string &error) {
  if (packageCount_ == 0) {
    if (fragment.packageNumber != 0) { error = "Multipart payload does not start with package zero."; return DecodeStatus::Invalid; }
    packageCount_ = fragment.packageCount;
    type_ = fragment.type;
  }
  if (fragment.packageCount != packageCount_ || fragment.type != type_) { error = "Multipart package count or type changed."; Reset(); return DecodeStatus::Invalid; }
  if (fragment.packageNumber != nextPackageNumber_) { error = "Multipart package is duplicate or out of order."; Reset(); return DecodeStatus::Invalid; }
  const std::size_t limit = type_ == PacketType::Json ? kMaxJsonPayloadBytes : kMaxMvrPayloadBytes;
  if (fragment.payload.size() > limit - payload_.size()) { error = "Reassembled payload exceeds the configured limit."; Reset(); return DecodeStatus::Invalid; }
  payload_.insert(payload_.end(), fragment.payload.begin(), fragment.payload.end());
  ++nextPackageNumber_;
  if (nextPackageNumber_ < packageCount_) return DecodeStatus::NeedMoreData;
  complete.type = type_;
  complete.payload = std::move(payload_);
  complete.packageNumber = 0;
  complete.packageCount = 1;
  Reset();
  return DecodeStatus::Complete;
}

// Clears all per-transaction multipart state.
void PacketReassembler::Reset() {
  packageCount_ = 0;
  nextPackageNumber_ = 0;
  payload_.clear();
}

}
