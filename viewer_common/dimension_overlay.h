// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "dimension_snapshot.h"
#include "dimension_project.h"
#include <span>

#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

namespace viewer_common {

struct DimensionOverlayItem {
  dimensions::LinearDimension dimension;
  dimensions::Plan plan;
};

template <typename Label, typename Controller, typename Projection>
void DrawDimensionOverlay(Controller &controller,
                          const std::vector<DimensionOverlayItem> &items,
                          int width, int height, double pointPixels,
                          Projection project,
                          std::span<const std::string> selected = {}, bool handles = false) {
  if (items.empty()) return;
  struct Stroke {
    std::array<dimensions::Segment, 7> lines;
    std::size_t count = 0;
  };
  std::vector<Stroke> strokes;
  strokes.reserve(items.size());
  std::vector<Label> labels;
  labels.reserve(items.size());
  for (const auto &item : items) {
    const auto &d = item.dimension;
    const auto &plan = item.plan;
    auto &stroke = strokes.emplace_back();
    for (const auto &line : plan.segments) {
      const auto a = project(d, line.first), b = project(d, line.second);
      if (!a || !b || std::max((*a)[0], (*b)[0]) < 0 ||
          std::min((*a)[0], (*b)[0]) > width || std::max((*a)[1], (*b)[1]) < 0 ||
          std::min((*a)[1], (*b)[1]) > height) continue;
      stroke.lines[stroke.count++] = {{(*a)[0], (*a)[1]}, {(*b)[0], (*b)[1]}};

    }
    const auto anchor = project(d, plan.textAnchor);
    const double extent = d.textSize * pointPixels * plan.text.size();
    if (anchor && (*anchor)[0] >= -extent && (*anchor)[0] <= width + extent &&
        (*anchor)[1] >= -extent && (*anchor)[1] <= height + extent) {
      labels.push_back({static_cast<float>((*anchor)[0]), static_cast<float>((*anchor)[1]),
          plan.text, true, true, static_cast<float>(d.textSize * pointPixels), true,
          d.textColor[0] / 255.0f, d.textColor[1] / 255.0f, d.textColor[2] / 255.0f, 0.0f, d.font});
    }
  }
  glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_TEXTURE_2D);
  glMatrixMode(GL_PROJECTION);
  glPushMatrix();
  glLoadIdentity();
  glOrtho(0, width, height, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix();
  glLoadIdentity();
  for (std::size_t index = 0; index < strokes.size(); ++index) {
    const auto &stroke = strokes[index];
    if (!stroke.count) continue;
    glLineWidth(static_cast<float>(std::max(1.0, items[index].dimension.lineWidth * pointPixels)));
    const auto &d = items[index].dimension;
    const bool highlight = std::ranges::find(selected, d.id) != selected.end();
    if (highlight) glColor3ub(0, 130, 245);
    else glColor3ubv(d.lineColor.data());
    glBegin(GL_LINES);
    for (const auto &line : std::span(stroke.lines).first(stroke.count)) {
      glVertex2dv(line.first.data());
      glVertex2dv(line.second.data());
    }
    glEnd();
    if (highlight && handles) {
      const auto measured = dimensions::Measure(d);
      if (!measured) continue;
      const double radius = 3.5 * pointPixels;
      glBegin(GL_QUADS);
      for (const auto &handle : dimensions::Handles(*measured)) {
        if (const auto point = project(d, handle)) {
          const auto [x, y] = *point;
          glVertex2d(x - radius, y - radius);
          glVertex2d(x + radius, y - radius);
          glVertex2d(x + radius, y + radius);
          glVertex2d(x - radius, y + radius);
        }
      }
      glEnd();
    }
  }
  glPopMatrix();
  glMatrixMode(GL_PROJECTION);
  glPopMatrix();
  glMatrixMode(GL_MODELVIEW);
  glPopAttrib();
  controller.DrawOverlayTextLabels(labels, false, false);
}

inline void AppendDimensionOverlay(std::vector<DimensionOverlayItem> &items,
                                   const dimensions::LinearDimension &d,
                                   double unitsPerMetre,
                                   Units::DistanceUnitSystem units) {
  if (const auto measurement = dimensions::Measure(d)) {
    items.push_back({d, dimensions::Compose(d, *measurement, unitsPerMetre,
        dimensions::Format(measurement->metres, d.units, d.precision, units))});
  }
}

inline const std::vector<DimensionOverlayItem> &DimensionPlans(
    const dimensions::Document &document, std::optional<dimensions::Plane> plane,
    double unitsPerMetre, Units::DistanceUnitSystem units) {
  struct Cache {
    std::size_t generation = 0;
    double scale = 0;
    Units::DistanceUnitSystem units{};
    std::vector<DimensionOverlayItem> items;
  };
  static thread_local std::array<Cache, 4> caches;
  auto &cache = caches[plane ? static_cast<int>(*plane) : 3];
  if (cache.generation != document.generation || cache.scale != unitsPerMetre || cache.units != units) {
    cache.generation = document.generation;
    cache.scale = unitsPerMetre;
    cache.units = units;
    cache.items.clear();
    for (const auto &d : document.records)
      if (d.visible && (!plane || d.plane == *plane))
        AppendDimensionOverlay(cache.items, d, unitsPerMetre, units);
  }
  return cache.items;
}

inline std::vector<DimensionOverlayItem> VisibleDimensionPlans(
    const ConfigManager &config, const std::vector<DimensionOverlayItem> &plans,
    const std::string &excluded = {}) {
  const auto hidden = config.GetHiddenLayers();
  std::vector<DimensionOverlayItem> visible;
  visible.reserve(plans.size());
  for (const auto &item : plans)
    if (item.dimension.id != excluded && !dimensions::LayerHidden(config.GetScene(), item.dimension, hidden))
      visible.push_back(item);
  return visible;
}

} // namespace viewer_common
