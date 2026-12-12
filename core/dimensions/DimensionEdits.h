// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "DimensionDocument.h"
#include <functional>
#include <span>

namespace dimensions {

// Replaces only the measured components of B. The other coordinates retain
// their exact authored values, including the perpendicular world coordinate.
inline bool SetDistance(LinearDimension &d, double metres) {
  const auto current = Measure(d);
  if (!current || !Bounded(metres) || metres < 1e-8) return false;
  if (metres == current->metres) return true;
  auto candidate = d;
  const auto basis = Axes(d.plane);
  const auto change = [&](int axis) {
    const auto delta = d.second[axis] - d.first[axis];
    candidate.second[axis] = d.first[axis] + delta / current->metres * metres;
  };
  if (d.kind != Kind::Vertical) change(basis.horizontal);
  if (d.kind != Kind::Horizontal) change(basis.vertical);
  if (!Valid(candidate)) return false;
  d = std::move(candidate);
  return true;
}

template <typename Change, typename Allowed>
bool EditRecords(Document &document, std::span<const std::string> ids,
                 Change change, Allowed allowed) {
  if (!document.supported || ids.empty()) return false;
  std::vector<std::pair<std::size_t, LinearDimension>> replacements;
  replacements.reserve(ids.size());
  for (const auto &id : ids) {
    const auto entry = std::ranges::find(document.records, id, &LinearDimension::id);
    if (entry == document.records.end() || !allowed(*entry)) return false;
    auto candidate = *entry;
    if (!change(candidate) || candidate.id != entry->id || !Valid(candidate) || !allowed(candidate))
      return false;
    replacements.emplace_back(static_cast<std::size_t>(entry - document.records.begin()),
                              std::move(candidate));
  }
  for (auto &[index, candidate] : replacements) document.records[index] = std::move(candidate);
  return true;
}

} // namespace dimensions
