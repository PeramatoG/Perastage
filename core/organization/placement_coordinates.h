// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "../decimal_parse.h"
#include "../units/units.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace continuous_placement {
using Coordinates = std::array<float, 3>;

// Commas separate axes unless semicolons explicitly delimit the triple.
// Never let the process locale interpret grouping separators or exponents.
inline std::optional<Coordinates> ParseCoordinates(
    std::string_view input, Units::DistanceUnitSystem units) {
  const char separator = input.find(';') == input.npos ? ',' : ';';
  Coordinates result{};
  for (std::size_t axis = 0; axis < result.size(); ++axis) {
    const auto end = input.find(separator);
    if ((end == input.npos) != (axis == 2)) return {};
    auto part = input.substr(0, end);
    if (end != input.npos) input.remove_prefix(end + 1);
    const auto start = part.find_first_not_of(" \t");
    if (start == part.npos) return {};
    part = part.substr(start, part.find_last_not_of(" \t") - start + 1);
    if (part.front() == '+') {
      part.remove_prefix(1);
      if (part.empty() || part.front() == '-') return {};
    }
    std::string token(part);
    if (separator == ';') std::replace(token.begin(), token.end(), ',', '.');
    double value = 0;
    std::size_t consumed = 0;
    if (token.find_first_of("eE") != token.npos ||
        !perastage::numeric::ParseDecimalPrefix(token, value, consumed) ||
        consumed != token.size()) return {};
    const double metres = Units::DistanceDisplayToMillimeters(value, units) / 1000;
    if (!std::isfinite(metres) || std::abs(metres) > 1e7) return {};
    result[axis] = static_cast<float>(metres);
  }
  return result;
}

enum class EntryAction { Clear, Cancel, Confirm, Correct };
inline EntryAction ResolveEntry(bool escape, bool empty, bool valid) {
  if (escape) return empty ? EntryAction::Cancel : EntryAction::Clear;
  return valid ? EntryAction::Confirm : EntryAction::Correct;
}
} // namespace continuous_placement
