#pragma once
#include "command/scene_build.h"
#include "library/scene_assets.h"
#include "live/live_request_executor.h"
#include "local_ipc/local_ipc_contract.h"

namespace perastage::live {
using scene_assets::Library;
struct BuildSession {
  std::string session, preview, normalized;
  std::function<std::string()> revision;
  std::function<bool()> busy;
  scene_assets::Roots libraries;
};
ExecutionResult BuildScene(const local_ipc::Request &, command::ExecutionContext &, BuildSession &,
                           const scene_access::Flags &);
} // namespace perastage::live
