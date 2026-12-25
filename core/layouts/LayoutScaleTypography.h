// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "LayoutScaleComposition.h"
#include "typography/composition.h"

namespace layouts {
struct ShapedScaleText {
  double x, baseline;
  typography::Composition run;
  bool vertical = false;
};

struct ShapedScaleAnnotation {
  ViewportFramePoints frame;
  std::vector<ScaleRectangle> rectangles;
  std::vector<ShapedScaleText> texts;
};

inline ShapedScaleAnnotation ShapeScaleAnnotation(const LayoutScaleAnnotation &item,
    ScaleMapping mapping, Units::DistanceUnitSystem units,
    const typography::FontCatalog &fonts,
    typography::FontUsage usage = typography::FontUsage::Local) {
  auto plan = ComposeScaleAnnotation(item, mapping, units);
  ShapedScaleAnnotation result{{item.x, item.y, 0, 0}, std::move(plan.rectangles), {}};
  double left = 0, top = 0, right = 0, bottom = 0;
  if (mapping.status != ScaleStatus::Resolved)
    plan.texts.push_back({0, item.fontSize, false, "N/A"});
  for (const auto &text : plan.texts) {
    auto run = typography::Compose(text.value,
        {.size = item.fontSize, .unit = typography::TextUnit::PaperPoints, .alignment = 0},
        fonts, item.font, false, usage);
    const double width = run.lines.empty() ? 0 : run.lines.front().width;
    const double x = text.x - (text.centered ? width / 2 : 0);
    const double baseline = text.baseline + (text.alignEnd ? width : 0);
    const auto include = [&](double l, double t, double r, double b) {
      if (text.vertical) {
        left = std::min(left, x + t);
        right = std::max(right, x + b);
        top = std::min(top, baseline - r);
        bottom = std::max(bottom, baseline - l);
      } else {
        left = std::min(left, x + l);
        right = std::max(right, x + r);
        top = std::min(top, baseline + t);
        bottom = std::max(bottom, baseline + b);
      }
    };
    include(run.bounds.left, -run.bounds.top, run.bounds.right, -run.bounds.bottom);
    for (const auto &glyph : run.glyphs) {
      const double gx = glyph.x + glyph.offsetX;
      const double gy = -glyph.baseline - glyph.offsetY;
      include(gx + glyph.ink.left, gy - glyph.ink.top,
              gx + glyph.ink.right, gy - glyph.ink.bottom);
    }
    result.texts.push_back({x, baseline, std::move(run), text.vertical});
  }
  for (const auto &rect : result.rectangles) {
    left = std::min(left, rect.x);
    top = std::min(top, rect.y);
    right = std::max(right, rect.x + rect.width);
    bottom = std::max(bottom, rect.y + rect.height);
  }
  const bool labelOutline = item.presentation == ScalePresentation::Label &&
                            item.appearance.outline.value_or(false);
  const double stroke = labelOutline
      ? item.appearance.outlineWidthPt.value_or(kDefaultOutlineWidthPt) : 0;
  const double inset = item.fontSize / 8.0 + stroke;
  const double dx = inset - left, dy = inset - top;
  result.frame.width = right - left + 2 * inset;
  result.frame.height = bottom - top + 2 * inset;
  for (auto &text : result.texts) {
    text.x += dx;
    text.baseline += dy;
  }
  for (auto &rect : result.rectangles) {
    rect.x += dx;
    rect.y += dy;
  }
  const auto width = result.frame.width, height = result.frame.height;
  if (item.appearance.solidBackground.value_or(false))
    result.rectangles.insert(result.rectangles.begin(),
        {0, 0, width, height, item.appearance.backgroundColor.value_or(kLayoutWhite)});
  if (labelOutline) {
    const auto color = item.appearance.outlineColor.value_or(kLayoutBlack);
    result.rectangles.insert(result.rectangles.end(), {{0, 0, width, stroke, color},
        {0, height - stroke, width, stroke, color}, {0, 0, stroke, height, color},
        {width - stroke, 0, stroke, height, color}});
  }
  return result;
}
} // namespace layouts
