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
 * File: viewer2dpanel.h
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: OpenGL-based top-down viewer sharing models with the 3D view.
 */

#pragma once
#include "organization/scene_motion_preview.h"
#include "../viewer_common/context_menu_model.h"

#include "PhysicalViewport.h"
#include "layout_physical_editor.h"
#include "render/viewer2d_performance.h"

#include "continuous_placement_type.h"
#include "scene_grouping.h"
#include "continuous_placement_state.h"
#include "canvas2d.h"
#include "viewer3dcontroller.h"
#include "../core/layouts/FixtureLabelPresentation.h"
#include "viewer2d_measure_tool.h"
#include "interaction/viewer2d_interaction_session.h"
#include "../gui/mouse_capture_ownership.h"
#include "interaction/viewer2d_interaction_scope_policy.h"
#include "interaction/viewer2d_line_point_selection_session.h"
#include "interaction/viewer2d_placement_session.h"
#include "interaction/viewer2d_runtime_state.h"
#include "interaction/viewer2d_selection_policy.h"
#include "magnet_snap.h"
#include "transform_space.h"
#include "interactive_frame_policy.h"
#include "placement_performance.h"
#include <wx/glcanvas.h>
#include <wx/wx.h>
#include <array>
#include <functional>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include "layouts/LayoutContent.h"
#include "dimensions/DimensionGesture.h"
#include <optional>
#include <string>
#include <vector>

// Current viewport information used to rebuild the same projection when
// exporting or printing the 2D view.
struct Viewer2DViewState {
  float offsetPixelsX = 0.0f;
  float offsetPixelsY = 0.0f;
  float zoom = 1.0f;
  int viewportWidth = 0;
  int viewportHeight = 0;
  Viewer2DView view = Viewer2DView::Top;
  std::optional<layouts::PhysicalViewportMapping> physicalMapping;
};

struct Viewer2DRenderOverrides {
  std::optional<layouts::PhysicalViewportMapping> physicalViewport;
  std::optional<bool> darkMode;
  std::optional<bool> showGrid;
  std::optional<bool> showRuler;
  std::optional<double> dimensionPointPixels;
  std::optional<bool> drawFixtureLabels;
  std::optional<bool> forceBottomViewForTopFixtures;
  std::optional<bool> symbolCaptureRenderProfile;
  std::optional<bool> symbolCaptureIncludeCoplanarEdges;
};

namespace glcapture {
class FramebufferCaptureTargetCache;
class PreviewReadback;
}

namespace viewer2d {
struct RulerOverlayViewState;
namespace render {
struct RenderFramePlan;
}
}

class ConfigManager;
class Viewer2DPanel : public wxGLCanvas {
public:
  layouts::FixtureLabelPresentation labelPresentation;
  std::optional<std::vector<std::string>> layoutFixtureLabelSelection;
  std::optional<std::string> PickPatchFixture(const wxPoint &point) {
    if (m_placementSession.IsActive() || m_linePointSelectionSession.IsActive() ||
        IsMeasureToolEnabled() || IsDimensionToolEnabled() || !m_enableSelection) return {};
    return PickFixtureForLayoutLabels(point);
  }
  std::optional<std::string> PickFixtureForLayoutLabels(const wxPoint &position);
  void ApplyLayoutContent(const layouts::LayoutContentFilter &, const ConfigManager &);
  void UseSceneVisibility(ConfigManager &project);
  void SetLayoutFixtureLabelSelection(std::vector<std::string> selection);
  void ApplyFixtureLabelPresentation(const layouts::FixtureLabelPresentation &, const ConfigManager &);
  void SetFixtureLabelPresentationContext(std::shared_ptr<const viewer2d::FixtureLabelPresentationContext> context) {
    m_controller.SetFixtureLabelPresentation(std::move(context));
  }

  bool HasPendingResourceLoading() const { return m_controller.IsResourceSyncPending(); }
  explicit Viewer2DPanel(wxWindow *parent, bool allowOffscreenRender = false,
                         bool persistViewState = true,
                         bool enableSelection = true);
  ~Viewer2DPanel();

  static Viewer2DPanel *Instance();
  static void SetInstance(Viewer2DPanel *panel);
  bool Enable(bool enable = true) override;

  const perastage::focus::Pose *InspectFixturePose(const Fixture &fixture) const {
    return m_controller.InspectFixturePose(fixture);
  }
  void UpdateScene(bool reload = true);
  void PrepareForSceneReplacement();
  void CompleteSceneReplacement();

  void SetRenderMode(Viewer2DRenderMode mode);
  Viewer2DRenderMode GetRenderMode() const { return m_renderMode; }

  void SetView(Viewer2DView view);
  Viewer2DView GetView() const { return m_view; }

  // Synchronize the highlighted selection from external sources (tables/3D).
  // Presents external table/patch hover without publishing another hover event.
  void SetExternalHoverUuid(const std::string &uuid);
  const std::string &GetHoveredUuid() const { return m_hoverUuid; }
  void SetSelectedUuids(const std::vector<std::string> &selection);

  // Update cached color for a specific layer so user selections are applied
  // immediately to the 2D renderer.
  void SetLayerColor(const std::string &layer, const std::string &hex);

  void LoadViewFromConfig();
  void SaveViewToConfig() const;
  void PersistPendingNavigation() const;
  void ApplyViewState(float offsetX, float offsetY, float zoom,
                      Viewer2DView view, Viewer2DRenderMode renderMode);
  bool FitViewToScene();

  // Request that the next paint pass stores every 2D drawing command in
  // m_lastCapturedFrame. The on-screen result is unchanged.
  void RequestFrameCapture();

  // Ask the panel to capture the next rendered frame and forward both the
  // recorded drawing commands and the view state to the provided callback.
  // The capture occurs on the UI thread during the following paint event;
  // the callback is invoked immediately afterwards.
  void CaptureFrameAsync(
      std::function<void(CommandBuffer, Viewer2DViewState)> callback,
      bool useSimplifiedFootprints = false,
      bool includeGridInCapture = true);
  void CaptureFrameNow(
      std::function<void(CommandBuffer, Viewer2DViewState)> callback,
      bool useSimplifiedFootprints = false,
      bool includeGridInCapture = true);
  void CaptureLegendGeometryFrame(perastage::scene_access::VisibilitySnapshot only = {});

  bool RenderToRGBA(std::vector<unsigned char> &pixels, int &width,
                    int &height,
                    const std::optional<wxSize> &targetFramebufferSize = std::nullopt,
                    std::shared_ptr<const int> *previewTicket = nullptr);
  bool PollPreview(const std::shared_ptr<const int> &ticket,
                   std::vector<unsigned char> &pixels, bool &pending);
  void SetPreferPerastageSvgSymbolsForLayouts(bool enabled) {
    m_preferPerastageSvgSymbolsForLayouts = enabled;
  }
  bool GetPreferPerastageSvgSymbolsForLayouts() const {
    return m_preferPerastageSvgSymbolsForLayouts;
  }

  // Accessor for the last recorded set of drawing commands. The buffer is
  // cleared and re-populated on every requested capture.
  const CommandBuffer &GetLastCapturedFrame() const { return m_lastCapturedFrame; }

  // Returns the most recent per-fixture debug report generated during frame
  // capture. The string is empty when no report was produced.
  std::string GetLastFixtureDebugReport() const { return m_lastFixtureDebugReport; }

  // Accessor for the current viewport state so exporters can match what the
  // user is seeing on screen.
  Viewer2DViewState GetViewState() const;
  bool TryHandleViewportNavigationKey(int keyCode, bool altDown);

  std::shared_ptr<const SymbolDefinitionSnapshot>
  GetBottomSymbolCacheSnapshot() const;
  void InvalidateBottomSymbolCache();
  // Isolate per-frame mesh identities from preview and legend caches.
  class LayoutCaptureScope {
    Viewer3DController &controller;
    SymbolCache saved;
  public:
    LayoutCaptureScope(Viewer2DPanel &panel, const viewer3d::layout::Capture &capture)
        : controller(panel.m_controller) {
      std::swap(saved, controller.LayoutCaptureSymbols());
      controller.SetLayoutCapture(&capture);
    }
    LayoutCaptureScope(const LayoutCaptureScope &) = delete;
    ~LayoutCaptureScope() {
      controller.SetLayoutCapture(nullptr);
      std::swap(saved, controller.LayoutCaptureSymbols());
    }
    auto TakeSymbols(const CommandBuffer &frame) {
      return controller.LayoutCaptureSymbols().TakeUsed(frame);
    }
  };

  void SetLayoutEditOverlay(std::optional<float> aspectRatio,
                            std::optional<wxSize> viewportSize = std::nullopt);
  void SetLayoutEditOverlayScale(float scale);
  void SetLayoutPhysicalViewport(const layouts::PhysicalViewport &physical,
                                const layouts::ViewportFramePoints &frame);
  void ClearLayoutPhysicalViewport();
  bool IsLayoutPhysicalZoomLocked() const { return m_physicalEditor.has_value(); }
  std::optional<layouts::PhysicalViewport> GetLayoutPhysicalViewport() const;
  float GetLayoutEditOverlayScale() const { return m_layoutEditScale; }
  std::optional<wxSize> GetLayoutEditOverlaySize() const;

  using CursorWorldPositionCallback =
      std::function<void(const std::optional<std::array<float, 3>> &, bool)>;
  void SetZoomChangedCallback(std::function<void()> callback) {
    m_zoomChangedCallback = std::move(callback);
  }
  void SetCursorWorldPositionCallback(CursorWorldPositionCallback callback);
  void SetRenderOverrides(
      const std::optional<Viewer2DRenderOverrides> &overrides);
  void ActivateDimensionTool(std::optional<dimensions::Kind> kind, bool convert);
  bool IsDimensionToolEnabled() const { return m_dimensionKind.has_value(); }
  void ClearDimensionGesture(bool disable = true);
  void SetShowDimensions(bool show);
  bool ShowDimensions() const { return m_showDimensions; }
  void SetMeasureToolEnabled(bool enabled);
  void SetMeasureToolEnabled(bool enabled, Viewer2DMeasureMode mode);
  bool IsMeasureToolEnabled() const { return m_measureToolState.enabled; }
  Viewer2DMeasureMode GetMeasureToolMode() const { return m_measureToolState.mode; }
  void SetMagnetEnabled(bool enabled, bool persist = true);
  bool IsMagnetEnabled() const { return m_magnetEnabled; }
  void SetLeftDragSelectionMovementEnabled(bool enabled);
  // Returns whether left-click selection dragging is enabled.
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
  // Returns whether selection movement is constrained to axes.
  bool IsAxisConstrainedMovementEnabled() const {
    return m_axisConstrainedMovementEnabled;
  }
  void InitializeDroppedPlacement(const wxPoint &position,
                                  std::function<void()> ended);
  void BeginContinuousPlacement(ContinuousPlacementType type,
                                const std::string &elementUuid, std::shared_ptr<void> provisionalResource = {});
  void BeginClipboardContinuousPlacement(
      ContinuousPlacementType type, const std::string &elementUuid,
      std::function<std::string(const std::string &, const std::function<void()> &)> confirmCallback,
      std::function<void(const std::string &)> cancelCallback);
  void BeginClipboardBatchPlacement(
      const scene_grouping::ObjectSelection &selection,
      std::function<void()> confirmCallback,
      std::function<void()> cancelCallback);
  bool UndoContinuousPlacement();
  // Reports whether any continuous-placement session is active.
  bool IsContinuousPlacementActive() const {
    return m_placementSession.IsActive();
  }
  bool IsClipboardPlacementActive() const;
    std::string PlacementTarget() const {
      return IsContinuousPlacementActive() && !m_placementSession.IsBatchPlacement()
          ? m_placementSession.ProvisionalUuid() : std::string{};
    }
    void PlaceAtCoordinates(ConfigManager &config, const std::string &expected,
                            const std::array<float, 3> &metres);
  void CancelClipboardPlacement();
  std::optional<Viewer2DRenderOverrides> GetRenderOverrides() const {
    return m_renderOverrides;
  }

private:
  mutable truss_attachment::CandidateResolver m_trussCandidateResolver;
  mutable truss_attachment_paths::Resolver m_trussAttachmentPathResolver;
  mutable magnet_snap::FixtureTargetCache m_fixtureMagnetTargets;
  using DragMode = viewer2d::interaction::DragMode;
  using DragAxis = viewer2d::interaction::DragAxis;
  using DragTarget = viewer2d::interaction::DragTarget;
  using PickQueryKind = viewer2d::interaction::PickQueryKind;
  using InteractionScope = viewer2d::interaction::InteractionScope;
  using SceneElementKind = viewer2d::interaction::SceneElementKind;

  void InitGL();
  void Render();
  void RenderInternal(bool swapBuffers);
  viewer2d::render::RenderFramePlan BuildRenderFramePlan();
  viewer2d::RulerOverlayViewState
  BuildRulerOverlayViewState(int width, int height, bool useImperialUnits) const;
  void DrawInsertionPointOverlay(int width, int height, bool onscreenFrame,
                                 bool captureActive);
  void DrawLayoutEditOverlay(int width, int height);
  void DrawRulerOverlayFrame(
      const viewer2d::RulerOverlayViewState &rulerState, bool darkMode,
      ICanvas2D *recordingCanvas);
  void OnPaint(wxPaintEvent &event);
  bool TryBindGlContextForInteraction();

  void OnMouseDown(wxMouseEvent &event);
  void OnMouseDClick(wxMouseEvent &event);
  void OnMouseUp(wxMouseEvent &event);
  void OnMouseMove(wxMouseEvent &event);
  void OnMouseWheel(wxMouseEvent &event);
  viewport_context::ClickGesture m_contextClick;
  void OnRightDown(wxMouseEvent &event);
  void OnRightUp(wxMouseEvent &event);
  void OnKeyDown(wxKeyEvent &event);
  void OnMouseEnter(wxMouseEvent &event);
  void OnMouseLeave(wxMouseEvent &event);
  void OnResize(wxSizeEvent &event);
  void OnCaptureLost(wxMouseCaptureLostEvent &event);
  void RequestRepaint();
  void SynchronizeRenderResources(bool capture);
  void RequestRepaint(const wxRect &dirtyRect);
  void PresentInteractiveTransformFrame();
  void FinishInteractiveTransformPresentation();
  void ResetRepaintCoalescing();
  void TrackRefreshTelemetry();
  bool RenderToRGBABackBufferFallback(std::vector<unsigned char> &pixels,
                                      int width, int height);
  void ReleaseCaptureFramebufferTarget();

  std::array<float, 3> MapDragDelta(float dxMeters, float dyMeters) const;
  std::optional<std::array<float, 3>> ComputeSelectionDragCenterMeters() const;
  std::optional<std::array<float, 3>>
  ComputeWorldPositionFromScreen(const wxPoint &screenPos) const;
  void NotifyCursorWorldPosition(const wxPoint &screenPos);
  void NotifyHighlightedWorldPosition(
      const std::optional<std::array<float, 3>> &positionMeters);
  void ClearCursorWorldPosition();
  bool CanMoveSelection(const viewer2d::interaction::SelectionBuckets &selection) const;
  bool ApplySelectionDelta(const std::array<float, 3> &deltaMeters, bool realign = false);
  std::optional<magnet_snap::SnapSource> BuildActiveMagnetSource() const;
  magnet_snap::SnapSettings BuildActiveMagnetSettings() const;
  std::optional<magnet_snap::SnapResult> FindActiveMagnetSnap() const;
  std::optional<magnet_snap::SnapResult> RestorePendingMagnetSnapPreview();
  bool CanCommitActiveMagnetSnap() const;
  void CommitActiveMagnetSnap();
  void FinalizeSelectionDrag();
  void CancelSelectionPreview();
  bool AlignContinuousElementToPointer(const wxPoint &screenPos);
  void CancelLinePointSelection();
  std::optional<std::array<float, 3>>
  ProjectMouseOntoLine(const wxPoint &screenPos) const;
  void UpdateSelectionDragPointer(const wxPoint &pos);
  void UpdateContinuousPlacementPointer(const wxPoint &pos);
  void ConfirmContinuousPlacement();
  void CancelContinuousPlacement();
  void EndContinuousPlacementState();
  void RefreshContinuousPlacementViews();
  void DrawSelectionDragGizmo(int width, int height);
  void ApplyRectangleSelection(const wxPoint &start, const wxPoint &end,
                               bool selectAcrossAllTables, bool additive);
  void DrawSelectionRectangle(int width, int height, bool darkMode);
  bool ShouldPauseHeavyTasks();
  void MarkInteractionActivity();
  void MarkNavigationChanged();
  void PanViewTo(const wxPoint &position);
  void OnInteractionPauseTimer(wxTimerEvent &event);
  void OnHoverHitTestTimer(wxTimerEvent &event);
  void ScheduleHoverHitTest(const wxPoint &screenPos, bool forceNow = false);
  void TrackHoverHitTestTelemetry(std::chrono::microseconds duration);
  void ScheduleHoverLabelRefresh(const wxPoint &screenPos);
  bool TryUpdateHoverHighlightFast(const wxPoint &screenPos);
  void RunHoverHitTest(const wxPoint &screenPos);
  InteractionScope ResolveInteractionScope() const;
  InteractionScope ResolveActiveTableScope() const;
  SceneElementKind ResolveSceneElementKind(const std::string &uuid) const;
  viewer2d::interaction::SelectionBuckets CurrentSelectionBuckets() const;
  bool ResolvePickForScope(InteractionScope scope, const wxPoint &pickPos,
                           int viewportWidth, int viewportHeight,
                           size_t hiddenLayersHash, bool clickSelection,
                           std::string &uuidOut);
  bool ApplyClickSelectionDecision(
      const viewer2d::interaction::ClickSelectionDecision &decision);
  void ClearHoverForOtherScopes(InteractionScope scope);
  bool TryResolvePickUuidWithCache(const wxPoint &framebufferPos, int viewportWidth,
                                   int viewportHeight, size_t hiddenLayersHash,
                                   std::string &uuidOut);
  bool TryResolvePickLabelWithCache(PickQueryKind queryKind,
                                    const wxPoint &framebufferPos,
                                    int viewportWidth, int viewportHeight,
                                    size_t hiddenLayersHash, bool clickSelection,
                                    std::string &uuidOut);
  void StorePickCache(PickQueryKind queryKind, const wxPoint &framebufferPos,
                      int viewportWidth, int viewportHeight,
                      size_t hiddenLayersHash, bool clickSelection, bool found,
                      const std::string &uuid);
  void InvalidatePickCache();
  size_t BuildHiddenLayersHash();
  bool ApplyHoverUuid(const std::string &newUuid, bool requestRepaint);
  void ClearHoverState(bool requestRepaint);
  bool IsExpensiveVisualInteractionActive() const;

  static constexpr int kSelectionDragStartThresholdPx = 3;
  viewer2d::interaction::Viewer2DInteractionSession m_interaction;
  ui::MouseCaptureOwner m_mouseCapture;
  viewer2d::interaction::Viewer2DRuntimeState m_runtimeState;
  bool m_magnetEnabled = false;
  bool m_leftDragSelectionMovementEnabled = false;
  bool m_axisConstrainedMovementEnabled = true;
  transform_space::TransformSpace m_transformSpace =
      transform_space::TransformSpace::World;
  std::optional<magnet_snap::SnapResult> m_pendingMagnetSnap;
  std::vector<scene_grouping::SceneTransformTarget> m_activeTransformTargets;
  std::optional<std::size_t> m_activeTransformRevision;
    scene_motion::Preview m_selectionPreview;
    std::size_t m_selectionPreviewEpoch = 0;
  std::size_t m_placementEpoch = 0;
  std::shared_ptr<void> m_placementResource;
  std::function<void()> m_dropPlacementEnded;
    std::size_t m_selectionPreviewRevision = 0;
  interactive_frame::PreviewPresentation m_transformPresentation;
  performance::PlacementPerformance m_placementPerformance;
  bool m_paintInProgress = false;
  viewer2d::interaction::Viewer2DPlacementSession m_placementSession;
  viewer2d::interaction::Viewer2DLinePointSelectionSession
      m_linePointSelectionSession;
  LinePointSelectionCallback m_linePointSelectionCallback;
  continuous_placement::ViewRevisionState m_placementViewRevision;
  std::function<std::string(const std::string &, const std::function<void()> &)> m_clipboardSingleConfirm;
  std::function<void(const std::string &)> m_clipboardSingleCancel;
  std::function<void()> m_clipboardBatchConfirm;
  std::function<void()> m_clipboardBatchCancel;
  wxLongLong m_dragPressTime = 0;
  wxPoint m_lastMousePos;
  bool m_hasLastMousePos = false;
  float m_offsetX = 0.0f;
  float m_offsetY = 0.0f;
  float m_zoom = 1.0f;
  struct PhysicalEditorState {
    layouts::PhysicalViewport physical;
    layouts::ViewportFramePoints frame;
    float referenceX, referenceY;
    Viewer2DView orientation;
  };
  std::optional<PhysicalEditorState> m_physicalEditor;
  void UpdateLayoutPhysicalCamera(int width, int height);
  bool m_mouseInside = false;
  bool m_hasHover = false;
  bool m_interactiveLabelMode = false;
  wxTimer m_interactionResumeTimer;
  wxTimer m_hoverHitTestTimer;
  wxPoint m_pendingHoverScreenPos;
  wxPoint m_lastFastHoverScreenPos;
  perastage::scene_access::VisibilitySnapshot m_lastHoverVisibility;
  bool m_fastHoverHasPos = false;
  bool m_logFirstPickAfterSceneUpdate = false;
  bool m_lastUpdateSceneReloadRequested = false;
  bool m_enableSelection = true;
  bool DimensionActive();
  std::optional<std::array<float, 3>> DimensionSnapPoint(const wxPoint &, int width, int height);
  bool BeginDimensionSelection(wxMouseEvent &event);
  bool UpdateDimensionDrag(const wxPoint &position, bool finish);
  void CancelDimensionDrag();
  bool HandleDimensionPointer(const wxPoint &position, bool click);
  void DrawDimensions(int width, int height, bool interactive);
  bool m_hideLayoutDimensions = false;
  bool m_showDimensions = true;
  std::optional<dimensions::Kind> m_dimensionKind;
  enum class DimensionHandle { First, Second, Offset, Body };
  struct DimensionDrag {
    dimensions::LinearDimension original, draft;
    dimensions::Point start;
    std::size_t epoch;
    DimensionHandle handle;
  };
  std::optional<DimensionDrag> m_dimensionDrag;
  dimensions::Kind m_lastDimensionKind = dimensions::Kind::Aligned;
  dimensions::Gesture m_dimensionGesture;
  std::size_t m_dimensionEpoch = 0;
  Viewer2DMeasureToolState m_measureToolState;
  std::string m_hoverUuid;
  CursorWorldPositionCallback m_cursorWorldPositionCallback;

  bool m_captureNextFrame = false;
  bool m_useSimplifiedFootprints = false;
  bool m_captureIncludeGrid = true;
  CommandBuffer m_lastCapturedFrame;
  std::function<void(CommandBuffer, Viewer2DViewState)> m_captureCallback;
  std::string m_lastFixtureDebugReport;
  bool m_forceOffscreenRender = false;
  bool m_allowOffscreenRender = false;
  bool m_persistViewState = true;
  mutable bool m_navigationPersistencePending = false;
  viewer2d::render::ViewportPerformance m_performance;

  wxGLContext *m_glContext = nullptr;
  bool m_glInitialized = false;
  Viewer3DController m_controller;
  Viewer2DRenderMode m_renderMode = Viewer2DRenderMode::White;
  Viewer2DView m_view = Viewer2DView::Top;
  std::optional<float> m_layoutEditAspect;
  std::optional<wxSize> m_layoutEditBaseSize;
  std::optional<wxSize> m_layoutEditViewportSize;
  std::optional<wxSize> m_captureFramebufferSizeOverride;
  std::unique_ptr<glcapture::PreviewReadback> previewReadback_;
  std::unique_ptr<glcapture::FramebufferCaptureTargetCache> m_captureFramebufferTargets;
  float m_layoutEditScale = 1.0f;
  std::function<void()> m_zoomChangedCallback;
  bool m_preferPerastageSvgSymbolsForLayouts = false;
  bool m_captureLegendGeometry = false;
  std::optional<Viewer2DRenderOverrides> m_renderOverrides;
  bool m_repaintQueued = false;
  bool m_fullRepaintQueued = false;
#ifndef NDEBUG
  std::chrono::steady_clock::time_point m_refreshTelemetryWindowStart{};
  int m_refreshesInCurrentWindow = 0;
  std::chrono::steady_clock::time_point m_hoverTelemetryWindowStart{};
  int m_hoverQueriesInCurrentWindow = 0;
  std::chrono::microseconds m_hoverTotalResolveTimeInCurrentWindow{0};
#endif

  wxDECLARE_EVENT_TABLE();
};
