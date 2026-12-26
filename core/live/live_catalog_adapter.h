#pragma once

#include "gdtf/live_catalog.h"
#include "local_ipc/local_ipc_contract.h"

#include <atomic>
#include <future>

namespace perastage::live {
// Calls are serialized by the host. Worker inputs own their data, never a scene.
class CatalogEndpoint {
public:
  using Prepare = std::function<catalog::Input(const catalog::Request &)>;
  std::string Handle(const local_ipc::Request &, const Prepare &);
  bool Running();
  void Stop();
  ~CatalogEndpoint() { Stop(); }

private:
  catalog::Catalog catalog_;
  std::atomic<bool> cancel_{false};
  std::future<std::string> pending_;
  std::string id_, completed_;
  std::uint64_t sequence_ = 0;
};
} // namespace perastage::live
