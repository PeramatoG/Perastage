/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
/*
 * File: viewer3dpanel.h
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: OpenGL-based 3D viewer panel using wxGLCanvas.
 */

#pragma once
#include "organization/scene_motion_preview.h"
#include "../viewer_common/context_menu_model.h"

#include "continuous_placement_type.h"
#include "alignment_geometry.h"
#include "../gui/mouse_capture_ownership.h"
#include "../gui/viewer_load_status.h"
#include "scene_grouping.h"
#include "continuous_placement_state.h"
#include <wx/glcanvas.h>
#include "../viewer2d/viewer2d_measure_tool.h"
#include "interaction/selection_drag_math.h"
#include "interaction/navigation_interaction_policy.h"
#include "interaction/selection_drag_activation.h"
#include "interaction/selection_drag_session.h"
#include "interaction/line_point_selection_session.h"
#include "interaction/viewer_runtime_policy.h"
#include "viewer3dcamera.h"
#include "viewer3dcontroller.h"
#include "ui_render_size.h"
#include "magnet_snap.h"
#include "transform_space.h"
#include "interactive_frame_policy.h"
#include "placement_performance.h"
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <thread>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <wx/thread.h>
#include <wx/timer.h>
#include <vector>
#include <optional>

wxDECLARE_EVENT(wxEVT_VIEWER_REFRESH, wxThreadEvent);

class ConfigManager;
class Viewer3DPanel : public wxGLCanvas
{
public:
    void BeginImportPresentation() {
        m_importStart = std::chrono::steady_clock::now();
        m_firstImportFrame = true;
        m_loadCompletionReported = false;
    }
    Viewer3DPanel(wxWindow* parent);
    ~Viewer3DPanel();

    // Stop the refresh thread. Safe to call multiple times.
    void StopRefreshThread();

    // Loads camera parameters from ConfigManager (delayed initialization)
    void LoadCameraFromConfig();

    // Toggles for rendering options
    bool showAxes = true;
    bool showGrid = true;

    const perastage::focus::Pose *InspectFixturePose(const Fixture &fixture) const {
      return m_controller.InspectFixturePose(fixture);
    }
    void UpdateScene();
    void RefreshAfterFixtureResourceRebind();
    void PrepareForSceneReplacement();
    void CompleteSceneReplacement();
  // Presents external table/patch hover without publishing another hover event.
  void SetExternalHoverUuid(const std::string &uuid);
  const std::string &GetHoveredUuid() const { return m_hoverUuid; }
    void SetSelectedFixtures(const std::vector<std::string>& uuids);
    void SetLayerColor(const std::string& layer, const std::string& hex);
    std::shared_ptr<const SymbolDefinitionSnapshot>
    GetBottomSymbolCacheSnapshot() const;

    std::optional<std::string> PickPatchFixture(const wxPoint &point);
    static Viewer3DPanel* Instance();
    static void SetInstance(Viewer3DPanel* panel);

    Viewer3DCamera& GetCamera() { return m_camera; }
    const Viewer3DCamera& GetCamera() const { return m_camera; }
    bool ShouldPauseHeavyTasks();
    bool IsCameraMoving() const { return m_runtimeState.IsCameraMoving(); }
    // Read-only presentation query: navigation representations are optional here.
    bool HasPendingSourceResourceLoading() const {
        const auto progress = m_controller.GetResourceLoadProgress();
        return m_controller.IsResourceSyncPending() || progress.completed < progress.total;
    }
    bool HasPendingScenePreparation() const {
        return m_controller.IsResourceSyncPending() || m_controller.GetResourceLoadProgress().Pending();
    }
    alignment::Plane GetSceneWorkPlane() const { return m_sceneWorkPlane; }
    unsigned MovementAxes() const { return m_movementAxes; }
    void ToggleMovementAxis(unsigned index);
    void SetStandardView(Viewer2DView view);
    bool FrameSceneToFit();
    bool ResetCameraToIsometric();
    void SetModalDialogActive(bool active);

    // Toggles the 3D measure tool mode and resets its transient state.
    void SetMeasureToolEnabled(bool enabled);
    // Toggles the 3D measure tool with the requested measuring mode.
    void SetMeasureToolEnabled(bool enabled, Viewer2DMeasureMode mode);
    // Returns whether the 3D measure tool is currently enabled.
    bool IsMeasureToolEnabled() const { return m_measureState.enabled; }
    // Returns the active 3D measure mode.
    Viewer2DMeasureMode GetMeasureToolMode() const { return m_measureState.mode; }
    // Enables or disables Magnet snapping for 3D selection dragging.
    void SetMagnetEnabled(bool enabled, bool persist = true);
    // Returns whether Magnet snapping is currently enabled for 3D selection dragging.
    bool IsMagnetEnabled() const { return m_magnetEnabled; }
    void SetLeftDragSelectionMovementEnabled(bool enabled);
    // Returns whether left-click selection dragging is enabled in the 3D viewport.
    bool IsLeftDragSelectionMovementEnabled() const {
        return m_leftDragSelectionMovementEnabled;
    }
    void SetAxisConstrainedMovementEnabled(bool enabled);
    void SetTransformSpace(transform_space::TransformSpace space);
    using LinePointSelectionCallback = std::function<void(
        const std::optional<std::array<float, 3>> &,
        const std::optional<std::array<float, 3>> &)>;
    void BeginLinePointSelection(
        const std::array<float, 3> &lineStart,
        const std::array<float, 3> &lineEnd,
        LinePointSelectionCallback callback);
    // Returns fixture half-extents projected onto a scene-space line.
    std::vector<float> GetFixtureHalfExtentsMm(
        const std::vector<std::string> &fixtureUuids,
        const std::array<float, 3> &lineStartMm,
        const std::array<float, 3> &lineEndMm) const;
    // Returns whether 3D selection movement is constrained to axes.
    bool IsAxisConstrainedMovementEnabled() const {
        return m_axisConstrainedMovementEnabled;
    }
    void InitializeDroppedPlacement(const wxPoint &position,
                                    std::function<void()> ended);
    void BeginContinuousPlacement(ContinuousPlacementType type,
                                  const std::string& elementUuid, std::shared_ptr<void> provisionalResource = {});
    void BeginClipboardContinuousPlacement(
        ContinuousPlacementType type, const std::string &elementUuid,
        std::function<std::string(const std::string &, const std::function<void()> &)> confirmCallback,
        std::function<void(const std::string &)> cancelCallback);
    void BeginClipboardBatchPlacement(
        const scene_grouping::ObjectSelection &selection,
        std::function<void()> confirmCallback,
        std::function<void()> cancelCallback);
    bool UndoContinuousPlacement();
    bool IsContinuousPlacementActive() const {
        return m_continuousPlacementSession.IsActive();
    }
    bool IsClipboardPlacementActive() const;
    std::string PlacementTarget() const {
      return IsContinuousPlacementActive() && !m_continuousPlacementSession.IsBatchActive()
          ? m_continuousPlacementSession.Uuid() : std::string{};
    }
    void PlaceAtCoordinates(ConfigManager &config, const std::string &expected,
                            const std::array<float, 3> &metres);
    void CancelClipboardPlacement();

    using HoverTargetTable = viewer3d::interaction::HoverTarget;

private:
    wxGLContext* m_glContext;
    unsigned m_movementAxes = 0;
    alignment::Plane m_sceneWorkPlane = alignment::Plane::XY;
    Viewer3DCamera m_camera;

    // Mouse interaction state
    void BeginNavigation(viewer3d::interaction::NavigationMode mode, wxPoint point);
    float m_panScale = 0;
    viewer3d::interaction::NavigationSession m_navigationSession;
    ui::MouseCaptureOwner m_mouseCapture{*this, "Viewer3DPanel"};
    bool m_mouseInside = false;
    wxPoint m_lastMousePos;
    bool m_hasLastMousePos = false;
    bool m_rectSelecting = false;
    bool m_rectSelectionAcrossAllTables = false;
    wxPoint m_rectSelectStart;
    wxPoint m_rectSelectEnd;
    viewer3d::interaction::SelectionDragActivation m_selectionDragActivation;
    viewer3d::interaction::SelectionDragSession m_selectionDragSession;
    bool m_magnetEnabled = false;
    bool m_leftDragSelectionMovementEnabled = false;
    bool m_axisConstrainedMovementEnabled = true;
    transform_space::TransformSpace m_transformSpace =
        transform_space::TransformSpace::World;
    mutable truss_attachment::CandidateResolver m_trussCandidateResolver;
    mutable truss_attachment_paths::Resolver m_trussAttachmentPathResolver;
    mutable magnet_snap::FixtureTargetCache m_fixtureMagnetTargets;
    continuous_placement::SessionState m_continuousPlacementSession;
    viewer3d::interaction::LinePointSelectionSession m_linePointSelectionSession;
    LinePointSelectionCallback m_linePointSelectionCallback;
    std::function<std::string(const std::string &, const std::function<void()> &)> m_clipboardSingleConfirm;
    std::function<void(const std::string &)> m_clipboardSingleCancel;
    std::function<void()> m_clipboardBatchConfirm;
    std::function<void()> m_clipboardBatchCancel;

    viewer3d::interaction::ViewerRuntimeState m_runtimeState;
    std::vector<std::string> m_lastAppliedSelectionUuids;
    std::vector<std::string> m_lastAppliedPrimarySelectionUuids;

    // Initializes OpenGL settings
    bool InitGL();

    // Handles paint events
    void OnPaint(wxPaintEvent& event);

    // Handles resize events
    void OnResize(wxSizeEvent& event);

    // Handles mouse input for camera control
    void OnMouseDown(wxMouseEvent& event);
    void OnMouseUp(wxMouseEvent& event);
    void OnMouseMove(wxMouseEvent& event);
    void OnMouseWheel(wxMouseEvent& event);
  viewport_context::ClickGesture m_contextClick;
  void OnRightDown(wxMouseEvent &event);
    void OnRightUp(wxMouseEvent& event);
    void OnMouseDClick(wxMouseEvent& event);
    void OnKeyDown(wxKeyEvent& event);
    void OnMouseEnter(wxMouseEvent& event);
    void OnMouseLeave(wxMouseEvent& event);
    std::optional<viewer3d::interaction::CameraDragIntent>
    ResolveCameraDragIntent(const wxMouseEvent& event,
                            const wxPoint& mousePos) const;
    void ApplyCameraIntent(
        const viewer3d::interaction::CameraDragIntent& intent,
        const wxPoint& mousePos);

    // Clear all selected scene object types and refresh related UI state.
    void ClearAllObjectSelections();
    // Synchronizes the current hover highlight with the 3D controller and tables.
    void SynchronizeHoverHighlight();
    void OnCaptureLost(wxMouseCaptureLostEvent& event);
    void ApplyRectangleSelection(const wxPoint& start, const wxPoint& end);
    // Safely binds the GL context for interaction and picking paths.
    bool TryBindGlContextForInteraction(const char* caller);
    // Prepares the GL context before running resource synchronization work.
    bool PrepareGlResourceSync(const char* caller);
    void DrawSelectionRectangle(int width, int height);
    void ResetSelectionDragState(bool completed = false);
    bool PrepareSelectionDrag(const wxPoint& mousePos);
    std::array<float, 3> ComputeSelectionCenterMeters(
        const std::vector<std::string>& uuids, HoverTargetTable target) const;
    bool PrepareTransformProjection(const RenderSize &renderSize);
    std::array<viewer3d::ProjectedAxis, 3> BuildProjectedDragAxes(
        const RenderSize& renderSize,
        const std::array<float, 3>& anchorMeters) const;
    std::array<float, 3> CurrentRawSelectionDragAnchor() const;
    std::optional<std::array<float, 3>> ProjectMouseToSelectionDragViewPlane(
        const wxPoint& mousePos, const RenderSize& renderSize,
        const std::array<float, 3>& planePointMeters) const;
    bool CanMoveDragSelection() const;
    bool ApplySelectionDragDelta(const std::array<float, 3>& deltaMeters, bool realign = false);
    std::optional<magnet_snap::SnapSource> BuildActiveMagnetSource() const;
    magnet_snap::SnapSettings BuildActiveMagnetSettings(
        const magnet_snap::SnapSource& source) const;
    std::optional<magnet_snap::SnapResult> FindActiveMagnetSnap() const;
    std::optional<magnet_snap::SnapResult> RestorePendingMagnetSnapPreview();
    bool CanCommitActiveMagnetSnap() const;
    void CommitActiveMagnetSnap();
    void UpdateSelectionDragStatusPosition();
    void FinalizeSelectionDrag();
    void CancelSelectionPreview();
    bool AlignContinuousElementToPointer(const wxPoint& mousePos);
    std::optional<std::array<float, 3>> ProjectMouseOntoLine(
        const wxPoint &mousePos);
    void CancelLinePointSelection();
    void PresentInteractiveTransformFrame();
    void FinishInteractiveTransformPresentation();
    void ConfigureContinuousPlacementDrag(ContinuousPlacementType type,
                                          const std::string &elementUuid);
    void UpdateSelectionDragPointer(const wxPoint &pos);
    void UpdateContinuousPlacementPointer(const wxPoint &pos);
    void ConfirmContinuousPlacement();
    void CancelContinuousPlacement();
    void EndContinuousPlacementState(bool completed);
    void RefreshContinuousPlacementViews();
    void DrawSelectionDragGizmo(const RenderSize& renderSize);
    std::array<float, 3> GetSelectionDragAxisVector(
        viewer3d::SelectionDragAxis axis) const;

    // Renders the full scene
    void Render(const RenderSize& renderSize);
    void ApplyCameraMatrices(const RenderSize& renderSize, double fovYDegrees = 45.0);
    bool ExportCurrentViewToPng();

    viewer3d::picking::PickScope m_lastHoverScope;
    bool m_hasHover = false;
    std::string m_hoverUuid;

    bool m_paintInProgress = false;
    ViewerLoadStatus m_loadStatus;
    viewer3d::resources::ProgressiveLoadCadence m_loadPresentationCadence;
    bool ProcessProgressiveResourceRefresh();
    void ResourceLoadingPresented(bool paused);
    std::optional<std::chrono::steady_clock::time_point> m_importStart;
    bool m_firstImportFrame = false;
    bool m_loadCompletionReported = false;
    interactive_frame::PreviewPresentation m_transformPresentation;
    performance::PlacementPerformance m_placementPerformance;
    std::vector<scene_grouping::SceneTransformTarget> m_activeTransformTargets;
    std::optional<std::size_t> m_activeTransformRevision;
    scene_motion::Preview m_selectionPreview;
    std::size_t m_selectionPreviewEpoch = 0;
    std::size_t m_placementEpoch = 0;
  std::shared_ptr<void> m_placementResource;
  std::function<void()> m_dropPlacementEnded;
    std::size_t m_selectionPreviewRevision = 0;
    std::array<double, 6> m_transformProjectionCamera{};
    truss_screen_snap::ProjectionSnapshot m_transformProjection;

    Viewer2DMeasureToolState m_measureState;
    wxPoint m_measurePreviewMousePos;
    bool m_measureHasPreviewMousePos = false;

    // Resets the active and committed 3D measurement points while preserving enablement.
    void ResetMeasureState();
    // Resolves the world-space center position of an element uuid on the active table.
    std::optional<std::array<float, 3>> ResolveMeasureWorldFromUuid(
        HoverTargetTable target, const std::string& uuid) const;
    // Resolves the world-space bounds of an element uuid on the active table.
    std::optional<ISelectionContext::BoundingBox> ResolveMeasureBoundsFromUuid(
        HoverTargetTable target, const std::string& uuid) const;
    // Computes nearest points between two world-space bounds for gap measuring.
    std::pair<std::array<float, 3>, std::array<float, 3>> ComputeNearestBoundsPoints(
        const ISelectionContext::BoundingBox& a, const ISelectionContext::BoundingBox& b) const;
    // Draws the 3D measurement line and optional distance overlay.
    void DrawDimensions3D(int width, int height);
    bool SelectDimension3D(const wxPoint &pixel, bool additive);
    struct DimensionScreenHit {
        std::string id;
        std::array<std::array<double, 4>, 7> segments{};
        std::size_t count = 0;
        std::optional<std::array<double, 4>> textBounds;
    };
    std::vector<DimensionScreenHit> m_dimensionHits;
    std::size_t m_dimensionHitEpoch = 0, m_dimensionHitRevision = 0;
    void DrawMeasureOverlay(const RenderSize& renderSize);
    // True once OpenGL/GLEW initialization has been performed
    bool m_glInitialized = false;

    // Multisample anti-aliasing availability negotiated at context creation.
    bool m_hasSampleBuffers = false;

    Viewer3DController m_controller;

    std::atomic<bool> m_threadRunning{false};
    std::atomic<bool> m_shuttingDown{false};
    std::atomic<bool> m_modalDialogActive{false};
    std::atomic<bool> m_refreshEventPending{false};
    std::thread m_refreshThread;
    void RefreshLoop();
    void OnThreadRefresh(wxThreadEvent& event);
    void OnZoomInteractionTimeout(wxTimerEvent& event);
    void ArmZoomInteractionTimeout();

    wxDECLARE_EVENT_TABLE();
    wxTimer m_zoomInteractionTimer;
};
