// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvrscene.h"
#include "organization/definition_identity.h"
#include "uuidutils.h"

#include <compare>
#include <unordered_set>

namespace perastage::organization {

enum class PositionState { Unassigned, Resolved, LegacyLabel, AmbiguousLabel, MissingReference };

struct PositionKey {
  PositionState state = PositionState::Unassigned;
  std::string value;
  auto operator<=>(const PositionKey &) const = default;
};

struct PositionKeyHash {
  std::size_t operator()(const PositionKey &key) const {
    return std::hash<std::string>{}(key.value) ^ static_cast<std::size_t>(key.state);
  }
};

using PositionKeys = std::unordered_set<PositionKey, PositionKeyHash>;

template <typename T>
using ByPosition = std::unordered_map<PositionKey, T, PositionKeyHash>;

class PositionIndex {
public:
  explicit PositionIndex(const MvrScene &scene) : scene_(scene) {
    for (const auto &[uuid, name] : scene.positions) {
      labels_.Add(uuid, name);
      if (!name.empty()) {
        auto [entry, added] = byName_.try_emplace(name, uuid);
        if (!added)
          entry->second.clear();
      }
    }
  }

  PositionKey FromLegacyLabel(const std::string &name) const {
    if (name.empty())
      return {};
    if (const auto found = byName_.find(name); found != byName_.end()) {
      if (found->second.empty())
        return {PositionState::AmbiguousLabel, name};
      return {PositionState::Resolved, found->second};
    }
    return {PositionState::LegacyLabel, name};
  }

  bool HasLabelOnly(const std::string &reference, const std::string &label) const {
    // Older Rider and table data can store the same label in both fields.
    return !label.empty() && (reference.empty() ||
        (reference == label && !scene_.positions.contains(reference) && !IsValidUuid(reference)));
  }

  PositionKey Resolve(const std::string &reference, const std::string &label) const {
    if (reference.empty() || HasLabelOnly(reference, label))
      return FromLegacyLabel(label);
    if (scene_.positions.contains(reference))
      return {PositionState::Resolved, reference};
    return {PositionState::MissingReference, reference};
  }

  template <typename T> PositionKey For(const T &object) const {
    return Resolve(object.position, object.positionName);
  }

  std::string Label(const PositionKey &key) const {
    if (key.state == PositionState::Resolved) {
      if (const auto found = scene_.positions.find(key.value); found != scene_.positions.end()) {
        if (found->second.empty())
          return "[" + labels_.Disambiguator(key.value) + "]";
        if (labels_.NameIsDuplicate(found->second))
          return found->second + " [" + labels_.Disambiguator(key.value) + "]";
        return found->second;
      }
    }
    return key.value;
  }

  bool IsAmbiguousName(const std::string &name) const {
    return FromLegacyLabel(name).state == PositionState::AmbiguousLabel;
  }

private:
  const MvrScene &scene_;
  std::unordered_map<std::string, std::string> byName_;
  DefinitionIdentityLabels labels_;
};

inline bool SafeForAutomaticLoads(const PositionKey &key) {
  return key.state != PositionState::AmbiguousLabel &&
         key.state != PositionState::MissingReference;
}

} // namespace perastage::organization
