#pragma once

#include "live/live_request_executor.h"
#include "local_ipc/local_ipc_contract.h"

namespace perastage::live {
std::optional<ExecutionResult> TryDmx(const local_ipc::Request &, command::ExecutionContext &,
                                      const DmxContext &);
} // namespace perastage::live
