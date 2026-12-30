// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

namespace gui {
// Native selection enumeration supplies membership only. Use the same
// comparator as the displayed model, with the original row breaking ties.
template <class Before, class Key>
std::vector<std::string> VisualSelection(
    std::vector<unsigned> rows, int anchor, int end, Before before, Key key,
    const std::vector<std::string> &previous) {
  const bool reverse = anchor >= 0 && end >= 0 && before(end, anchor);
  std::sort(rows.begin(), rows.end(), before);
  if (reverse) std::reverse(rows.begin(), rows.end());
  std::unordered_set<std::string> pending;
  std::vector<std::string> visual, result;
  for (auto row : rows) {
    auto uuid = key(row);
    if (!uuid.empty() && pending.insert(uuid).second)
      visual.push_back(std::move(uuid));
  }
  for (const auto &uuid : previous)
    if (pending.erase(uuid)) result.push_back(uuid);
  for (const auto &uuid : visual)
    if (pending.erase(uuid)) result.push_back(uuid);
  return result;
}
} // namespace gui
