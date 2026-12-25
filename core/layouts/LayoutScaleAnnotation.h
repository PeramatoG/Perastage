// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutElementAppearance.h"
#include "LayoutElementRef.h"
#include "units/units.h"

#include <optional>
#include <string>

namespace layouts {
enum class ScalePresentation { Label, Bar, Both };
enum class ScaleUnits { Project, Metric, Imperial };

struct LayoutScaleAnnotation {
  int id = 0;
  int zIndex = 0;
  LayoutElementRef source{LayoutElementKind::View2D, 0};
  bool ambiguousSource = false;
  double x = 0;
  double y = 0;
  ScalePresentation presentation = ScalePresentation::Bar;
  ScaleUnits units = ScaleUnits::Project;
  double distanceMeters = 5;
  std::optional<double> paperLengthPt;
  int subdivisions = 5;
  bool twoSided = false;
  bool verticalLabels = false;
  bool labelsAbove = false;
  std::string font;
  double fontSize = 9;
  double barHeight = 5;
  LayoutColor ink = kLayoutBlack;
  LayoutColor dark = kLayoutBlack;
  LayoutColor light = kLayoutWhite;
  LayoutElementAppearance appearance;
  std::string prefix;
  bool operator==(const LayoutScaleAnnotation &) const = default;
};
} // namespace layouts
