#pragma once
#include <string>
#include <string_view>

namespace mvr::gdtf_catalog_matcher {
// Only a leading mode label is an ordinal. Bit depths and group counts are not.
inline std::string_view ExplicitModeNumber(std::string_view normalized) {
  if (!normalized.starts_with("mode")) return {};
  normalized.remove_prefix(4);
  const auto digits = normalized.substr(0, normalized.find_first_not_of("0123456789"));
  const auto first = digits.find_first_not_of('0');
  return first == digits.npos ? std::string_view{} : digits.substr(first);
}

// Retain functional words and colour order. Only discard a numbered mode
// prefix when it introduces a descriptive name.
inline std::string ModeIdentity(const std::string &name) {
  std::string key;
  for (unsigned char ch : name) {
    if (ch >= 'A' && ch <= 'Z')
      ch += 'a' - 'A';
    if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch >= 128)
      key += static_cast<char>(ch);
  }
  if (key.starts_with("mode")) {
    const auto first = key.find_first_not_of("0123456789", 4);
    if (first != std::string::npos && first > 4)
      key.erase(0, first);
  }
  for (const auto bits : {"8", "16", "24", "32"}) {
    const auto prefix = std::string(bits) + "b";
    if (key.ends_with(prefix))
      key += "it";
  }
  if (key.starts_with("ledrgb"))
    key.erase(0, 3);
  if (key == "rgb8" || key == "rgbw8" || key == "rgb16" || key == "rgbw16")
    key += "bit";
  return key;
}
} // namespace mvr::gdtf_catalog_matcher
