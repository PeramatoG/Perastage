#pragma once
#include "fixture_label_composition.h"
#include <algorithm>
#include <cmath>

namespace label_preview {
struct Point { double x = 0, y = 0; };
struct Transform {
  double centerX = 0, centerY = 0, scale = 1; // Logical pixels per scene metre.
  Point ToScreen(double x, double y) const { return {centerX+x*scale,centerY-y*scale}; }
  void ZoomAt(Point p, double steps) {
    if (scale <= 0) return;
    const double next = std::clamp(scale * std::pow(1.2, steps), std::min(scale, 0.1),
                                   std::max(scale, 100000.));
    centerX = p.x + (centerX-p.x)*next/scale;
    centerY = p.y + (centerY-p.y)*next/scale;
    scale = next;
  }
  void Pan(double x, double y) { centerX += x; centerY += y; }
  bool Hit(const viewer2d::LabelBounds &bounds, Point p) const {
    if (scale <= 0) return false;
    const double x = (p.x-centerX)/scale, y = (centerY-p.y)/scale;
    return x >= bounds.minX && x <= bounds.maxX && y >= bounds.minY && y <= bounds.maxY;
  }
};
inline void Include(viewer2d::LabelBounds &area, const viewer2d::LabelBounds &b) {
  area = {std::min(area.minX, b.minX), std::min(area.minY, b.minY),
          std::max(area.maxX, b.maxX), std::max(area.maxY, b.maxY)};
}
inline Transform Fit(viewer2d::LabelBounds area, const viewer2d::FixtureLabelComposition &layout,
                     double width, double height, double margin, double ratio = 1) {
  double halo = 0;
  for (const auto &field : layout.fields) if (field) {
    Include(area, field->bounds);
    Include(area, field->inkBounds);
    const double radius = typography::ScreenOutlineStrokeWidth(
        layout.text[field->first].style.outlineWidth, ratio)/2;
    halo = std::max(halo, radius*(std::abs(field->rotation.c)+std::abs(field->rotation.s)));
  }
  margin += halo;
  const double scale = std::min(std::max(1.,width-2*margin)/std::max(.01,area.maxX-area.minX),
                                std::max(1.,height-2*margin)/std::max(.01,area.maxY-area.minY));
  return {(width-(area.minX+area.maxX)*scale)/2,
          (height+(area.minY+area.maxY)*scale)/2, scale};
}
enum class DragPhase { Begin, Move, End, Cancel };
class Drag {
public:
  void Begin(Point pointer, const viewer2d::LabelFieldStyle &style, double scale) {
    start_ = pointer; style_ = style; scale_ = scale; active_ = scale > 0; moved_ = false;
  }
  std::optional<viewer2d::LabelFieldStyle> Move(Point pointer) {
    if (!active_) return std::nullopt;
    const double dx = pointer.x-start_.x, dy = pointer.y-start_.y;
    if (!moved_ && std::hypot(dx,dy) < 2) return std::nullopt;
    auto result = style_;
    result.x = std::clamp(style_.x + dx/scale_, -100.0, 100.0);
    result.y = std::clamp(style_.y - dy/scale_, -100.0, 100.0);
    moved_ = result.x != style_.x || result.y != style_.y;
    return result;
  }
  bool Active() const { return active_; }
  bool Changed() const { return moved_; }
  void Finish() { active_ = false; moved_ = false; }
private:
  Point start_;
  viewer2d::LabelFieldStyle style_;
  double scale_ = 1;
  bool active_ = false, moved_ = false;
};
} // namespace label_preview
