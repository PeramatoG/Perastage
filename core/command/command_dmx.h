#pragma once

#include "command/command_execution.h"
#include "command/command_operation_ids.h"
#include "patch/dmx_patch_snapshot.h"
#include "query/query_contract.h"

namespace perastage::command::dmx {
inline constexpr auto kPatch = query::kPatchQueryId;
struct Options {
  std::string operation;
  std::vector<std::string> uuids, values;
  std::string scope, token;
  int startUniverse = 1, startChannel = 1;
  dmx_patch::Universe universe = 0;
};
struct Mode {
  std::string name;
  std::map<int, int> footprints;
  bool resolved;
};
struct Range {
  std::string mvrBreak;
  dmx_patch::Universe universe;
  int first, last;
};
struct Row {
  std::string uuid, address, mode, previousAddress, previousMode;
  std::map<std::string, dmx_patch::Address> starts;
  std::vector<Range> occupancy;
  std::vector<Mode> modes;
};
struct Finding {
  std::string uuid, code, detail;
  std::string otherUuid{}, address{};
};
struct Report {
  Result result;
  std::string token;
  std::vector<Row> rows;
  std::vector<Finding> findings;
};

Report ReviewReplacement(const Options &, const MvrScene &, const MvrScene &,
                         const dmx_patch::Snapshot &, std::size_t revision, std::size_t epoch);

// The host supplies active-project resource lookup and the current scene revision.
Report Execute(const Options &, ExecutionContext &, const dmx_patch::DocumentResolver &,
               std::size_t revision, std::size_t sceneEpoch);
} // namespace perastage::command::dmx
