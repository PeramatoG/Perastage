#pragma once

#include "command/command_execution.h"
#include "scene_grouping.h"
#include "patch/dmx_patch_snapshot.h"

#include <string>

namespace perastage::live {

struct DmxContext {
  dmx_patch::DocumentResolver resolve;
  std::size_t revision = 0;
  bool provisional = false;
  std::size_t sceneEpoch = 0;
};

struct ExecutionResult {
  std::string response;
  command::MutationSummary mutation;
  bool fixtureDataChanged = false;
};

// Executes one local-live wire request against an explicitly supplied context.
ExecutionResult ExecuteRequest(
    const std::string &wireRequest, command::ExecutionContext &context,
    const scene_grouping::InteractiveTransformPolicy &transformPolicy,
    const DmxContext &dmx = {});

} // namespace perastage::live
