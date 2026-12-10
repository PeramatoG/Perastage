// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <string_view>

namespace object_properties_preferences {
inline constexpr auto kVisible = "ui_object_properties_visible";
inline constexpr auto kPaneLayout = "ui_object_properties_pane";
inline constexpr auto kCollapsed = "ui_object_properties_collapsed";
inline bool IsPersonal(std::string_view key) {
  return key == kVisible || key == kPaneLayout || key == kCollapsed;
}
} // namespace object_properties_preferences
