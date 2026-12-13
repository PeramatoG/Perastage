#pragma once
#include "LayoutElementRef.h"
#include <algorithm>
#include <string>
#include <vector>

namespace layouts {
// Empty organization keys represent direct unassigned membership. UUIDs and
// legacy position labels deliberately occupy separate namespaces.
struct LayoutContentFilter {
  std::vector<std::string> hiddenLayers, hiddenFixtureTypes;
  std::vector<std::string> classes, groups, positions, legacyPositions, categories;
  bool operator==(const LayoutContentFilter &) const = default;
  bool Hides(const std::string &category) const {
    return std::ranges::find(categories, category) != categories.end();
  }
};
using Layout2DViewLayers = LayoutContentFilter;

enum class LegendSource { Project, Viewport, Custom, Unknown };
struct LegendOptions {
  LegendSource source = LegendSource::Project;
  LayoutElementRef viewport{LayoutElementKind::View2D, 0};
  bool ambiguous = false;
  LayoutContentFilter filter;
  bool quantity = true, manufacturer = false, mode = false, total = false;
  double textSize = 0, rowHeight = 0;
  std::string unknownSource;
  bool operator==(const LegendOptions &) const = default;
};
} // namespace layouts
