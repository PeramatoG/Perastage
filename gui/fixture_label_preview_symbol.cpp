#include "fixture_label_preview.h"
#include "symbols/svg_symbol_presentation.h"
#include "legend_composition_adapter.h"
#include <nanovg.h>

void FixtureLabelPreview::DrawSymbol(double scale) {
  const auto ink = darkBackground_ ? nvgRGB(235, 235, 235) : nvgRGB(0, 0, 0);
  nvgStrokeColor(vg_, ink);
  nvgStrokeWidth(vg_, 1);
  const auto contour = [&](const auto &points) {
    if (points.empty()) return;
    bool first = true;
    for (const auto &v : points) {
      const auto point = SymbolPoint(v);
      const auto p = previewTransform_.ToScreen(point.x, point.y);
      if (first) {
        nvgMoveTo(vg_, p.x, p.y);
        first = false;
      } else nvgLineTo(vg_, p.x, p.y);
    }
  };
  if (symbol_) {
    symbols::VisitSvgPresentation(*symbol_, [&](const auto &polygon) {
      nvgBeginPath(vg_);
      contour(polygon.points);
      nvgClosePath(vg_);
      for (const auto &hole : polygon.holes) {
        contour(hole);
        nvgClosePath(vg_);
        nvgPathWinding(vg_, NVG_HOLE);
      }
      nvgFillColor(vg_, nvgRGB(160, 160, 160));
      nvgFill(vg_);
    }, [](const auto &) {});
    // Paper contours keep a constant weight independently of model zoom.
    nvgStrokeWidth(vg_, viewer2d::kLegendSvgContourWidthPt * FromDIP(96) / 72.0);
    viewer2d::VisitLegendSvgContours(*symbol_, [&](const auto &points, bool closed) {
      nvgBeginPath(vg_);
      contour(points);
      if (closed) nvgClosePath(vg_);
      nvgStroke(vg_);
    });
  } else {
    const auto a = previewTransform_.ToScreen(bounds_.minX, bounds_.maxY);
    nvgBeginPath(vg_);
    nvgRect(vg_, a.x, a.y, (bounds_.maxX - bounds_.minX) * scale, (bounds_.maxY - bounds_.minY) * scale);
    nvgStroke(vg_);
  }
}
