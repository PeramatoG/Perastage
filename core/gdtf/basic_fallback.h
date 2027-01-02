#pragma once

#include <array>
#include <filesystem>
#include <string_view>

namespace gdtf::fallback {
// Ordered installed candidates. Legacy aliases remain readable and must not
// become dictionary matches for provisional fixtures.
inline constexpr auto primary = "Dummy 1ch.gdtf";
inline constexpr auto legacy = "Generic 1ch.gdtf";
inline constexpr std::array names{primary, "Perastage@Dummy_1ch@Perastage.gdtf",
    "Unknown@Dummy_1ch@Perastage.gdtf", legacy, "Generic@Generic_1ch@Perastage.gdtf"};

inline std::filesystem::path Resolve(const std::filesystem::path &directory) {
  for (const auto *name : names) {
    std::error_code ec;
    auto path = directory / name;
    if (std::filesystem::is_regular_file(path, ec)) return path;
  }
  return {};
}
} // namespace gdtf::fallback
