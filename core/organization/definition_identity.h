// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <string>
#include <unordered_map>

namespace perastage::organization {

inline std::string ShortUuid(const std::string &uuid) {
  constexpr std::size_t shortLength = 8;
  return uuid.size() > shortLength ? uuid.substr(uuid.size() - shortLength) : uuid;
}

class DefinitionIdentityLabels {
public:
  void Add(const std::string &uuid, const std::string &name) {
    ++names_[name];
    ++shortUuids_[ShortUuid(uuid)];
  }

  bool NameIsDuplicate(const std::string &name) const {
    const auto found = names_.find(name);
    return found != names_.end() && found->second > 1;
  }

  std::string Disambiguator(const std::string &uuid) const {
    auto shortId = ShortUuid(uuid);
    const auto found = shortUuids_.find(shortId);
    return found != shortUuids_.end() && found->second > 1 ? uuid : shortId;
  }

private:
  std::unordered_map<std::string, std::size_t> names_, shortUuids_;
};

} // namespace perastage::organization
