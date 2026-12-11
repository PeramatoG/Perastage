// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutCollection.h"

#include <iomanip>
#include <locale>
#include <sstream>

namespace layouts {
enum class ScaleStatus { Resolved, MissingViewport, AmbiguousViewport, VariableViewport, InvalidScale };

inline bool HasScaleBar(const LayoutScaleAnnotation &item) {
  return item.presentation != ScalePresentation::Label;
}

inline bool ValidScaleAnnotation(const LayoutScaleAnnotation &item) {
  return item.source.kind == LayoutElementKind::View2D &&
         item.presentation >= ScalePresentation::Label && item.presentation <= ScalePresentation::Both &&
         item.units >= ScaleUnits::Project && item.units <= ScaleUnits::Imperial &&
         std::isfinite(item.x) && std::isfinite(item.y) &&
         std::abs(item.x) <= 200000 && std::abs(item.y) <= 200000 &&
         std::isfinite(item.distanceMeters) && item.distanceMeters >= 0.0001 &&
         item.distanceMeters <= 10000000 && item.subdivisions >= 1 && item.subdivisions <= 20 &&
         std::isfinite(item.fontSize) && item.fontSize >= 6 && item.fontSize <= 72 &&
         std::isfinite(item.barHeight) && item.barHeight >= 1 && item.barHeight <= 100 &&
         (!item.appearance.outlineWidthPt || IsLayoutOutlineWidth(*item.appearance.outlineWidthPt)) &&
         item.prefix.size() <= 256 && item.prefix.find_first_of("\r\n") == std::string::npos;
}

struct ScaleMapping {
  ScaleStatus status = ScaleStatus::MissingViewport;
  double denominator = 0;
  double length = 0;
  double pointsPerMeter = 0;
};

inline ScaleMapping ResolveScaleViewport(const Layout2DViewDefinition &view) {
  if (view.scaleMode == ViewportScaleMode::Free) return {ScaleStatus::VariableViewport};
  try {
    ValidateViewport(view);
    const auto frame = ResolveViewportFrame(view);
    const auto mapping = ResolvePhysicalViewport(*view.physicalScale, frame.width,
                                                frame.height, view.camera.view);
    return {ScaleStatus::Resolved, view.physicalScale->denominator, 0, mapping.pointsPerMeter};
  } catch (const std::invalid_argument &) {
    return {ScaleStatus::InvalidScale};
  }
}

inline ScaleMapping ResolveScaleAnnotation(const LayoutDefinition &page,
                                          const LayoutScaleAnnotation &item) {
  if (!ValidScaleAnnotation(item)) return {ScaleStatus::InvalidScale};
  if (item.ambiguousSource) return {ScaleStatus::AmbiguousViewport};
  if (item.source.id <= 0) return {};
  const auto view = std::ranges::find(page.view2dViews, item.source.id, &Layout2DViewDefinition::id);
  if (view == page.view2dViews.end()) return {};
  auto mapping = ResolveScaleViewport(*view);
  mapping.length = mapping.pointsPerMeter * item.distanceMeters;
  if (HasScaleBar(item) && mapping.length > 190000) return {ScaleStatus::InvalidScale};
  return mapping;
}

inline Units::DistanceUnitSystem ScaleDisplayUnits(ScaleUnits units,
                                                  Units::DistanceUnitSystem project) {
  if (units == ScaleUnits::Project) return project;
  return units == ScaleUnits::Imperial ? Units::DistanceUnitSystem::Imperial
                                       : Units::DistanceUnitSystem::Metric;
}

inline double ScaleMetersPerUnit(Units::DistanceUnitSystem units) {
  return units == Units::DistanceUnitSystem::Imperial ? Units::kMillimetersPerFoot / 1000.0 : 1.0;
}

inline double DefaultScaleDistance(double availablePoints, double pointsPerMeter,
                                   Units::DistanceUnitSystem units) {
  const double factor = ScaleMetersPerUnit(units);
  const double maxUnits = availablePoints / pointsPerMeter / factor;
  if (!std::isfinite(maxUnits) || maxUnits <= 0) return 1;
  const double magnitude = std::pow(10.0, std::floor(std::log10(maxUnits)));
  const double normalized = maxUnits / magnitude;
  return std::clamp(magnitude * (normalized >= 5 ? 5 : normalized >= 2 ? 2 : 1) * factor,
                    0.0001, 10000000.0);
}

inline std::string ScaleNumber(double number, int decimals = 9) {
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << std::fixed << std::setprecision(decimals) << number;
  auto result = stream.str();
  if (result.find('.') != std::string::npos) {
    result.erase(result.find_last_not_of('0') + 1);
    if (result.back() == '.') result.pop_back();
  }
  return result;
}

// The selection frame is derived, including a generous area for tick labels.
inline ViewportFramePoints ScaleAnnotationFrame(const LayoutScaleAnnotation &item,
                                                ScaleMapping mapping) {
  const auto size = item.fontSize;
  const bool resolved = mapping.status == ScaleStatus::Resolved;
  const auto displayCharacters = std::ranges::count_if(item.prefix, [](unsigned char ch) {
    return (ch & 0xC0) != 0x80;
  });
  const double labelWidth = (displayCharacters + 16) * size;
  const double barWidth = mapping.length + 16 * size;
  const double width = !resolved ? 28 * size :
      item.presentation == ScalePresentation::Bar ? barWidth :
      item.presentation == ScalePresentation::Label ? labelWidth : std::max(labelWidth, barWidth);
  const double height = !resolved || !HasScaleBar(item) ? size * 1.6 :
      item.barHeight + size * (item.presentation == ScalePresentation::Both ? 3.2 : 1.6);
  return {item.x, item.y, width, height};
}

struct ScaleRectangle {
  double x, y, width, height;
  LayoutColor color;
};
struct ScaleText {
  double x, baseline;
  bool centered;
  std::string value;
};
struct ScaleComposition {
  ScaleStatus status;
  ViewportFramePoints frame;
  std::vector<ScaleRectangle> rectangles;
  std::vector<ScaleText> texts;
};

inline ScaleComposition ComposeScaleAnnotation(const LayoutScaleAnnotation &item,
    ScaleMapping mapping, Units::DistanceUnitSystem projectUnits) {
  ScaleComposition out{mapping.status, ScaleAnnotationFrame(item, mapping), {}, {}};
  if (mapping.status != ScaleStatus::Resolved) return out;
  const double size = item.fontSize;
  if (item.appearance.solidBackground.value_or(false))
    out.rectangles.push_back({0, 0, out.frame.width, out.frame.height,
        item.appearance.backgroundColor.value_or(kLayoutWhite)});
  if (item.presentation != ScalePresentation::Bar)
    out.texts.push_back({0, size, false,
        item.prefix + (item.prefix.empty() ? "" : " ") + "1:" + ScaleNumber(mapping.denominator)});
  if (!HasScaleBar(item)) {
    if (item.appearance.outline.value_or(false)) {
      const auto color = item.appearance.outlineColor.value_or(kLayoutBlack);
      const auto stroke = std::min(item.appearance.outlineWidthPt.value_or(kDefaultOutlineWidthPt), out.frame.height / 2);
      out.rectangles.insert(out.rectangles.end(), {{0, 0, out.frame.width, stroke, color},
          {0, out.frame.height - stroke, out.frame.width, stroke, color},
          {0, 0, stroke, out.frame.height, color},
          {out.frame.width - stroke, 0, stroke, out.frame.height, color}});
      out.texts.front().x += stroke + 1;
    }
    return out;
  }

  const double y = item.presentation == ScalePresentation::Both ? size * 1.6 : 0;
  const double x = size * 0.75;
  const double height = item.barHeight;
  const double step = mapping.length / item.subdivisions;
  const bool outline = item.appearance.outline.value_or(true);
  const auto stroke = std::min({item.appearance.outlineWidthPt.value_or(kDefaultOutlineWidthPt), height / 2, step / 2});
  const auto border = item.appearance.outlineColor.value_or(kLayoutBlack);
  const auto units = ScaleDisplayUnits(item.units, projectUnits);
  const double distance = item.distanceMeters / ScaleMetersPerUnit(units);
  const int decimals = std::clamp(static_cast<int>(std::ceil(-std::log10(distance / item.subdivisions))) + 2, 0, 9);
  for (int index = 0; index <= item.subdivisions; ++index) {
    const bool last = index == item.subdivisions;
    const double position = x + (last ? mapping.length : step * index);
    auto label = ScaleNumber(distance * index / item.subdivisions, decimals);
    if (last) label += " " + Units::DistanceUnitSuffix(units);
    out.texts.push_back({position, y + height + size * 1.15, !last, std::move(label)});
    if (!last)
      out.rectangles.push_back({position, y, step, height, index % 2 == 0 ? item.dark : item.light});
  }
  if (outline) {
    out.rectangles.push_back({x, y, mapping.length, stroke, border});
    out.rectangles.push_back({x, y + height - stroke, mapping.length, stroke, border});
    for (int index = 0; index <= item.subdivisions; ++index) {
      const auto offset = std::clamp(step * index - stroke / 2, 0.0, mapping.length - stroke);
      out.rectangles.push_back({x + offset, y, stroke, height, border});
    }
  }
  return out;
}
} // namespace layouts
