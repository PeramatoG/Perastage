#include "rigging_extra_weight_settings.h"

#include <map>
#include <algorithm>

#include "json.hpp"

namespace RiggingExtraWeightSettings {

EntriesByPosition ParseEntries(const std::optional<std::string> &serialized) {
  EntriesByPosition result;
  if (!serialized || serialized->empty())
    return result;

  const nlohmann::json parsed = nlohmann::json::parse(*serialized, nullptr, false);
  if (!parsed.is_object())
    return result;

  for (auto it = parsed.begin(); it != parsed.end(); ++it) {
    if (!it.value().is_object())
      continue;

    Entry entry;
    if (const auto valueIt = it.value().find("valueKg");
        valueIt != it.value().end() && valueIt->is_number()) {
      entry.valueKg = static_cast<float>(valueIt->get<double>());
    }
    if (const auto sourceIt = it.value().find("source");
        sourceIt != it.value().end() && sourceIt->is_string() &&
        sourceIt->get<std::string>() == "auto_unvalidated") {
      entry.requiresValidation = true;
    }

    if (const auto target = it.value().find("target"); target != it.value().end() &&
        target->is_object()) {
      if (const auto uuid = target->find("uuid"); uuid != target->end() && uuid->is_string())
        entry.target = PositionKey{PositionState::Resolved, uuid->get<std::string>()};
      else if (target->contains("unassigned"))
        entry.target = PositionKey{};
      else if (const auto label = target->find("legacyLabel"); label != target->end() && label->is_string())
        entry.target = PositionKey{PositionState::LegacyLabel, label->get<std::string>()};
    }
    result[it.key()] = entry;
  }

  return result;
}

std::string SerializeEntries(const EntriesByPosition &entries) {
  nlohmann::json root = nlohmann::json::object();
  std::map<std::string, Entry> sortedEntries(entries.begin(), entries.end());
  for (const auto &[position, entry] : sortedEntries) {
    nlohmann::json item = nlohmann::json::object();
    item["valueKg"] = entry.valueKg;
    item["source"] = entry.requiresValidation ? "auto_unvalidated" : "manual";
    if (entry.target) {
      switch (entry.target->state) {
      case PositionState::Resolved: item["target"]["uuid"] = entry.target->value; break;
      case PositionState::Unassigned: item["target"]["unassigned"] = true; break;
      case PositionState::LegacyLabel: item["target"]["legacyLabel"] = entry.target->value; break;
      default: break;
      }
    }
    root[position] = std::move(item);
  }
  return root.dump();
}

ResolvedEntries ResolveEntries(const MvrScene &scene, const EntriesByPosition &entries) {
  ResolvedEntries result;
  const PositionIndex positions(scene);
  for (const auto &[storageKey, entry] : entries) {
    auto target = entry.target.value_or(positions.FromLegacyLabel(storageKey));
    const auto &legacyName = entry.target && entry.target->state == PositionState::LegacyLabel
        ? entry.target->value : storageKey;
    if (entry.target && entry.target->state == PositionState::LegacyLabel)
      target = positions.FromLegacyLabel(legacyName);
    if (!entry.target && storageKey == "Unassigned" && target.state == PositionState::LegacyLabel)
      target = {};
    if (target.state == PositionState::AmbiguousLabel ||
        (!entry.target && storageKey == "Unassigned" && target.state == PositionState::Resolved)) {
      result.unresolved.push_back(storageKey);
      for (const auto &[uuid, label] : scene.positions)
        if (label == legacyName)
          result.blocked[{PositionState::Resolved, uuid}] = true;
      if (storageKey == "Unassigned")
        result.blocked[{}] = true;
    } else if (target.state == PositionState::Resolved && !scene.positions.contains(target.value)) {
      result.unresolved.push_back(storageKey);
    } else if (const auto [existing, added] = result.storageKeys.try_emplace(target, storageKey); !added) {
      result.unresolved.push_back(storageKey);
      result.unresolved.push_back(existing->second);
      result.blocked[target] = true;
    } else {
      result.kilograms.emplace(target, entry.valueKg);
    }
  }
  for (const auto &[target, blocked] : result.blocked) {
    result.kilograms.erase(target);
    result.storageKeys.erase(target);
  }
  std::ranges::sort(result.unresolved);
  result.unresolved.erase(std::unique(result.unresolved.begin(), result.unresolved.end()), result.unresolved.end());
  return result;
}

bool BindLegacyEntry(const MvrScene &scene, EntriesByPosition &entries,
                     const std::string &positionUuid) {
  const PositionKey key{PositionState::Resolved, positionUuid};
  const auto resolved = ResolveEntries(scene, entries);
  const auto found = resolved.storageKeys.find(key);
  if (found == resolved.storageKeys.end())
    return false;
  auto &entry = entries.at(found->second);
  if (entry.target && entry.target->state != PositionState::LegacyLabel)
    return false;
  entry.target = key;
  return true;
}

void SetEntry(EntriesByPosition &entries, const ResolvedEntries &resolved,
              const PositionKey &position, std::optional<Entry> entry) {
  if (const auto found = resolved.storageKeys.find(position); found != resolved.storageKeys.end()) {
    if (entry) {
      entry->target = position;
      entries[found->second] = *entry;
    } else {
      entries.erase(found->second);
    }
  } else if (entry) {
    std::string key = position.value;
    while (entries.contains(key))
      key += "#";
    entry->target = position;
    entries.emplace(std::move(key), *entry);
  }
}

} // namespace RiggingExtraWeightSettings
