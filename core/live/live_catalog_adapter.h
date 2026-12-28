#pragma once

#include "command/catalog_job.h"
#include "local_ipc/local_ipc_contract.h"

#include <atomic>
#include <future>
#include <cstdint>

namespace perastage::live {
// Calls are serialized by the host. Worker inputs own their data, never a scene.
class CatalogEndpoint {
public:
  using Prepare = std::function<catalog::Job(const catalog::Request &)>;
  std::string Handle(const local_ipc::Request &, const Prepare &);
  bool Running();
  void Invalidate();
  void Stop();
  ~CatalogEndpoint() { Stop(); }

private:
  std::uint64_t generation_{};
  std::atomic<bool> cancel_{false};
  std::future<std::string> pending_;
  std::string id_, completed_;
};
} // namespace perastage::live
