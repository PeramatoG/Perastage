// This file is part of Perastage. License: GPL-3.0-or-later.
#include "viewer3dpanel.h"
#include "mainwindow.h"
#include "../viewer_common/dimension_overlay.h"

#ifdef __APPLE__
#include <OpenGL/glu.h>
#else
#include <GL/glu.h>
#endif

void Viewer3DPanel::DrawDimensions3D(int width, int height) {
  const auto &config = ConfigManager::Get();
  m_dimensionHits.clear();
  if (config.GetValue(dimensions::kShowIn3DKey) == "0") return;
  const auto &document = viewer_common::DimensionSnapshot(config);
  if (document.records.empty()) return;
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto items = viewer_common::VisibleDimensionPlans(config,
      viewer_common::DimensionPlans(document, std::nullopt, 100, units));

  GLdouble model[16], projection[16];
  GLint viewport[4];
  glGetDoublev(GL_MODELVIEW_MATRIX, model);
  glGetDoublev(GL_PROJECTION_MATRIX, projection);
  glGetIntegerv(GL_VIEWPORT, viewport);
  const auto project = [&](const dimensions::LinearDimension &d, dimensions::Point p)
      -> std::optional<dimensions::Point> {
    const auto axis = dimensions::Axes(d.plane).normal;
    const auto world = dimensions::AtDepth(p, d.plane, (d.first[axis] + d.second[axis]) / 2);
    GLdouble x, y, z;
    if (gluProject(world[0], world[1], world[2], model, projection, viewport, &x, &y, &z) != GL_TRUE ||
        !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || z < 0 || z > 1)
      return {};
    return dimensions::Point{x, height - y};
  };
  const auto dpi = std::max(1.0, GetContentScaleFactor());
  const auto selected = config.GetSelectedDimensions();
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, items, width, height, dpi, project, selected);
  const auto *main = MainWindow::Instance();
  if (!main || !main->CanSelectDimensions()) return;
  m_dimensionHitEpoch = config.GetSceneEpoch();
  m_dimensionHitRevision = document.generation;
  for (const auto &item : items) {
    auto &hit = m_dimensionHits.emplace_back();
    hit.id = item.dimension.id;
    for (const auto &line : item.plan.segments) {
      const auto a = project(item.dimension, line.first), b = project(item.dimension, line.second);
      if (a && b) hit.segments[hit.count++] = {(*a)[0], (*a)[1], (*b)[0], (*b)[1]};
    }
    if (const auto p = project(item.dimension, item.plan.textAnchor)) {
      const double x = item.plan.textHalfExtent[0] * 100 * dpi;
      const double y = item.plan.textHalfExtent[1] * 100 * dpi;
      hit.textBounds = std::array{(*p)[0] - x, (*p)[1] - y, (*p)[0] + x, (*p)[1] + y};
    }
  }
}

bool Viewer3DPanel::SelectDimension3D(const wxPoint &pixel, bool additive) {
  auto *main = MainWindow::Instance();
  auto &config = ConfigManager::Get();
  if (!main || !main->CanSelectDimensions() || config.GetValue(dimensions::kShowIn3DKey) == "0" ||
      m_dimensionHitEpoch != config.GetSceneEpoch()) return false;
  const auto &document = viewer_common::DimensionSnapshot(config);
  if (m_dimensionHitRevision != document.generation) return false;
  const auto hidden = config.GetHiddenLayers();
  for (auto hit = m_dimensionHits.rbegin(); hit != m_dimensionHits.rend(); ++hit) {
    const auto matches = [&](const auto &p) {
      const double dx = p[2] - p[0], dy = p[3] - p[1];
      const double distance = dx * dx + dy * dy;
      const double u = distance > 0 ? std::clamp(((pixel.x - p[0]) * dx + (pixel.y - p[1]) * dy) / distance, 0.0, 1.0) : 0;
      return std::hypot(pixel.x - p[0] - u * dx, pixel.y - p[1] - u * dy) <= 5 * GetContentScaleFactor();
    };
    const auto &rect = hit->textBounds;
    if (!(rect && pixel.x >= (*rect)[0] && pixel.y >= (*rect)[1] && pixel.x <= (*rect)[2] && pixel.y <= (*rect)[3]) &&
        std::ranges::none_of(std::span(hit->segments).first(hit->count), matches)) continue;
    const auto d = std::ranges::find(document.records, hit->id, &dimensions::LinearDimension::id);
    if (d == document.records.end() || dimensions::LayerHidden(config.GetScene(), *d, hidden)) continue;
    auto ids = additive ? config.GetSelectedDimensions() : std::vector<std::string>{};
    if (!std::erase(ids, hit->id)) ids.push_back(hit->id);
    const bool preserveScene = additive && main->CrossTableActionsEnabled();
    if (!preserveScene && !ids.empty() && !config.GetOrderedSelection().empty())
      main->RefreshAfterToolSelectionUpdate({});
    config.SetSelectedDimensions(std::move(ids), preserveScene);
    return true;
  }
  return false;
}
