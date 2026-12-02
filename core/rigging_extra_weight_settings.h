#pragma once

#include <optional>
#include <string>
#include <unordered_map>

#include "organization/position_identity.h"

namespace RiggingExtraWeightSettings {

struct Entry {
  float valueKg = 0.0f;
  bool requiresValidation = false;
  std::optional<perastage::organization::PositionKey> target;
};

using EntriesByPosition = std::unordered_map<std::string, Entry>;
using namespace perastage::organization;
struct ResolvedEntries {
  ByPosition<float> kilograms;
  ByPosition<std::string> storageKeys;
  std::vector<std::string> unresolved;
  ByPosition<bool> blocked;
};

constexpr const char *ConfigKey() { return "rigging_position_extra_weights_v1"; }

EntriesByPosition ParseEntries(const std::optional<std::string> &serialized);
std::string SerializeEntries(const EntriesByPosition &entries);
ResolvedEntries ResolveEntries(const MvrScene &scene, const EntriesByPosition &entries);
bool BindLegacyEntry(const MvrScene &scene, EntriesByPosition &entries,
                     const std::string &positionUuid);
void SetEntry(EntriesByPosition &entries, const ResolvedEntries &resolved,
              const PositionKey &position, std::optional<Entry> entry);

} // namespace RiggingExtraWeightSettings
