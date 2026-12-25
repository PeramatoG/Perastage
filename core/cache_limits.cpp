// This file is part of Perastage. License: GPL-3.0-or-later.
#include "cache_service_internal.h"
#include "apppaths.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <future>
#include <map>
#include <mutex>
#include <sstream>
#include <set>
#include <thread>

namespace CacheService {
namespace {
namespace fs = std::filesystem;
using Path = fs::path;
using Clock = std::chrono::steady_clock;
using Stamp = std::int64_t;

Stamp Timestamp(fs::file_time_type time = fs::file_time_type::clock::now()) {
  return std::chrono::duration_cast<std::chrono::microseconds>(
      time.time_since_epoch()).count();
}

// A reader never waits for a directory walk or the completion of a write.
struct Access {
  std::mutex mutex;
  std::map<Path, unsigned> readers;
  std::map<Path, Stamp> hits;
  std::set<Path> writing;
  Stamp last = 0;
  Stamp Next() { return last = std::max(last + 1, Timestamp()); }
};

Access &Registry() {
  static Access access;
  return access;
}

class Exclusive {
public:
  explicit Exclusive(const Path &path) : target(path) {
    auto &access = Registry();
    std::lock_guard lock(access.mutex);
    if (!access.readers.contains(path) && access.writing.insert(path).second) {
      acquired = true;
    }
  }
  ~Exclusive() {
    if (!acquired) return;
    auto &access = Registry();
    std::lock_guard lock(access.mutex);
    access.writing.erase(target);
  }
  Path target;
  bool acquired = false;
};

bool SafeTarget(const Path &path, const Path &root) {
  if (!detail::SafeDirectoryUnder(path.parent_path(), root.parent_path()))
    return false;
  std::error_code ec;
  const auto status = fs::symlink_status(path, ec);
  return ec == std::errc::no_such_file_or_directory ||
         (!ec && fs::is_regular_file(status));
}

// Never truncate a live cache entry. A failed replacement leaves it intact.
bool Publish(const Path &path, const Path &root, const std::string &bytes) {
  const Path temporary = Path(path).concat(".part");
  if (!SafeTarget(path, root) || !SafeTarget(temporary, root)) return false;
  std::error_code ec;
  fs::remove(temporary, ec);
  if (ec) return false;
  std::ofstream out(temporary, std::ios::binary);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (out && SafeTarget(path, root)) {
    fs::rename(temporary, path, ec);
    if (!ec) return true;
  }
  fs::remove(temporary, ec);
  return false;
}

struct Entry {
  std::uintmax_t bytes;
  Stamp created, used;
};

// Only the cache worker touches this index. The manifest supplies ordering
// hints, never deletion paths or byte counts.
class Index {
public:
  Limits limits;
  Warning warn;
  Path root;
  bool ready = false;
  bool dirty = false;
  std::map<Path, Entry> entries;
  std::uintmax_t usage = 0;
  Clock::time_point lastNotice{}, lastFailure{}, lastReconcile{};

  void Notice(const char *text, bool failure = false) {
    if (!warn || (!failure && !limits.warnings)) return;
    auto &last = failure ? lastFailure : lastNotice;
    const auto now = Clock::now();
    if (last != Clock::time_point{} && now - last < std::chrono::minutes(1)) return;
    last = now;
    warn(text);
  }

  void Scan(const Path &directory) {
    ready = false;
    root = directory;
    entries.clear();
    const auto result = detail::Scan(root, [&](const Path &path, auto size) {
      std::error_code ec;
      auto time = Timestamp(fs::last_write_time(path, ec));
      if (ec) time = Timestamp();
      entries.emplace(path, Entry{size, time, time});
    });
    usage = result.bytes;
    ready = result.Succeeded();
    if (!ready) Notice("Cache accounting incomplete. Writes suspended.", true);
    const auto manifest = root / ".usage-v1";
    if (!SafeTarget(manifest, root)) return;
    std::ifstream in(manifest);
    std::string name;
    Stamp created, used;
    while (in >> name >> created >> used) {
      if (name.size() > 128 || name.find("..") != std::string::npos ||
          name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/._") !=
              std::string::npos) continue;
      auto found = entries.find(root / name);
      if (found != entries.end()) {
        found->second.created = created;
        found->second.used = used;
      }
    }
  }

  void Touch() {
    std::map<Path, Stamp> hits;
    auto &access = Registry();
    {
      std::lock_guard lock(access.mutex);
      hits.swap(access.hits);
    }
    for (const auto &[path, when] : hits)
      if (auto it = entries.find(path); it != entries.end()) {
        it->second.used = std::max(it->second.used, when);
        dirty = true;
      }
  }

  void Checkpoint() {
    Touch();
    if (!dirty || !ready || entries.empty()) return;
    std::ostringstream data;
    for (const auto &[path, entry] : entries)
      data << path.lexically_relative(root).generic_string() << ' '
           << entry.created << ' ' << entry.used << '\n';
    if (!Publish(root / ".usage-v1", root, data.str()))
      Notice("Could not save cache usage metadata.", true);
    dirty = false;
  }

  bool MakeRoom(const Path &target, std::uintmax_t incoming) {
    const auto maximum = limits.bytes;
    if (!maximum) return true;
    const auto old = entries.contains(target) ? entries.at(target).bytes : 0;
    if (incoming > maximum) {
      Notice("Cache entry exceeds the configured limit. Skipping disk cache.");
      return false;
    }
    if (usage <= maximum && usage - old <= maximum - incoming) return true;
    if (limits.policy == Policy::Stop) {
      // Reconcile externally removed files only under pressure. No directory
      // traversal is needed and a full cache cannot cause a stat storm.
      const auto now = Clock::now();
      if (lastReconcile == Clock::time_point{} ||
          now - lastReconcile >= std::chrono::seconds(5)) {
        lastReconcile = now;
        std::erase_if(entries, [&](const auto &item) {
          std::error_code ec;
          if (fs::exists(item.first, ec) || ec) return false;
          usage -= item.second.bytes;
          dirty = true;
          return true;
        });
        const auto replaced = entries.contains(target) ? entries.at(target).bytes : 0;
        if (usage <= maximum && usage - replaced <= maximum - incoming) return true;
      }
      Notice("Cache limit reached. New disk cache writes paused.");
      return false;
    }
    Notice("Cache limit reached. Removing regenerable entries.");
    Touch();
    std::vector<std::pair<Stamp, Path>> candidates;
    for (const auto &[path, entry] : entries)
      if (path != target)
        candidates.emplace_back(limits.policy == Policy::Lru ? entry.used : entry.created, path);
    std::sort(candidates.begin(), candidates.end());
    const auto goal = std::max(incoming, maximum - maximum / 10) - incoming;
    for (const auto &[stamp, path] : candidates) {
      if (usage - old <= goal) break;
      std::error_code ec;
      if (!SafeTarget(path, root) || !detail::RemoveIdle(path, ec)) {
        if (ec != std::errc::device_or_resource_busy)
          Notice("Could not remove a cache entry.", true);
        continue;
      }
      usage -= entries.at(path).bytes;
      entries.erase(path);
      dirty = true;
    }
    return usage - old <= maximum - incoming;
  }

  bool Write(const Path &path, const std::string &data, bool onlyIfMissing) {
    if (!ready || !SafeTarget(path, root) ||
        !SafeTarget(Path(path).concat(".part"), root)) return false;
    std::error_code ec;
    if (onlyIfMissing && (fs::exists(path, ec) || ec)) return false;
    Exclusive writer(path);
    if (!writer.acquired || !MakeRoom(path, data.size())) return false;
    if (!Publish(path, root, data)) {
      Notice("Could not publish disk cache entry.", true);
      return false;
    }
    auto &access = Registry();
    std::lock_guard lock(access.mutex);
    const auto now = access.Next();
    auto &entry = entries.try_emplace(path, Entry{0, now, now}).first->second;
    usage -= entry.bytes;
    entry.used = now;
    entry.bytes = data.size();
    usage += entry.bytes;
    dirty = true;
    return true;
  }
};

// Serialize accounting, eviction and publication on one owned worker. The
// geometry queue is bounded independently of the on-disk setting.
class Worker {
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<std::packaged_task<void()>> work;
  bool stopping = false;
  std::size_t queued = 0;
  std::thread thread;

  void Run() {
    auto next = Clock::now() + std::chrono::minutes(1);
    for (;;) {
      std::unique_lock lock(mutex);
      changed.wait_until(lock, next, [&] { return stopping || !work.empty(); });
      if (Clock::now() >= next || (stopping && work.empty())) {
        const bool done = stopping && work.empty();
        lock.unlock();
        try { index.Checkpoint(); } catch (...) { /* Optional metadata. */ }
        if (done) return;
        next = Clock::now() + std::chrono::minutes(1);
        continue;
      }
      auto job = std::move(work.front());
      work.pop_front();
      lock.unlock();
      job();
    }
  }

public:
  Index index;
  std::atomic<bool> configured{false};
  std::atomic<std::uintmax_t> maximum{Limits{}.bytes};
  std::atomic<bool> oversizedReported{false};
  Worker() {
    Registry();
    thread = std::thread([this] { Run(); });
  }
  ~Worker() { Stop(); }
  void Stop() {
    {
      std::lock_guard lock(mutex);
      stopping = true;
    }
    changed.notify_one();
    if (thread.joinable()) thread.join();
  }

  template<class Function>
  auto Post(Function function, std::size_t bytes = 0) {
    std::packaged_task<decltype(function(index))()> task(
        [this, fn = std::move(function)] { return fn(index); });
    auto future = task.get_future();
    std::lock_guard lock(mutex);
    if (stopping || (bytes && queued && (queued >= 64 * MiB ||
        bytes > 64 * MiB - queued || work.size() >= 256)))
      return decltype(future){};
    work.emplace_back([this, bytes, task = std::move(task)]() mutable {
      task();
      std::lock_guard done(mutex);
      queued -= bytes;
    });
    queued += bytes;
    changed.notify_one();
    return future;
  }
};

Worker &Service() {
  static Worker worker;
  return worker;
}
} // namespace

ReadLease::ReadLease(const Path &path) : path_(path) {
  auto &access = Registry();
  std::lock_guard lock(access.mutex);
  if (access.writing.contains(path)) return;
  ++access.readers[path];
  acquired_ = true;
}

ReadLease::~ReadLease() {
  if (!acquired_) return;
  auto &access = Registry();
  std::lock_guard lock(access.mutex);
  if (--access.readers.at(path_) == 0) access.readers.erase(path_);
  if (hit_) {
    try { access.hits[path_] = access.Next(); } catch (...) { /* Optional hint. */ }
  }
}

bool detail::RemoveIdle(const Path &path, std::error_code &ec) {
  Exclusive removal(path);
  if (!removal.acquired) {
    ec = std::make_error_code(std::errc::device_or_resource_busy);
    return false;
  }
  fs::remove(path, ec);
  return !ec;
}

std::future<Result> detail::ClearOrdered(const Path &root) {
  return Service().Post([root](Index &index) {
    index.ready = false;
    auto result = ClearFiles(root);
    index.Scan(root);
    return result;
  });
}

std::future<Result> RequestStatistics() {
  return Service().Post([root = AppPaths::GetCacheRoot()](Index &index) {
    if (!index.ready || index.root != root) return GetStatistics(root, {});
    Result result;
    result.bytes = index.usage;
    return result;
  });
}

void Configure(Limits limits, Warning warning) {
  try {
    auto &service = Service();
    service.Post([root = AppPaths::GetCacheRoot(), limits, warning](Index &index) {
      if (warning) index.warn = warning;
      index.limits = limits;
      index.Checkpoint();
      index.Scan(root);
      index.lastReconcile = {};
      if (index.ready) index.MakeRoom({}, 0);
    });
    service.maximum = limits.bytes;
    service.oversizedReported = false;
    service.configured = true;
  } catch (...) { /* Failure to start a cache worker cannot block startup. */ }
}

bool Store(const Path &target, std::string data, bool defer, bool onlyIfMissing) {
  try {
    const auto root = AppPaths::GetCacheRoot();
    if (target != target.lexically_normal() || !detail::IsOwnedCacheFile(target, root) ||
        (target.parent_path() == root / "gdtf" && target.filename() != "catalog.json") ||
        data.empty() || !IsSafeCacheFile(target)) return false;
    auto &service = Service();
    const auto maximum = service.maximum.load();
    if (maximum && data.size() > maximum) {
      if (!service.oversizedReported.exchange(true))
        service.Post([](Index &index) {
          index.Notice("Cache entry exceeds the configured limit. Skipping disk cache.");
        });
      return false;
    }
    const auto queued = defer && service.configured ? data.size() : 0;
    auto result = service.Post(
        [root, target, bytes = std::move(data), onlyIfMissing](Index &index) {
          if (index.root != root) index.Scan(root);
          return index.Write(target, bytes, onlyIfMissing);
        }, queued);
    return result.valid() && (queued || result.get());
  } catch (...) { return false; }
}

void Flush() {
  Service().Post([](Index &index) { index.Checkpoint(); }).get();
}
void Shutdown() {
  try { Service().Stop(); } catch (...) { /* The worker may never have started. */ }
}
} // namespace CacheService
