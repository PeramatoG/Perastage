// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "layouts/OrthographicBasis.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

namespace dimensions {

enum class Kind { Horizontal, Vertical, Aligned };
enum class Plane { XY, XZ, YZ };
enum class Units { Project, Metric, Imperial };
enum class TextAlignment { Centre, Start, End };
using World = std::array<double, 3>;
using Point = std::array<double, 2>;
using Color = std::array<unsigned char, 3>;

inline constexpr char kProjectKey[] = "technical_dimensions";
inline constexpr char kShowIn3DKey[] = "viewer3d_show_dimensions";
inline constexpr int kMaxDimensions = 10000;
inline constexpr double kCoordinateLimit = 1e7;

struct LinearDimension {
  std::string id;
  std::string name;
  std::string layerUuid;
  std::string font = "PerastageSans";
  TextAlignment textAlignment = TextAlignment::Centre;
  Kind kind = Kind::Aligned;
  Plane plane = Plane::XY;
  World first{};
  World second{};
  double offset = 0.25;
  bool visible = true;
  Units units = Units::Project;
  int precision = 2;
  double textSize = 10;
  double lineWidth = 0.5;
  Color textColor{40, 100, 170};
  Color lineColor{40, 100, 170};
  bool operator==(const LinearDimension &) const = default;
};

constexpr layouts::OrthographicBasis Axes(Plane plane) {
  return layouts::GetOrthographicBasis(static_cast<int>(plane));
}

inline Point Project(const World &point, Plane plane) {
  const auto [u, v, n, sign] = Axes(plane);
  return {point[u] * sign, point[v]};
}

inline World AtDepth(Point point, Plane plane, double depth) {
  const auto [u, v, n, sign] = Axes(plane);
  World result{};
  result[u] = point[0] * sign;
  result[v] = point[1];
  result[n] = depth;
  return result;
}

inline bool Bounded(double value) {
  return std::isfinite(value) && std::abs(value) <= kCoordinateLimit;
}

struct Measurement {
  Point first, second;
  Point direction, normal;
  Point lineFirst, lineSecond;
  double metres;
};

inline std::optional<Measurement> Measure(const LinearDimension &d) {
  if (d.kind < Kind::Horizontal || d.kind > Kind::Aligned ||
      d.plane < Plane::XY || d.plane > Plane::YZ || !Bounded(d.offset) ||
      !std::ranges::all_of(d.first, Bounded) || !std::ranges::all_of(d.second, Bounded))
    return {};
  const auto a = Project(d.first, d.plane);
  const auto b = Project(d.second, d.plane);
  const double dx = b[0] - a[0], dy = b[1] - a[1];
  const double metres = d.kind == Kind::Horizontal ? std::abs(dx) :
                        d.kind == Kind::Vertical ? std::abs(dy) : std::hypot(dx, dy);
  if (metres < 1e-8) return {};
  Point direction{1, 0};
  if (d.kind == Kind::Vertical) direction = {0, 1};
  if (d.kind == Kind::Aligned) {
    const double sign = dx < 0 || (dx == 0 && dy < 0) ? -1 : 1;
    direction = {sign * dx / metres, sign * dy / metres};
  }
  const Point normal{-direction[1], direction[0]};
  // Anchor the baseline to the midpoint so reversing the endpoints preserves it.
  const double level = ((a[0] + b[0]) * normal[0] +
                        (a[1] + b[1]) * normal[1]) / 2 + d.offset;
  const auto onLine = [&](Point p) {
    const double delta = level - p[0] * normal[0] - p[1] * normal[1];
    return Point{p[0] + delta * normal[0], p[1] + delta * normal[1]};
  };
  return Measurement{a, b, direction, normal, onLine(a), onLine(b), metres};
}

inline std::array<Point, 3> Handles(const Measurement &m) {
  return {m.first, m.second, Point{(m.lineFirst[0] + m.lineSecond[0]) / 2,
                                  (m.lineFirst[1] + m.lineSecond[1]) / 2}};
}

inline bool Valid(const LinearDimension &d) {
  return d.name.size() <= 256 && d.font.size() <= 512 && d.layerUuid.size() <= 64 &&
         d.textAlignment >= TextAlignment::Centre && d.textAlignment <= TextAlignment::End &&
         d.units >= Units::Project && d.units <= Units::Imperial &&
         d.precision >= 0 && d.precision <= 6 &&
         d.textSize >= 3 && d.textSize <= 72 &&
         d.lineWidth >= 0.1 && d.lineWidth <= 10 && Measure(d).has_value();
}

} // namespace dimensions
