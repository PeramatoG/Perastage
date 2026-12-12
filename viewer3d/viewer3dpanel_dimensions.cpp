// This file is part of Perastage. License: GPL-3.0-or-later.
#include "viewer3dpanel.h"
#include "../viewer_common/dimension_overlay.h"

#ifdef __APPLE__
#include <OpenGL/glu.h>
#else
#include <GL/glu.h>
#endif

void Viewer3DPanel::DrawDimensions3D(int width, int height) {
  const auto &config = ConfigManager::Get();
  const auto &document = viewer_common::DimensionSnapshot(config);
  if (document.records.empty()) return;
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto &items = viewer_common::DimensionPlans(document, std::nullopt, 100, units);

  GLdouble model[16], projection[16];
  GLint viewport[4];
  glGetDoublev(GL_MODELVIEW_MATRIX, model);
  glGetDoublev(GL_PROJECTION_MATRIX, projection);
  glGetIntegerv(GL_VIEWPORT, viewport);
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, items, width, height,
      std::max(1.0, GetContentScaleFactor()),
      [&](const dimensions::LinearDimension &d, dimensions::Point p) -> std::optional<dimensions::Point> {
        const auto axis = dimensions::Axes(d.plane).normal;
        const auto world = dimensions::AtDepth(p, d.plane, (d.first[axis] + d.second[axis]) / 2);
        GLdouble x, y, z;
        if (gluProject(world[0], world[1], world[2], model, projection, viewport, &x, &y, &z) != GL_TRUE ||
            !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || z < 0 || z > 1)
          return {};
        return dimensions::Point{x, height - y};
      });
}
