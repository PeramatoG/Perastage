#pragma once

#include <algorithm>
#include <cstdint>

namespace perastage::archive {

inline constexpr std::uint64_t MiB = 1024 * 1024;
inline constexpr std::uint64_t GiB = 1024 * MiB;

struct Limits {
  std::uint64_t entries;
  std::uint64_t entryBytes;
  std::uint64_t totalBytes;
  std::uint64_t retainedBytes;
};

inline constexpr Limits MvrLimits{100000, 8 * GiB, 64 * GiB, 128 * MiB};
inline constexpr Limits GdtfLimits{16000, 512 * MiB, 4 * GiB, 512 * MiB};
inline constexpr Limits ProjectLimits{100000, 64 * GiB, 96 * GiB, 128 * MiB};
inline constexpr std::uint64_t SceneXmlBytes = 128 * MiB;
inline constexpr std::uint64_t GdtfXmlBytes = 64 * MiB;

class Budget {
public:
  explicit Budget(Limits limits) : limits_(limits) {}

  bool BeginEntry(std::uint64_t limit) {
    if (entries_ == limits_.entries)
      return false;
    ++entries_;
    entryRemaining_ = std::min(limits_.entryBytes, limit);
    return true;
  }

  std::uint64_t Remaining() const {
    return std::min(entryRemaining_, limits_.totalBytes - bytes_);
  }

  bool Consume(std::uint64_t bytes) {
    if (bytes > Remaining())
      return false;
    entryRemaining_ -= bytes;
    bytes_ += bytes;
    return true;
  }

  std::uint64_t Entries() const { return entries_; }

private:
  Limits limits_;
  std::uint64_t entries_ = 0;
  std::uint64_t bytes_ = 0;
  std::uint64_t entryRemaining_ = 0;
};

} // namespace perastage::archive
