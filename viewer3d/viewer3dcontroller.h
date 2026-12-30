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
 * File: viewer3dcontroller.h
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: Controller class for 3D viewer logic and state.
 */

#pragma once
#include "projected_selection.h"

#include "viewport_interaction_scope.h"

#include "irendercontext.h"
#include "iselectioncontext.h"
#include "ivisibilitycontext.h"
#include "symbolcache.h"
#include "viewer3d_types.h"
#include "resources/progressive_load_policy.h"
#include <array>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <wx/gdicmn.h>
#include <wx/string.h>

namespace viewer3d::layout { struct Capture; }
struct Mesh;
class SceneRenderer;
class VisibilitySystem;
class SelectionSystem;
class IdPickPass;
class LabelRenderSystem;
class OpaqueFixturePass;
class OpaqueTrussPass;
class OpaqueObjectPass;
class SelectionOverlayPass;
class RenderPipeline;
class SketchPostProcessPass;

struct OverlayTextLabel {
  float xPixels = 0.0f;
  float yPixels = 0.0f;
  std::string text;
  bool centerOnX = false;
  bool centerOnY = false;
  float fontSize = 3.0f;
  bool hasCustomColor = false;
  float colorR = 0.0f;
  float colorG = 0.0f;
  float colorB = 0.0f;
  float rotationDegrees = 0.0f;
  std::string fontReference;
};

namespace perastage::focus { struct Pose; }

class Viewer3DController : public IRenderContext,
                           public ISelectionContext,
                           public IVisibilityContext {
public:
  void SetFixtureLabelPresentation(std::shared_ptr<const viewer2d::FixtureLabelPresentationContext> context) {
    m_fixtureLabelPresentation = std::move(context);
  }
  const viewer2d::FixtureLabelPresentationContext *GetFixtureLabelPresentation() const override {
    return m_fixtureLabelPresentation.get();
  }

  using SceneVisibilityProvider = std::function<perastage::scene_access::VisibilitySnapshot()>;
  SceneVisibilityProvider ExchangeSceneVisibilityProvider(SceneVisibilityProvider provider) {
    sceneVisibilityProvider_.swap(provider);
    return provider;
  }
  void SetSceneVisibilityProvider(SceneVisibilityProvider provider) {
    sceneVisibilityProvider_ = std::move(provider);
  }
  perastage::scene_access::VisibilitySnapshot GetSceneVisibility() const override {
    return sceneVisibilityProvider_ ? sceneVisibilityProvider_() : nullptr;
  }

  using ItemType = Viewer3DItemType;
  using VisibleSet = Viewer3DVisibleSet;
  using ViewFrustumSnapshot = Viewer3DViewFrustumSnapshot;
  using BoundingBox = Viewer3DBoundingBox;
  using HoverPickTarget = viewer3d::picking::Target;

  Viewer3DController();
  ~Viewer3DController();

  void InitializeGL();
  void Update();
  void UpdateResourcesIfDirty(bool progressive = false, bool deferBounds = false);
  void SynchronizeResourceBounds();
  void ResumeResourceSync();
  viewer3d::resources::ResourceLoadProgress GetResourceLoadProgress() const;
  bool PreparePendingRenderMeshes();
  void UpdateFrameStateLightweight();
  bool FinishPresentedFrame(bool navigating);
  void PrepareForSceneReplacement();
  void CompleteSceneReplacement();
  void MarkSceneTransformsDirty();
  void MarkResourceSyncPending();
  bool IsResourceSyncPending() const;
  bool ConsumeResourceSyncPending();
  void ResetDebugPerFrameCounters();
  void RefreshModelDetailPreferences();
  int GetDebugUpdateResourcesCallsPerFrame() const;

  void RenderScene(bool wireframe, Viewer2DRenderMode mode,
                   bool previewingTransforms, bool showFocusLines = false);
  void RenderScene(bool wireframe = false,
                   Viewer2DRenderMode mode = Viewer2DRenderMode::White,
                   Viewer2DView view = Viewer2DView::Top, bool showGrid = true,
                   int gridStyle = 0, float gridR = 0.35f, float gridG = 0.35f,
                   float gridB = 0.35f, bool gridOnTop = false,
                   bool is2DViewer = false,
                   bool preferPerastageSvgSymbolsForLayouts = false,
                   bool previewingTransforms = false, bool showFocusLines = false);

  const perastage::focus::Pose *InspectFixturePose(const Fixture &fixture) const;
  void SetDarkMode(bool enabled);
  void SetInteracting(bool interacting);
  void SetCameraMoving(bool moving);
  bool IsCameraMoving() const override;
  void SetSelectionOutlineEnabled(bool enabled);

  void SetHighlightUuid(const std::string &uuid);
  void SetSelectedUuids(const std::vector<std::string> &uuids);
  void SetSelectedUuids(const std::vector<std::string> &uuids,
                        const std::vector<std::string> &primaryUuids);

  void DrawFixtureLabels(int width, int height,
                         const std::unordered_set<std::string> *provisionalFixtures = nullptr);
  void DrawTrussLabels(int width, int height);
  void DrawSceneObjectLabels(int width, int height);
  void DrawAllFixtureLabels(int width, int height, Viewer2DView view,
                            float zoom = 1.0f,
                            bool interactiveLabelMode = false,
                            const std::unordered_set<std::string> *provisionalFixtures = nullptr);
  void DrawOverlayTextLabels(const std::vector<OverlayTextLabel> &labels,
                             bool darkMode, bool outline = true);

  bool GetFixtureLabelAt(int mouseX, int mouseY, int width, int height,
                         wxString &outLabel, wxPoint &outPos,
                         std::string *outUuid = nullptr,
                         bool confirmDepth = false);
  bool GetTrussLabelAt(int mouseX, int mouseY, int width, int height,
                       wxString &outLabel, wxPoint &outPos,
                       std::string *outUuid = nullptr,
                       bool confirmDepth = false);
  bool GetSceneObjectLabelAt(int mouseX, int mouseY, int width, int height,
                             wxString &outLabel, wxPoint &outPos,
                             std::string *outUuid = nullptr,
                             bool confirmDepth = false,
                             viewport_interaction_scope::SceneObjectScope scope =
                                 viewport_interaction_scope::SceneObjectScope::All);
  bool GetHoverUuidAt(int mouseX, int mouseY, int width, int height,
                      HoverPickTarget target, std::string &outUuid, bool confirmDepth,
                      viewport_interaction_scope::SceneObjectScope scope, bool crossTable);
  bool GetPickUuidAt(int mouseX, int mouseY, int width, int height,
                     const std::unordered_set<std::string> &hiddenLayers,
                     std::string &outUuid);
  size_t GetSceneVersionSnapshot() const;

  const VisibleSet &
  GetVisibleSet(const ViewFrustumSnapshot &frustum,
                const std::unordered_set<std::string> &hiddenLayers,
                bool useFrustumCulling, float minPixels) const override;

  void RebuildVisibleSetCache();
  std::vector<selection::ProjectedHit> GetFixturesInScreenRect(int x1, int y1, int x2,
                                                   int y2, int width,
                                                   int height) const;
  std::vector<selection::ProjectedHit> GetTrussesInScreenRect(int x1, int y1, int x2,
                                                  int y2, int width,
                                                  int height) const;
  std::vector<selection::ProjectedHit> GetSceneObjectsInScreenRect(int x1, int y1, int x2,
                                                       int y2, int width,
                                                       int height,
      viewport_interaction_scope::SceneObjectScope scope =
                                 viewport_interaction_scope::SceneObjectScope::All) const;

  void SetLayerColor(const std::string &layer, const std::string &hex);
  static std::string
  BuildFixtureTypeAutoColorHex(const std::string &fixtureTypeKey);
  std::shared_ptr<const SymbolDefinitionSnapshot>
  GetBottomSymbolCacheSnapshot() const;
  void ClearBottomSymbolCache();
  bool IsLayoutCapture() const { return m_layoutCapture != nullptr; }
  void SetLayoutCapture(const viewer3d::layout::Capture *capture) {
    m_layoutCapture = capture;
  }
  SymbolCache &LayoutCaptureSymbols() { return m_bottomSymbolCache; }

  void SetCaptureCanvas(ICanvas2D *canvas, Viewer2DView view,
                        bool includeGrid = true,
                        bool useSymbolInstancing = false,
                        bool legendGeometry = false);
  bool IsCapturingLegendGeometry() const;
  void EnsureMeshGpuBuffers(Mesh &mesh);
  const Mesh &ResolveRenderMesh(const Mesh &source, bool authored,
                                bool navigating = false);
  void ClearRuntimeMeshes();
  void
  SetForceBottomViewForTopFixturesOverride(const std::optional<bool> &value);
  void SetSymbolCaptureRenderProfileOverride(const std::optional<bool> &value);
  void SetSymbolCaptureIncludeCoplanarEdgesOverride(
      const std::optional<bool> &value);
  std::optional<bool> GetForceBottomViewForTopFixturesOverride() const;
  std::optional<bool> GetSymbolCaptureRenderProfileOverride() const override;

private:
  SceneVisibilityProvider sceneVisibilityProvider_;
  std::shared_ptr<const viewer2d::FixtureLabelPresentationContext> m_fixtureLabelPresentation;
  struct Impl;
  std::unique_ptr<Impl> m_impl;

  // Legacy private aliases kept for friend render passes that still access
  // controller internals directly. They reference Impl-owned state so there is
  // a single source of truth while preserving decoupled heavy storage.
  ResourceSyncState &m_resourceSyncState;
  std::unordered_map<std::string, BoundingBox> &m_fixtureBounds;
  std::unordered_map<std::string, BoundingBox> &m_trussBounds;
  std::unordered_map<std::string, BoundingBox> &m_objectBounds;
  std::string &m_highlightUuid;
  std::unordered_set<std::string> &m_groupHighlightUuids;
  std::unordered_set<std::string> &m_selectedUuids;
  std::unordered_set<std::string> &m_primarySelectedUuids;
  ICanvas2D *&m_captureCanvas;
  Viewer2DView &m_captureView;
  bool &m_captureIncludeGrid;
  bool &m_captureOnly;
  bool &m_captureUseSymbols;
  SymbolCache &m_bottomSymbolCache;
  const viewer3d::layout::Capture *m_layoutCapture = nullptr;

  const VisibleSet &PrepareRenderFrame(const RenderFrameContext &context,
                                       ViewFrustumSnapshot &frustum);
  void RenderOpaqueFrame(const RenderFrameContext &context,
                         const VisibleSet &visibleSet);
  void RenderOverlayFrame(const RenderFrameContext &context,
                          const VisibleSet &visibleSet);
  void FinalizeRenderFrame();
  bool BeginSketchPostProcess();
  void CompleteSketchPostProcess();
  void SetSketchBasePassActive(bool active);

  void DrawCube(float size = 0.2f, float r = 1.0f, float g = 1.0f,
                float b = 1.0f);
  void DrawWireframeCube(
      float size = 0.3f, float r = 1.0f, float g = 1.0f, float b = 0.0f,
      Viewer2DRenderMode mode = Viewer2DRenderMode::White,
      const std::function<std::array<float, 3>(const std::array<float, 3> &)>
          &captureTransform = {},
      float lineWidthOverride = -1.0f, bool recordCapture = true);
  void DrawWireframeBox(
      float length, float height, float width, float r = 1.0f, float g = 1.0f,
      float b = 1.0f, bool highlight = false, bool groupHighlight = false,
      bool selected = false, bool wireframe = false,
      Viewer2DRenderMode mode = Viewer2DRenderMode::White,
      const std::function<std::array<float, 3>(const std::array<float, 3> &)>
          &captureTransform = {});
  void DrawMeshWithOutline(
      const Mesh &mesh, float r = 1.0f, float g = 1.0f, float b = 1.0f,
      float scale = RENDER_SCALE, bool highlight = false,
      bool groupHighlight = false, bool selected = false, float cx = 0.0f,
      float cy = 0.0f, float cz = 0.0f, bool wireframe = false,
      Viewer2DRenderMode mode = Viewer2DRenderMode::White,
      const std::function<std::array<float, 3>(const std::array<float, 3> &)>
          &captureTransform = {},
      bool unlit = false, const float *modelMatrix = nullptr,
      bool disableDepthBias = false, bool standardSelectionStyle = false);
  void DrawMeshWireframe(
      const Mesh &mesh, float scale = RENDER_SCALE,
      const std::function<std::array<float, 3>(const std::array<float, 3> &)>
          &captureTransform = {});
  void DrawCubeWithOutline(
      float size = 0.2f, float r = 1.0f, float g = 1.0f, float b = 1.0f,
      bool highlight = false, bool groupHighlight = false,
      bool selected = false, float cx = 0.0f, float cy = 0.0f, float cz = 0.0f,
      bool wireframe = false,
      Viewer2DRenderMode mode = Viewer2DRenderMode::White,
      const std::function<std::array<float, 3>(const std::array<float, 3> &)>
          &captureTransform = {});
  void ApplyTransform(const float matrix[16], bool scaleTranslation = true);
  void DrawGrid(int style, float r, float g, float b,
                Viewer2DView view = Viewer2DView::Top);
  void DrawAxes();
  void SetupBasicLighting(bool ambientOcclusionEnabled,
                          float ambientOcclusionStrength, bool whiteModelStyle);
  void SetupMaterialFromRGB(float r, float g, float b);
  void SetGLColor(float r, float g, float b) const override;
  std::array<float, 3> AdjustColor(float r, float g, float b) const;
  std::array<float, 2> ProjectToCanvas(const std::array<float, 3> &p) const;
  void RecordLine(const std::array<float, 3> &a, const std::array<float, 3> &b,
                  const CanvasStroke &stroke) const override;
  void RecordPolyline(const std::vector<std::array<float, 3>> &points,
                      const CanvasStroke &stroke) const;
  void RecordPolygon(const std::vector<std::array<float, 3>> &points,
                     const CanvasStroke &stroke,
                     const CanvasFill *fill) const override;
  void RecordText(float x, float y, const std::string &text,
                  const CanvasTextStyle &style) const override;
  PickReadResult ReadPickUuidAtDetailed(
      int mouseX, int mouseY, int width, int height,
      const std::unordered_set<std::string> &hiddenLayers,
      std::string &outUuid, viewer3d::picking::PickScope filter = {}) override;
  bool ReadPickUuidAt(int mouseX, int mouseY, int width, int height,
                      const std::unordered_set<std::string> &hiddenLayers,
                      std::string &outUuid) override;
  void SetupMeshBuffers(Mesh &mesh);
  void ReleaseMeshBuffers(Mesh &mesh);
  void DrawMesh(const Mesh &mesh, float scale = RENDER_SCALE,
                const float *modelMatrix = nullptr);


  bool TryBuildVisibleSet(const ViewFrustumSnapshot &frustum,
                          bool useFrustumCulling, float minPixels,
                          const VisibleSet &layerVisibleCandidates,
                          VisibleSet &out) const;
  bool
  EnsureBoundsComputed(const std::string &uuid, ItemType type,
                       const std::unordered_set<std::string> &hiddenLayers);
  bool IsSymbolCaptureRenderProfileEnabled(Viewer2DRenderMode mode) const;

  bool IsInteracting() const override;
  bool UseAdaptiveLineProfile() const override;
  bool SkipOutlinesForCurrentFrame() const override;
  bool IsSelectionOutlineEnabled2D() const override;
  bool IsUuidHighlighted(const std::string &uuid) const override;
  bool IsUuidGroupHighlighted(const std::string &uuid) const override;
  bool IsUuidSelected(const std::string &uuid) const override;
  bool IsCaptureOnly() const override;
  ICanvas2D *GetCaptureCanvas() const override;
  bool CaptureIncludesGrid() const override;
  bool IsWhiteModelStyleEnabled() const override;
  bool IsSketchRenderStyleEnabled() const override;
  bool IsSketchBasePassActive() const override;
  bool IsPureWhiteRenderStyleEnabled() const override;
  bool IsTexturedRenderStyleEnabled() const override;

  void ApplyHighlightUuid(const std::string &uuid) override;
  void ReplaceSelectedUuids(const std::vector<std::string> &uuids) override;
  void ReplaceSelectedUuids(const std::vector<std::string> &uuids,
                            const std::vector<std::string> &primaryUuids);
  const BoundingBox *FindFixtureBounds(const std::string &uuid) const override;
  const BoundingBox *FindTrussBounds(const std::string &uuid) const override;
  const BoundingBox *FindObjectBounds(const std::string &uuid) const override;
  const std::string &GetHighlightUuid() const override;
  const std::unordered_set<std::string> &GetSelectedUuids() const override;
  const std::unordered_map<std::string, BoundingBox> &
  GetFixtureBoundsMap() const override;
  const std::unordered_map<std::string, BoundingBox> &
  GetTrussBoundsMap() const override;
  const std::unordered_map<std::string, BoundingBox> &
  GetObjectBoundsMap() const override;
  NVGcontext *GetNanoVGContext() const override;
  int GetLabelFont() const override;
  int GetLabelBoldFont() const override;
  bool IsDarkMode() const override;

  ResourceSyncState &GetResourceSyncState() override;
  std::unordered_map<std::string, BoundingBox> &GetModelBounds() override;
  std::unordered_map<std::string, BoundingBox> &GetFixtureBounds() override;
  std::unordered_map<std::string, BoundingBox> &GetTrussBounds() override;
  std::unordered_map<std::string, BoundingBox> &GetObjectBounds() override;
  size_t GetSceneVersion() const override;
  const std::vector<const std::pair<const std::string, Fixture> *> &
  GetSortedFixtures() const override;
  const std::vector<const std::pair<const std::string, Truss> *> &
  GetSortedTrusses() const override;
  const std::vector<const std::pair<const std::string, SceneObject> *> &
  GetSortedObjects() const override;
  std::mutex &GetSortedListsMutex() const override;
  VisibleSet &GetCachedVisibleSet() const override;
  VisibleSet &GetCachedLayerVisibleCandidates() const override;
  size_t &GetLayerVisibleCandidatesSceneVersion() const override;
  std::unordered_set<std::string> &
  GetLayerVisibleCandidatesHiddenLayers() const override;
  std::unordered_set<std::string> &
  GetLayerVisibleCandidatesHiddenFixtureTypes() const override;
  size_t &GetLayerVisibleCandidatesRevision() const override;
  size_t &GetVisibleSetLayerCandidatesRevision() const override;
  bool &GetVisibleSetFrustumCulling() const override;
  float &GetVisibleSetMinPixels() const override;
  std::array<int, 4> &GetVisibleSetViewport() const override;
  std::array<double, 16> &GetVisibleSetModel() const override;
  std::array<double, 16> &GetVisibleSetProjection() const override;
  bool &GetVisibleSetIs2DViewer() const override;
  Viewer2DView &GetVisibleSetView() const override;

  friend class OpaqueFixturePass;
  friend class OpaqueTrussPass;
  friend class OpaqueObjectPass;
  friend class SelectionOverlayPass;
  friend class IdPickPass;
  friend class RenderPipeline;
  friend void DrawFixtureFocusLines(Viewer3DController &, const RenderFrameContext &,
                                    const Viewer3DVisibleSet &);
};
