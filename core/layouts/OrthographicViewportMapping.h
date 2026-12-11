// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace layouts {
inline constexpr double kOrthographicPixelsPerMeter = 25.0;

inline double OrthographicWorldSpan(double cameraPixels, double cameraZoom) {
  return cameraPixels / (kOrthographicPixelsPerMeter * cameraZoom);
}

inline double FitOrthographicViewport(double worldWidth, double worldHeight,
                                      double targetWidth, double targetHeight) {
  return std::min(targetWidth / worldWidth, targetHeight / worldHeight);
}

inline int ResolveFreeCameraDimension(int savedPixels, double framePoints) {
  if (savedPixels > 0) return savedPixels;
  if (!std::isfinite(framePoints) || framePoints < 1 ||
      framePoints > std::numeric_limits<int>::max()) return 0;
  return static_cast<int>(std::round(framePoints));
}
} // namespace layouts
