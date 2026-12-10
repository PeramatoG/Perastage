// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "focus/fixture_pose.h"
#include <string_view>

namespace perastage::focus {
inline constexpr const char *kMode = "focus_point_orientation";
inline constexpr const char *kWholeModel = "focus_point_rotate_model";
inline constexpr const char *kLines = "focus_point_lines";
inline constexpr std::array kPersonalKeys{kMode, kWholeModel, kLines};

inline bool IsPersonal(std::string_view key) {
  return key == kMode || key == kWholeModel || key == kLines;
}
inline Mode ParseMode(std::string_view value) {
  if (value == "disabled") return Mode::Disabled;
  if (value == "all") return Mode::All;
  return Mode::Conventional;
}
inline Lines ParseLines(std::string_view value) {
  if (value == "never") return Lines::Never;
  if (value == "always") return Lines::Always;
  return Lines::Selected;
}
} // namespace perastage::focus
