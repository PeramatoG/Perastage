#pragma once
#include "cache_limits.h"
#include <functional>
#include <future>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <unordered_map>

namespace CacheService {
// Scoped to one immutable resource batch on the owning thread. Preparation and
// source identity work are reused; file/ancestor symlink checks stay live.
class ViewerCacheBatch {
public:
  ViewerCacheBatch();
  ~ViewerCacheBatch();
  ViewerCacheBatch(const ViewerCacheBatch &) = delete;
  ViewerCacheBatch &operator=(const ViewerCacheBatch &) = delete;
  bool prepared = false;
  std::vector<std::filesystem::path> directories;
  std::unordered_map<std::string, std::string> identities;
private:
  ViewerCacheBatch *previous = nullptr;
};
struct Result {
  std::uintmax_t bytes = 0;
  std::uintmax_t removedFiles = 0;
  std::vector<std::string> errors;
  bool Succeeded() const { return errors.empty(); }
};

// All operations reject symlink directories and report filesystem failures.
bool EnsureDirectories();
Result GetStatistics();
Result GetStatistics(const std::filesystem::path &root, const std::function<bool()> &stop);
Result Clear();
std::future<Result> RequestClear();
std::future<Result> RequestStatistics();
// Called only with installed and Perastage-owned library roots, never configured
// external user-library paths. Names and binary headers must both match.
Result CleanupLegacyViewerCaches(const std::filesystem::path &libraryRoot);
std::filesystem::path ViewerCachePath(const std::string &sourcePath,
                                      const std::string &mode, bool gdtf);
bool MarkCatalogMigrationComplete();
bool IsSafeCacheFile(const std::filesystem::path &file);
bool IsSafeDirectory(const std::filesystem::path &directory);
} // namespace CacheService
