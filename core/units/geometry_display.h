// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "units.h"
#include <cmath>

namespace Units {
inline int GeometryDecimals(DistanceUnitSystem units) {
  return units == DistanceUnitSystem::Imperial ? 4 : 3;
}

// Quantize in physical space. Decimal feet approximate the nearest millimetre.
inline double GeometryDisplay(double display, DistanceUnitSystem units) {
  const double mm = std::round(DistanceDisplayToMillimeters(display, units));
  return mm == 0 ? 0 : DistanceMillimetersToDisplay(mm, units);
}
} // namespace Units
