// This file is part of Perastage. License: GPL-3.0-or-later.
#include "creation_layer.h"
#include "layouts/LayoutVisibility.h"
#include "viewer2dpanel.h"

#include "configmanager.h"
#include "mainwindow.h"
#include "ui_render_size.h"
#include "layout_view_projection.h"
#include "uuidutils.h"
#include "viewer2d_coordinate_math.h"
#include "../viewer_common/dimension_overlay.h"

#include "dimension_project.h"
#include <ranges>
#include <wx/utils.h>

namespace {

using dimensions::Kind;
using dimensions::LinearDimension;
using dimensions::Point;
using dimensions::Stage;

double ScreenDistance(Point point, dimensions::Segment line) {
  const double dx = line.second[0] - line.first[0];
  const double dy = line.second[1] - line.first[1];
  const double norm = dx * dx + dy * dy;
  const double x = point[0] - line.first[0], y = point[1] - line.first[1];
  const double t = norm > 0 ? std::clamp((x * dx + y * dy) / norm, 0.0, 1.0) : 0;
  return std::hypot(x - t * dx, y - t * dy);
}

} // namespace

void Viewer2DPanel::SetShowDimensions(bool show) {
  if (m_showDimensions == show) return;
  m_showDimensions = show;
  if (!show) ClearDimensionGesture();
  RequestRepaint();
}

void Viewer2DPanel::ClearDimensionGesture(bool disable) {
  CancelDimensionDrag();
  m_dimensionGesture.Cancel();
  if (disable && m_dimensionKind) {
    m_dimensionKind.reset();
    SetCursor(wxCursor(wxCURSOR_ARROW));
    if (auto *window = MainWindow::Instance())
      window->SyncViewportToolToggleState(m_measureToolState.enabled, m_measureToolState.mode);
  }
  RequestRepaint();
}

void Viewer2DPanel::ActivateDimensionTool(std::optional<Kind> kind, bool convert) {
  const auto plane = viewer_common::DimensionPlane(static_cast<int>(m_view));
  if (!plane || m_placementSession.IsActive() || m_linePointSelectionSession.IsActive()) return;
  if (convert && !m_measureToolState.hasCommittedTarget) return;
  const auto measurement = m_measureToolState;
  if (kind) m_lastDimensionKind = *kind;
  SetMeasureToolEnabled(false);
  SetShowDimensions(true);
  m_dimensionGesture.Cancel();
  m_dimensionKind = convert ? Kind::Aligned : m_lastDimensionKind;
  if (convert) {
    const auto world = [](const std::array<float, 3> &p) -> dimensions::World {
      return {p[0], p[1], p[2]};
    };
    m_dimensionGesture.Begin(Kind::Aligned, *plane, world(measurement.anchorMeasureWorld));
    if (!m_dimensionGesture.SetSecondPoint(world(measurement.committedTargetMeasureWorld)))
      m_dimensionGesture.Cancel();
  }
  m_dimensionEpoch = ConfigManager::Get().GetSceneEpoch();
  SetCursor(wxCursor(wxCURSOR_CROSS));
  SetFocus();
  RequestRepaint();
}

bool Viewer2DPanel::DimensionActive() {
  if (m_dimensionKind && m_dimensionEpoch != ConfigManager::Get().GetSceneEpoch())
    ClearDimensionGesture();
  return m_dimensionKind.has_value() && viewer_common::DimensionPlane(static_cast<int>(m_view)).has_value();
}

bool Viewer2DPanel::HandleDimensionPointer(const wxPoint &position, bool click) {
  if (!DimensionActive()) return false;
  const auto size = ResolveRenderSize(this);
  const auto logical = GetClientSize();
  if (!size.IsValid() || logical.x <= 0 || logical.y <= 0) return true;
  const Point pixel{position.x * static_cast<double>(size.width) / logical.x,
                    position.y * static_cast<double>(size.height) / logical.y};
  const viewer2d::CoordinateTransform camera{size.width, size.height, m_zoom, m_offsetX, m_offsetY, m_view};
  const auto bounds = viewer2d::ResolveLayoutProjectionBounds(camera, std::nullopt);
  if (!bounds) return true;
  auto &config = ConfigManager::Get();
  const auto plane = static_cast<dimensions::Plane>(m_view);
  dimensions::World p = dimensions::AtDepth(
      {std::lerp(bounds->left, bounds->right, pixel[0] / size.width),
       std::lerp(bounds->top, bounds->bottom, pixel[1] / size.height)}, plane, 0);
  const Stage stage = m_dimensionGesture.CurrentStage();
  if (click && stage != Stage::Offset && wxGetKeyState(WXK_CONTROL)) {
    const wxPoint hit(static_cast<int>(std::lround(pixel[0])), static_cast<int>(std::lround(pixel[1])));
    if (const auto snapped = DimensionSnapPoint(hit, size.width, size.height))
      std::copy(snapped->begin(), snapped->end(), p.begin());
  }
  if (stage == Stage::FirstPoint) {
    if (!click) return true;
    m_dimensionGesture.Begin(*m_dimensionKind, plane, p);
  } else if (stage == Stage::SecondPoint && click) {
    m_dimensionGesture.SetSecondPoint(p);
  } else {
    m_dimensionGesture.PreviewAt(p);
    if (click) {
      if (auto confirmed = m_dimensionGesture.Confirm()) {
        const auto expected = config.GetValue(dimensions::kProjectKey);
        auto document = dimensions::Read(expected);
        if (document.supported && document.records.size() < dimensions::kMaxDimensions) {
          confirmed->id = GenerateUuid();
          confirmed->layerUuid = layerdomain::CreationLayer(config);
          if (confirmed->layerUuid.empty()) return true;
          if (!dimensions::Editable(config, *confirmed)) return true;
          confirmed->name = wxString::Format(_("Dimension %zu"), document.records.size() + 1).ToStdString(wxConvUTF8);
          document.records.push_back(*confirmed);
          if (config.CommitDimensionMutation(expected, dimensions::Write(document), "Create dimension")) {
            if (auto *main = MainWindow::Instance(); main && !config.GetOrderedSelection().empty())
              main->RefreshAfterToolSelectionUpdate({});
            config.SetSelectedDimensions({confirmed->id});
          }
        }
      }
    }
  }
  RequestRepaint();
  return true;
}

void Viewer2DPanel::DrawDimensions(int width, int height, bool interactive) {
  const auto plane = viewer_common::DimensionPlane(static_cast<int>(m_view));
  if (!m_showDimensions || m_hideLayoutDimensions || !plane) return;
  const auto &config = ConfigManager::Get();
  const auto &document = viewer_common::DimensionSnapshot(config);
  const bool hasPreview = interactive && DimensionActive() && m_dimensionGesture.CurrentStage() != Stage::FirstPoint;
  if (document.records.empty() && !hasPreview) return;
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto mapping = m_renderOverrides ? m_renderOverrides->physicalViewport : std::nullopt;
  const double ppm = mapping ? std::min(width / mapping->width, height / mapping->height) :
                               viewer2d::kPixelsPerMeter * m_zoom;
  const double pointPixels = m_renderOverrides && m_renderOverrides->dimensionPointPixels ?
      *m_renderOverrides->dimensionPointPixels : std::max(1.0, GetContentScaleFactor());
  if (ppm <= 0 || pointPixels <= 0) return;
  const auto &items = viewer_common::DimensionPlans(
      document, plane, ppm / pointPixels, units);
  std::vector<viewer_common::DimensionOverlayItem> preview;
  if (hasPreview)
    viewer_common::AppendDimensionOverlay(preview, m_dimensionGesture.Draft(), ppm / pointPixels, units);
  const auto project = [&](const LinearDimension &, Point p) -> std::optional<Point> {
        if (mapping)
          return Point{(width - mapping->width * ppm) / 2 + (p[0] - mapping->minX) * ppm,
                       (height - mapping->height * ppm) / 2 + (mapping->minY + mapping->height - p[1]) * ppm};
        return Point{width / 2.0 + p[0] * ppm + m_offsetX * m_zoom,
                     height / 2.0 - p[1] * ppm - m_offsetY * m_zoom};
  };
  const bool dragging = interactive && m_dimensionDrag && m_dimensionDrag->epoch == config.GetSceneEpoch();
  if (dragging) viewer_common::AppendDimensionOverlay(preview, m_dimensionDrag->draft, ppm / pointPixels, units);
  const auto selected = interactive && m_enableSelection ? config.GetSelectedDimensions() : std::vector<std::string>{};
  const auto visible = viewer_common::VisibleDimensionPlans(config, items, dragging ? m_dimensionDrag->original.id : "");
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, visible, width, height, pointPixels, project, selected, true);
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, preview, width, height, pointPixels, project, selected, true);
}

bool Viewer2DPanel::BeginDimensionSelection(wxMouseEvent &event) {
  auto *main = MainWindow::Instance();
  const auto plane = viewer_common::DimensionPlane(static_cast<int>(m_view));
  if (!main || !main->CanSelectDimensions() || !m_showDimensions || !plane ||
      !m_enableSelection || m_measureToolState.enabled || m_placementSession.IsActive() || m_linePointSelectionSession.IsActive())
    return false;
  auto &config = ConfigManager::Get();
  const auto size = ResolveRenderSize(this);
  const auto logical = GetClientSize();
  if (!size.IsValid() || logical.x <= 0 || logical.y <= 0 || m_zoom <= 0) return false;
  const Point pixel{event.GetX() * static_cast<double>(size.width) / logical.x,
                    event.GetY() * static_cast<double>(size.height) / logical.y};
  const double ppm = viewer2d::kPixelsPerMeter * m_zoom;
  const double dpi = std::max(1.0, GetContentScaleFactor());
  const Point origin{size.width / 2.0 + m_offsetX * m_zoom, size.height / 2.0 - m_offsetY * m_zoom};
  const auto project = [&](Point p) -> Point { return {origin[0] + p[0] * ppm, origin[1] - p[1] * ppm}; };
  const auto &document = viewer_common::DimensionSnapshot(config);
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto hidden = config.GetHiddenLayers();
  auto selected = config.GetSelectedDimensions();
  const auto &items = viewer_common::DimensionPlans(document, plane, ppm / dpi, units);
  for (const auto &item : items | std::views::reverse) {
    const auto &d = item.dimension;
    if (dimensions::LayerHidden(config.GetScene(), d, hidden)) continue;
    const auto measured = dimensions::Measure(d);
    const auto handles = dimensions::Handles(*measured);
    const bool alreadySelected = std::ranges::find(selected, d.id) != selected.end();
    auto handle = DimensionHandle::Body;
    bool hit = false;
    if (alreadySelected)
      for (std::size_t index = 0; index < handles.size(); ++index) {
        const auto p = project(handles[index]);
        if (std::hypot(p[0] - pixel[0], p[1] - pixel[1]) <= 7 * dpi) {
          handle = static_cast<DimensionHandle>(index);
          hit = true;
          break;
        }
      }
    const auto &baseline = item.plan.segments.front();
    if (!hit && ScreenDistance(pixel, {project(baseline.first), project(baseline.second)}) <= 5 * dpi)
      handle = DimensionHandle::Offset;
    const auto text = project(item.plan.textAnchor);
    if (!hit && (std::abs(text[0] - pixel[0]) > item.plan.textHalfExtent[0] * ppm ||
                 std::abs(text[1] - pixel[1]) > item.plan.textHalfExtent[1] * ppm) &&
        std::ranges::none_of(item.plan.segments, [&](const auto &line) {
          return ScreenDistance(pixel, {project(line.first), project(line.second)}) <= 5 * dpi;
        })) continue;

    const bool additive = event.ControlDown() || event.ShiftDown();
    if (additive) {
      if (alreadySelected) std::erase(selected, d.id);
      else selected.push_back(d.id);
    } else {
      selected = {d.id};
      if (dimensions::Editable(config, d) && m_mouseCapture.TryAcquire("dimension-drag")) {
        const Point start{(pixel[0] - origin[0]) / ppm, (origin[1] - pixel[1]) / ppm};
        m_dimensionDrag = DimensionDrag{d, d, start, config.GetSceneEpoch(), handle};
      }
    }
    const bool preserveScene = additive && main->CrossTableActionsEnabled();
    if (!preserveScene && !selected.empty() && !config.GetOrderedSelection().empty())
      main->RefreshAfterToolSelectionUpdate({});
    config.SetSelectedDimensions(std::move(selected), preserveScene);
    SetFocus();
    RequestRepaint();
    return true;
  }
  return false;
}

bool Viewer2DPanel::UpdateDimensionDrag(const wxPoint &position, bool finish) {
  if (!m_dimensionDrag) return false;
  auto &config = ConfigManager::Get();
  const auto size = ResolveRenderSize(this);
  const auto logical = GetClientSize();
  auto &drag = *m_dimensionDrag;
  if (drag.epoch != config.GetSceneEpoch() || !dimensions::Editable(config, drag.original) ||
      !size.IsValid() || logical.x <= 0 || logical.y <= 0 || m_zoom <= 0) {
    CancelDimensionDrag();
    return true;
  }
  const Point pixel{position.x * static_cast<double>(size.width) / logical.x,
                    position.y * static_cast<double>(size.height) / logical.y};
  const double ppm = viewer2d::kPixelsPerMeter * m_zoom;
  const Point pointer{(pixel[0] - size.width / 2.0 - m_offsetX * m_zoom) / ppm,
                      (size.height / 2.0 - m_offsetY * m_zoom - pixel[1]) / ppm};
  const Point delta{pointer[0] - drag.start[0], pointer[1] - drag.start[1]};
  const auto world = dimensions::AtDepth(delta, drag.original.plane, 0);
  auto draft = drag.original;
  const auto translate = [&](auto &endpoint) {
    for (std::size_t axis = 0; axis < endpoint.size(); ++axis) endpoint[axis] += world[axis];
  };
  if (drag.handle == DimensionHandle::Offset) {
    const auto measured = dimensions::Measure(draft);
    draft.offset += delta[0] * measured->normal[0] + delta[1] * measured->normal[1];
  } else {
    if (drag.handle != DimensionHandle::Second) translate(draft.first);
    if (drag.handle != DimensionHandle::First) translate(draft.second);
  }
  drag.draft = dimensions::Valid(draft) ? std::move(draft) : drag.original;
  if (finish) {
    auto completed = std::move(drag);
    CancelDimensionDrag();
    if (completed.draft != completed.original) {
      const std::array ids{completed.original.id};
      dimensions::EditProject(config, ids, [&](LinearDimension &record) {
        if (record != completed.original) return false;
        record = std::move(completed.draft);
        return true;
      });
    }
  }
  RequestRepaint();
  return true;
}

void Viewer2DPanel::CancelDimensionDrag() {
  if (!m_dimensionDrag) return;
  m_dimensionDrag.reset();
  m_mouseCapture.Release("dimension-drag");
  RequestRepaint();
}

void Viewer2DPanel::ApplyLayoutContent(const layouts::LayoutContentFilter &filter,
                                       const ConfigManager &config) {
  m_hideLayoutDimensions = filter.Hides("Dimension");
  // The scoped viewer state already owns the live layer and type controls.
  auto extra = filter;
  extra.hiddenLayers.clear();
  extra.hiddenFixtureTypes.clear();
  auto visibility = layouts::ResolveContent(config.GetScene(), extra);
  m_controller.SetSceneVisibilityProvider([visibility] { return visibility; });
}
