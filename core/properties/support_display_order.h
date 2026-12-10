// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "stringutils.h"

namespace perastage::query {
// Keeps the generated Support table ordinal separate from MVR identifiers.
inline bool SupportDisplayOrder(const auto &a, const auto &b) {
  const auto &left = *a.second;
  const auto &right = *b.second;
  if (left.layer != right.layer) return StringUtils::NaturalLess(left.layer, right.layer);
  if (left.positionName != right.positionName) return StringUtils::NaturalLess(left.positionName, right.positionName);
  if (left.name != right.name) return StringUtils::NaturalLess(left.name, right.name);
  return a.first < b.first;
}
} // namespace perastage::query
