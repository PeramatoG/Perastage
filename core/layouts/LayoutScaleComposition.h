// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutCollection.h"
#include "OrthographicViewportMapping.h"

#include <iomanip>
#include <locale>
#include <sstream>

namespace layouts {
enum class ScaleStatus { Resolved, MissingViewport, AmbiguousViewport, InvalidScale };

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
         item.distanceMeters <= 10000000 &&
         (!item.paperLengthPt || (std::isfinite(*item.paperLengthPt) &&
                                  *item.paperLengthPt > 0 && *item.paperLengthPt <= 190000)) &&
         item.subdivisions >= 1 && item.subdivisions <= 20 &&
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

  double RepresentedMeters() const {
    return pointsPerMeter > 0 ? length / pointsPerMeter : 0;
  }
};

inline ScaleMapping ResolveScaleViewport(const Layout2DViewDefinition &view) {
  try {
    ValidateViewport(view);
    const auto frame = ResolveViewportFrame(view);
    ValidateViewportFrame(frame);
    if (view.camera.view < 0 || view.camera.view > 3)
      return {ScaleStatus::InvalidScale};
    if (view.scaleMode == ViewportScaleMode::Free) {
      if (!std::isfinite(view.camera.zoom) || view.camera.zoom <= 0)
        return {ScaleStatus::InvalidScale};
      const auto width = ResolveFreeCameraDimension(view.camera.viewportWidth, frame.width);
      const auto height = ResolveFreeCameraDimension(view.camera.viewportHeight, frame.height);
      const double scale = FitOrthographicViewport(
          OrthographicWorldSpan(width, view.camera.zoom),
          OrthographicWorldSpan(height, view.camera.zoom), frame.width, frame.height);
      if (!std::isfinite(scale) || scale <= 0) return {ScaleStatus::InvalidScale};
      return {ScaleStatus::Resolved, (1000.0 * print::kPointsPerMillimeter) / scale, 0, scale};
    }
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
  if (mapping.status != ScaleStatus::Resolved) return mapping;
  mapping.length = item.paperLengthPt.value_or(mapping.pointsPerMeter * item.distanceMeters);
  if (HasScaleBar(item) && (!std::isfinite(mapping.length) || mapping.length > 190000)) return {ScaleStatus::InvalidScale};
  return mapping;
}

// Older documents store the represented distance. Capture their existing
// paper length before changing the source mapping for the first time.
inline void AnchorScaleBarToPaper(const LayoutDefinition &page, LayoutScaleAnnotation &item) {
  if (!HasScaleBar(item) || item.paperLengthPt) return;
  const auto mapping = ResolveScaleAnnotation(page, item);
  if (mapping.status == ScaleStatus::Resolved)
    item.paperLengthPt = mapping.length;
}

inline void PreserveLegacyScaleBarLengths(LayoutDefinition &page, int sourceId,
                                          const Layout2DViewDefinition &before,
                                          const Layout2DViewDefinition &after) {
  const auto oldScale = ResolveScaleViewport(before);
  const auto newScale = ResolveScaleViewport(after);
  if (oldScale.status == ScaleStatus::Resolved && oldScale.pointsPerMeter != newScale.pointsPerMeter)
    for (auto &item : page.scaleAnnotations)
      if (item.source.id == sourceId)
        AnchorScaleBarToPaper(page, item);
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
  return result == "-0" ? "0" : result;
}

// The selection frame is derived, including a generous area for tick labels.
// Round display text to two decimal places. Geometry always uses the full mapping.
inline std::string FormatScaleDenominator(double value) {
  return value >= 0.01 ? ScaleNumber(value, 2) : ScaleNumber(value);
}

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
  if (resolved && HasScaleBar(item) && item.verticalBar)
    return {item.x, item.y, std::max(labelWidth, item.barHeight + 16 * size),
        mapping.length + size * (item.presentation == ScalePresentation::Both ? 3.2 : 1.6)};
  const double height = !resolved || !HasScaleBar(item) ? size * 1.6 :
      item.barHeight + size * ((item.presentation == ScalePresentation::Both ? 1.6 : 0) +
          1.6);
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
  bool alignEnd = false;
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
  if (item.presentation != ScalePresentation::Bar)
    out.texts.push_back({0, size, false,
        item.prefix + (item.prefix.empty() ? "" : " ") + "1:" + FormatScaleDenominator(mapping.denominator)});
  if (!HasScaleBar(item)) return out;

  const double labelOffset = item.presentation == ScalePresentation::Both ? size * 1.6 : 0;
  const double y = labelOffset + (item.labelsAbove ? size * (item.verticalLabels ? 16 : 1.6) : 0);
  const double x = 0;
  const double height = item.barHeight;
  // Use an even number of segments to retain a central zero tick.
  const int divisions = item.subdivisions + (item.twoSided ? item.subdivisions % 2 : 0);
  const double step = mapping.length / divisions;
  const bool outline = item.appearance.outline.value_or(true);
  const auto stroke = std::min({item.appearance.outlineWidthPt.value_or(kDefaultOutlineWidthPt), height / 2, step / 2});
  const auto border = item.appearance.outlineColor.value_or(kLayoutBlack);
  const auto units = ScaleDisplayUnits(item.units, projectUnits);
  const double distance = mapping.RepresentedMeters() / ScaleMetersPerUnit(units);
  for (int index = 0; index <= divisions; ++index) {
    const bool last = index == divisions;
    const double position = x + (last ? mapping.length : step * index);
    auto label = ScaleNumber(distance * (double(index) / divisions - (item.twoSided ? 0.5 : 0.0)), 2);
    if (last) label += " " + Units::DistanceUnitSuffix(units);
    if (item.verticalBar) {
      const double labelX = item.labelsAbove ? -size * 0.35 : height + size * 0.35;
      out.texts.push_back({labelX, labelOffset + mapping.length - position + size * 0.35,
          false, std::move(label), item.labelsAbove});
    } else {
      const double baseline = item.labelsAbove ? y - size * 0.35 : y + height + size * 1.15;
      out.texts.push_back({position, baseline, !last, std::move(label)});
    }
    if (!last)
      out.rectangles.push_back({position, y, step, height, index % 2 == 0 ? item.dark : item.light});
  }
  if (outline) {
    out.rectangles.push_back({x, y, mapping.length, stroke, border});
    out.rectangles.push_back({x, y + height - stroke, mapping.length, stroke, border});
    for (int index = 0; index <= divisions; ++index) {
      const auto offset = std::clamp(step * index - stroke / 2, 0.0, mapping.length - stroke);
      out.rectangles.push_back({x + offset, y, stroke, height, border});
    }
  }
  if (item.verticalBar) {
    // Rotate the bar geometry while keeping tick text horizontal.
    for (auto &rect : out.rectangles) {
      rect = {rect.y, labelOffset + mapping.length - rect.x - rect.width,
              rect.height, rect.width, rect.color};
    }
    if (item.presentation == ScalePresentation::Both) {
      // Keep the denominator above the tick labels.
      const double gap = size * 0.6;
      for (auto &rect : out.rectangles) rect.y += gap;
      for (size_t i = 1; i < out.texts.size(); ++i) out.texts[i].baseline += gap;
    }
  }
  return out;
}
} // namespace layouts
