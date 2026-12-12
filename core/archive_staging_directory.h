#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

namespace perastage::archive {

// A private sibling directory keeps publication on the destination filesystem.
class StagingDirectory {
public:
  explicit StagingDirectory(const std::filesystem::path &parent) {
    static std::atomic<std::uint64_t> sequence{0};
    const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    for (int attempt = 0; attempt < 8; ++attempt) {
      auto candidate = parent / (".perastage-stage-" + std::to_string(ticks) + "-" +
                                 std::to_string(sequence.fetch_add(1)));
      std::error_code error;
      if (std::filesystem::create_directory(candidate, error)) {
        path_ = std::move(candidate);
        break;
      }
      if (error) break;
    }
  }

  ~StagingDirectory() {
    if (path_.empty()) return;
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }
  StagingDirectory(const StagingDirectory &) = delete;
  StagingDirectory &operator=(const StagingDirectory &) = delete;

  bool Valid() const { return !path_.empty(); }
  const std::filesystem::path &Path() const { return path_; }

private:
  std::filesystem::path path_;
};

} // namespace perastage::archive
