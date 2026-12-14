#pragma once
#include <cmath>
#include <numbers>

namespace viewer2d {
// Counterclockwise in the drawing plane (Y up), about the aligned field anchor.
inline double NormalizeDegrees(double degrees) {
  if (!std::isfinite(degrees)) return 0;
  const double angle = std::remainder(degrees, 360.);
  return angle == 180 ? -180 : angle;
}

struct LabelRotation {
  double c = 1, s = 0;
  static LabelRotation FromDegrees(double degrees) {
    const double angle = NormalizeDegrees(degrees);
    if (!angle) return {};
    if (angle == -180) return {-1, 0};
    if (std::abs(angle) == 90) return {0, angle / 90};
    const double radians = angle * std::numbers::pi / 180;
    return {std::cos(radians), std::sin(radians)};
  }
  bool Active() const { return c != 1 || s != 0; }
  double X(double x, double y) const { return c*x - s*y; }
  double Y(double x, double y) const { return s*x + c*y; }
};
} // namespace viewer2d
