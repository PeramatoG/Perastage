// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "mvrscene.h"
#include "uuidutils.h"
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <charconv>
#include <string_view>

namespace rider {
inline bool TryParseFloat(const std::string &text, float &out) {
  if (text.empty())
    return false;

  const auto first =
      std::find_if_not(text.begin(), text.end(),
                       [](unsigned char c) { return std::isspace(c); });
  if (first == text.end())
    return false;
  const auto last =
      std::find_if_not(text.rbegin(), text.rend(), [](unsigned char c) {
        return std::isspace(c);
      }).base();
  std::string_view trimmed(&(*first), static_cast<size_t>(last - first));

  errno = 0;
  std::string trimmedText(trimmed);
  char *endPtr = nullptr;
  const double parsed = std::strtod(trimmedText.c_str(), &endPtr);
  if (endPtr == trimmedText.c_str() + trimmedText.size() && errno != ERANGE && std::isfinite(parsed) && std::abs(parsed) <= 1e9) {
    out = static_cast<float>(parsed);
    return true;
  }
  return false;
}

inline bool TryParseInt(std::string_view text, int &out) {
  if (text.empty())
    return false;

  const auto first =
      std::find_if_not(text.begin(), text.end(),
                       [](unsigned char c) { return std::isspace(c); });
  if (first == text.end())
    return false;
  const auto last =
      std::find_if_not(text.rbegin(), text.rend(), [](unsigned char c) {
        return std::isspace(c);
      }).base();
  std::string_view trimmed(&(*first), static_cast<size_t>(last - first));

  int value = 0;
  auto begin = trimmed.data();
  auto end = trimmed.data() + trimmed.size();
  auto result = std::from_chars(begin, end, value);
  if (result.ec == std::errc{} && result.ptr == end) {
    out = value;
    return true;
  }
  return false;
}

inline bool NumberingInstruction(std::string_view label) {
  const auto separator = label.find(':');
  if (separator == label.npos)
    return false;
  std::string prefix;
  for (const unsigned char c : label.substr(0, separator))
    if (!std::isspace(c))
      prefix += static_cast<char>(std::tolower(c));
  return prefix == "enadelante" || prefix == "onwards" || prefix == "andup";
}
// Bound numeric expansion before either preview or publication. A compound
// request can inherit the first quantity on every subsequent '+' component.
inline bool WithinLimits(std::string_view text) {
  if (text.size() > 4194304)
    return false;
  int remaining = 20000;
  int pending = 0;
  while (!text.empty()) {
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    if (line.size() > 2048)
      return false;
    text.remove_prefix(end == text.npos ? text.size() : end + 1);
    int inherited = pending;
    pending = 0;
    while (!line.empty()) {
      const auto plus = line.find('+');
      auto part = line.substr(0, plus);
      line.remove_prefix(plus == line.npos ? line.size() : plus + 1);
      const auto start = part.find_first_not_of(" \t*-");
      if (start == part.npos)
        continue;
      part.remove_prefix(start);
      int quantity = 0;
      const auto [ptr, error] = std::from_chars(part.data(), part.data() + part.size(), quantity);
      if (error == std::errc::result_out_of_range)
        return false;
      if (error != std::errc{} || (ptr != part.data() + part.size() && *ptr != ' ' && *ptr != '\t' && *ptr != '\r'))
        quantity = inherited;
      if (error == std::errc{} && (ptr == part.data() + part.size() ||
          part.find_first_not_of(" \t\r", ptr - part.data()) == part.npos) && plus == line.npos)
        pending = quantity;
      if (!inherited)
        inherited = quantity;
      if (quantity < 0 || quantity > remaining)
        return false;
      remaining -= quantity;
    }
  }
  return true;
}

// Reuse a unique named Position. Never bind to an arbitrary duplicate.
class Positions {
  MvrScene &scene;
  std::unordered_map<std::string, std::string> ids;
public:
  explicit Positions(MvrScene &target) : scene(target) {
    for (const auto &[id, name] : scene.positions)
      if (!ids.emplace(name, id).second)
        ids[name].clear();
  }
  std::string Resolve(const std::string &name) {
    if (name.empty() || name == "UNASSIGNED")
      return {};
    auto &id = ids[name];
    if (id.empty()) {
      id = GenerateUuid();
      scene.positions.emplace(id, name);
    }
    return id;
  }
};
} // namespace rider
