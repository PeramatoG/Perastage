#pragma once

#include "PageSetup.h"
#include <cmath>

namespace gui::layoutinteraction {
// Snap absolute paper positions so the point rounding error never accumulates.
inline double GridDelta(double origin, double delta, double mm) {
  const double step = mm * print::kPointsPerMillimeter;
  return delta == 0 ? 0 : std::round((origin + delta) / step) * step - origin;
}
} // namespace gui::layoutinteraction
