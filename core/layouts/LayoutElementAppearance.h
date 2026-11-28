// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace layouts {
using LayoutColor = std::array<std::uint8_t, 3>;

struct LayoutElementAppearance {
  std::optional<bool> outline;
  std::optional<LayoutColor> outlineColor;
  std::optional<double> outlineWidthPt;
  std::optional<bool> solidBackground;
  std::optional<LayoutColor> backgroundColor;
  bool operator==(const LayoutElementAppearance &) const = default;
  bool HasCustomOutline() const { return outline || outlineColor || outlineWidthPt; }
};

inline constexpr LayoutColor kLayoutWhite{255, 255, 255};
inline constexpr LayoutColor kLayoutBlack{0, 0, 0};
inline constexpr double kDefaultOutlineWidthPt = 0.5;

inline bool IsLayoutOutlineWidth(double width) {
  return std::isfinite(width) && width >= 0.1 && width <= 20.0;
}
} // namespace layouts
