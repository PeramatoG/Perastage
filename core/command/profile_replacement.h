#pragma once

#include "command/command_dmx.h"
#include "gdtf/fixture_profile_replacement.h"

namespace perastage::command::profiles {
// Owned by the download session until a scene or its Undo history pins it.
struct Package {
  std::string rid, digest, path, filename;
  runtime_storage::SceneResourceLeasePtr lease;
  std::shared_ptr<const gdtf::GdtfModeChannelDocument> modes;
  gdtf::GdtfDescriptionSnapshot description;
  std::optional<fixture_network::WireNames> wires;
  std::function<bool()> verify;
  std::function<bool(const Fixture &)> identical;
};

struct Plan {
  fixture_replacement::Batch changes;
  std::vector<dmx::Finding> findings;
  std::string error, detail, uuid, token;
};

Plan Prepare(ExecutionContext &, const Package &, const std::string &mode,
             const std::vector<std::string> &ids, const dmx_patch::DocumentResolver &,
             std::size_t revision, std::size_t epoch);
MutationSummary Publish(ExecutionContext &, Plan &, const Package &);
} // namespace perastage::command::profiles
