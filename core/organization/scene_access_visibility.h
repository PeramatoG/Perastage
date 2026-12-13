// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <memory>
#include <string>
#include <unordered_set>

enum class MvrNodeType;

namespace perastage::scene_access {

class Index;

// Immutable render projection. Presence means hidden by an inherited or
// explicit scope. Document filters and fixture-type filters stay independent.
class HiddenObjects {
public:
  void Exclude(MvrNodeType type, const std::string &uuid);
  bool Contains(MvrNodeType type, const std::string &uuid) const;
  bool Empty() const;
  bool operator==(const HiddenObjects &) const = default;

private:
  friend class Index;
  std::unordered_set<std::string> fixtures_;
  std::unordered_set<std::string> trusses_;
  std::unordered_set<std::string> supports_;
  std::unordered_set<std::string> objects_;
  std::unordered_set<std::string> groups_;
};

using VisibilitySnapshot = std::shared_ptr<const HiddenObjects>;

} // namespace perastage::scene_access
