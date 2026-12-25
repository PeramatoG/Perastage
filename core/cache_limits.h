// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace CacheService {
enum class Policy { Lru, Fifo, Stop };
inline constexpr std::uintmax_t MiB = 1024 * 1024;
struct Limits {
  std::uintmax_t bytes = 5120 * MiB; // Zero means unlimited.
  Policy policy = Policy::Lru;
  bool warnings = true;
};

template<class Preferences>
Limits ReadLimits(const Preferences &prefs) {
  Limits limits;
  const auto size = prefs.GetValue("cache_limit_mib").value_or("");
  unsigned value = 0;
  const auto parsed = std::from_chars(size.data(), size.data() + size.size(), value);
  if (parsed.ec == std::errc{} && parsed.ptr == size.data() + size.size() &&
      value <= 1048576)
    limits.bytes = value * MiB;
  const auto policy = prefs.GetValue("cache_limit_policy");
  if (policy == "fifo") limits.policy = Policy::Fifo;
  if (policy == "stop") limits.policy = Policy::Stop;
  limits.warnings = prefs.GetValue("cache_limit_warnings") != "0";
  return limits;
}

template<class Preferences>
void WriteLimits(Preferences &prefs, Limits limits) {
  prefs.SetValue("cache_limit_mib", std::to_string(limits.bytes / MiB));
  prefs.SetValue("cache_limit_policy", limits.policy == Policy::Fifo ? "fifo" :
                 limits.policy == Policy::Stop ? "stop" : "lru");
  prefs.SetValue("cache_limit_warnings", limits.warnings ? "1" : "0");
}

using Warning = std::function<void(const std::string &)>;
void Configure(Limits limits, Warning warning = {});
void Flush();
void Shutdown();

// The lease spans opening, validation and deserialization. Only a hit affects LRU.
class ReadLease {
public:
  explicit ReadLease(const std::filesystem::path &path);
  ~ReadLease();
  ReadLease(const ReadLease &) = delete;
  explicit operator bool() const { return acquired_; }
  void Hit() { hit_ = true; }
private:
  std::filesystem::path path_;
  bool acquired_ = false, hit_ = false;
};

// Geometry can be queued after application startup. Migration must observe
// successful publication before deleting its legacy source.
bool Store(const std::filesystem::path &target, std::string data,
           bool defer = false, bool onlyIfMissing = false);
} // namespace CacheService
