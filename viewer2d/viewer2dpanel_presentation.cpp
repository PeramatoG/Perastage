#include "viewer2dpanel.h"

#include <chrono>
#include "configmanager.h"
#include "organization/continuous_placement_scene.h"
#include "selection_movement_settings.h"

// A load-time paint can be consumed while interaction is disabled.
bool Viewer2DPanel::Enable(bool enable) {
  const bool changed = wxGLCanvas::Enable(enable);
  if (enable)
    RequestRepaint();
  return changed;
}

// Queues a coalesced full repaint.
void Viewer2DPanel::RequestRepaint() {
  if (m_fullRepaintQueued)
    return;
  m_repaintQueued = true;
  m_fullRepaintQueued = true;
  TrackRefreshTelemetry();
  Refresh(false);
}

// Queues a dirty-region repaint when no broader repaint is pending.
void Viewer2DPanel::RequestRepaint(const wxRect &dirtyRect) {
  if (!dirtyRect.IsEmpty() && !m_fullRepaintQueued && !m_repaintQueued) {
    m_repaintQueued = true;
    TrackRefreshTelemetry();
    RefreshRect(dirtyRect, false);
    return;
  }
  RequestRepaint();
}

// Clears repaint coalescing after paint begins.
void Viewer2DPanel::ResetRepaintCoalescing() {
  m_repaintQueued = false;
  m_fullRepaintQueued = false;
}

// Records debug-only repaint request telemetry.
void Viewer2DPanel::TrackRefreshTelemetry() {
#ifndef NDEBUG
  const auto now = std::chrono::steady_clock::now();
  if (m_refreshTelemetryWindowStart.time_since_epoch().count() == 0)
    m_refreshTelemetryWindowStart = now;
  ++m_refreshesInCurrentWindow;
  const auto elapsed = now - m_refreshTelemetryWindowStart;
  if (elapsed >= std::chrono::seconds(1)) {
    wxLogDebug("Viewer2DPanel refreshes/s: %d", m_refreshesInCurrentWindow);
    m_refreshTelemetryWindowStart = now;
    m_refreshesInCurrentWindow = 0;
  }
#endif
}


// Requests a paint so pending pointer events can be coalesced by the event loop.
void Viewer2DPanel::PresentInteractiveTransformFrame() {
  RequestRepaint();
}

// Clears provisional ownership and reconciles transform-dependent caches.
void Viewer2DPanel::FinishInteractiveTransformPresentation() {
  m_placementPerformance.Finish("Viewer2D");
  m_transformPresentation.ResetTransform();
  m_activeTransformRevision.reset();
  m_fixtureMagnetTargets.Clear();
  if (m_activeTransformTargets.empty())
    return;
  m_activeTransformTargets.clear();
  m_runtimeState.EndInteraction();
  m_controller.MarkSceneTransformsDirty();
  RequestRepaint();
}

void Viewer2DPanel::SetSelectedUuids(
    const std::vector<std::string> &selection) {
  if (!m_enableSelection)
    return;
  const scene_grouping::ObjectSelection typedSelection{.fixtures = selection,
                                                       .trusses = selection,
                                                       .supports = selection,
                                                       .sceneObjects = selection,
                                                       .groupObjects = selection};
  const std::vector<std::string> expandedSelection =
      scene_grouping::ExpandSelectionForGroupHighlights(
          ConfigManager::Get().GetScene(), typedSelection,
          selection_movement_settings::LoadInteractiveTransformPolicy(
              ConfigManager::Get()));
  m_controller.SetSelectedUuids(expandedSelection, selection);
  RequestRepaint();
}

// External feedback changes outlines only, without anchoring a viewport tooltip.
void Viewer2DPanel::SetExternalHoverUuid(const std::string &uuid) {
  m_hoverHitTestTimer.Stop();
  m_runtimeState.CancelHoverQuery();
  if (m_hoverUuid == uuid && !m_hasHover) return;
  m_hoverUuid = uuid;
  m_hasHover = false;
  m_controller.SetHighlightUuid(uuid);
  RequestRepaint();
}

// Starts the pointer preview at the client coordinates of the native drop.
void Viewer2DPanel::InitializeDroppedPlacement(const wxPoint &position,
                                               std::function<void()> ended) {
  m_dropPlacementEnded = std::move(ended);
  if (GetClientRect().Contains(position)) {
    m_hasLastMousePos = true;
    UpdateContinuousPlacementPointer(position);
  }
}

// Explicit world coordinates supersede both the pointer and any snap grouping.
void Viewer2DPanel::PlaceAtCoordinates(ConfigManager &config, const std::string &expected,
                                        const std::array<float, 3> &metres) {
  if (expected.empty() || PlacementTarget() != expected ||
      config.GetSceneEpoch() != m_placementEpoch || !CanMoveSelection(m_interaction.selection)) return;
  m_pendingMagnetSnap.reset();
  continuous_placement::SetPositionMeters(config.GetScene(), m_placementSession.Type(), expected, metres);
  ConfirmContinuousPlacement();
}
