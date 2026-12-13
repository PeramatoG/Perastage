// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LinearDimension.h"
#include "units/units.h"

#include <iomanip>
#include <locale>
#include <sstream>

namespace dimensions {

struct Segment { Point first, second; };
struct Plan {
  std::array<Segment, 7> segments;
  Point textAnchor;
  Point textHalfExtent;
  std::string text;
};

inline std::string Format(double metres, Units mode, int precision,
                          ::Units::DistanceUnitSystem projectUnits) {
  const auto units = mode == Units::Project ? projectUnits :
      mode == Units::Imperial ? ::Units::DistanceUnitSystem::Imperial :
                                ::Units::DistanceUnitSystem::Metric;
  std::ostringstream text;
  text.imbue(std::locale::classic());
  text << std::fixed << std::setprecision(precision)
       << ::Units::DistanceMillimetersToDisplay(metres * 1000, units)
       << ' ' << ::Units::DistanceUnitSuffix(units);
  return text.str();
}

// All positions use signed plane metres. The scale converts paper points or
// screen DIP into metres, so styling does not change the measured distance.
inline Plan Compose(const LinearDimension &d, const Measurement &m,
                    double unitsPerMetre, std::string text) {
  const auto step = [](Point p, Point v, double n) {
    return Point{p[0] + v[0] * n, p[1] + v[1] * n};
  };
  const auto extension = [&](Point origin, Point end) {
    const double delta = (end[0] - origin[0]) * m.normal[0] +
                         (end[1] - origin[1]) * m.normal[1];
    const double sign = delta < 0 ? -1 : 1;
    return Segment{step(origin, m.normal, sign * std::min(std::abs(delta), 2 / unitsPerMetre)),
                   step(end, m.normal, sign * 2 / unitsPerMetre)};
  };
  const auto a = m.lineFirst, b = m.lineSecond;
  const double sense = (b[0] - a[0]) * m.direction[0] + (b[1] - a[1]) * m.direction[1] < 0 ? -1 : 1;
  const double arrow = std::min(5 / unitsPerMetre, m.metres / 3);
  const auto head = [&](Point tip, double sign, double side) {
    return Segment{tip, step(step(tip, m.direction, sign * arrow), m.normal, side * arrow * 0.4)};
  };
  double fraction = 0.5;
  if (d.textAlignment != TextAlignment::Centre) {
    const bool startAtFirst = sense > 0;
    fraction = (d.textAlignment == TextAlignment::Start) == startAtFirst ? 0.0 : 1.0;
  }
  const Point centre{std::lerp(a[0], b[0], fraction), std::lerp(a[1], b[1], fraction)};
  const Point extent{text.size() * d.textSize * 0.32 / unitsPerMetre,
                     d.textSize * 0.65 / unitsPerMetre};
  const double margin = std::abs(m.normal[0]) * extent[0] +
                        std::abs(m.normal[1]) * extent[1] + 2 / unitsPerMetre;
  return {{Segment{a, b}, extension(m.first, a), extension(m.second, b),
           head(a, sense, 1), head(a, sense, -1), head(b, -sense, 1), head(b, -sense, -1)},
          step(centre, m.normal, margin), extent,
          std::move(text)};
}

} // namespace dimensions
