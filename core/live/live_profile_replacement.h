#pragma once
#include "live/live_request_executor.h"
#include "local_ipc/local_ipc_contract.h"

namespace perastage::command::profiles { struct Package; }
namespace perastage::live {
ExecutionResult ReplaceProfiles(const local_ipc::Request &, command::ExecutionContext &,
                                const DmxContext &, const command::profiles::Package *);
}
