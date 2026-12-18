#pragma once

#include <cmath>

namespace gui::layoutinteraction {
// Snap absolute paper positions so the point rounding error never accumulates.
inline double GridDelta(double origin, double delta) {
  constexpr double step = 2.0 * 72.0 / 25.4;
  return delta == 0 ? 0 : std::round((origin + delta) / step) * step - origin;
}
} // namespace gui::layoutinteraction
