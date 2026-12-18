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
#pragma once
#include <unordered_set>
#include "layout_preview_schedule.h"
#include "layout_render_profiler.h"
#include "layouts/LegendContent.h"
#include "mouse_capture_ownership.h"

#include "LayoutCollection.h"
#include "canvas2d.h"
#include "configservices.h"
#include "layout_2d_view_rasterizer.h"
#include "layout_viewer_interaction_session.h"
#include "layout_viewer_group_gesture.h"
#include "layout_viewer_selection_state.h"
#include "layout_viewer_viewport_state.h"
#include "symbolcache.h"
#include "viewer2dpanel.h"
#include "viewer2dstate.h"
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <wx/glcanvas.h>
#include <wx/wx.h>

wxDECLARE_EVENT(EVT_LAYOUT_VIEW_EDIT, wxCommandEvent);
wxDECLARE_EVENT(EVT_LAYOUT_RENDER_READY, wxCommandEvent);

namespace gui { class LegendPreview; }
class Viewer2DOffscreenRenderer;
namespace startup {
struct Metrics;
}

class LayoutViewerPanel : public wxGLCanvas {
public:
  explicit LayoutViewerPanel(wxWindow *parent);
  ~LayoutViewerPanel();

  void SetGridStep(double mm) { currentLayout.gridStepMm = mm; }
  void SetSnapToGrid(bool enabled) { snapToGrid_ = enabled; }
  void SetLayoutDefinition(const layouts::LayoutDefinition &layout);
  void RequestFitToViewport();
  void ResetPreviewCachesForProjectLoad();
  layouts::Layout2DViewDefinition *GetEditableView();
  const layouts::Layout2DViewDefinition *GetEditableView() const;
  bool DeleteSelectedElement();
  void SelectScaleAnnotation(int id);
  size_t SelectedElementCount() const { return selectionState_.Ordered().size(); }
  const std::vector<layouts::LayoutElementRef> &SelectedElements() const { return selectionState_.Ordered(); }
  void SetLayoutSelectionHandler(std::function<void()> handler) {
    selectionState_.SetChangeHandler(std::move(handler));
  }
  bool EditSelectedProperties();
  void ApplyInspectorSnapshot(const layouts::LayoutDefinition &page, bool overlayOnly);
  void StackSelectedElement(bool toFront);
  bool AlignSelectedElements(alignment::Reference reference,
      alignment::Operation operation, bool origins = false);

  void RefreshLegendData();
  void RefreshAfterSelectionOnlyUpdate();
  void RefreshAfterSceneContentUpdate();
  void RefreshAfterFixtureSymbolUpdate();
  void RefreshAutomaticSymbols(const std::unordered_set<std::string> &fixtureIds);
  void RefreshAfterFixtureLabelUpdate();
  void RefreshEditedViewById(int viewId);
  std::vector<ProjectSession::ArchiveResource>
  CollectPersistentViewCacheResources(
      const project_cache::ValidationContext &validationContext) const;
  void LoadPersistentViewCache(
      const std::vector<ProjectSession::ArchiveResource> &resources,
      const project_cache::ValidationContext &validationContext);
  void SetStartupMetrics(std::shared_ptr<startup::Metrics> metrics);

private:
  using LegendItem = layouts::LegendResolvedItem;

  struct ViewCache {
    int captureVersion = -1;
    bool captureInProgress = false;
    bool hasCapture = false;
    CommandBuffer buffer;
    Viewer2DViewState viewState;
    viewer2d::Viewer2DState renderState;
    bool hasRenderState = false;
    size_t captureContentHash = 0;
    bool hasCaptureContentHash = false;
    std::shared_ptr<const SymbolDefinitionSnapshot> symbols;
    unsigned int texture = 0;
    unsigned int pixelUnpackPbo = 0;
    size_t pboBytes = 0;
    wxSize textureSize{0, 0};
    double renderZoom = 0.0;
    bool renderDirty = true;
    size_t contentHash = 0;
    std::vector<unsigned char> persistentRgba;
    wxSize persistentRgbaSize{0, 0};
    double persistentRgbaRenderZoom = 0.0;
    size_t persistentRgbaContentHash = 0;
    bool hasLastRenderFailure = false;
    std::string lastRenderFailureMessage;
    gui::layoutraster::Layout2DViewRasterFailureReason lastRenderFailureReason =
        gui::layoutraster::Layout2DViewRasterFailureReason::None;
    size_t lastLoggedFailureContentHash = 0;
    std::string lastLoggedFailureMessage;
  };

  struct PersistentRasterSnapshot {
    std::vector<unsigned char> rgba;
    wxSize size{0, 0};
    double renderZoom = 0.0;
    size_t contentHash = 0;

    // Reports whether this snapshot owns a complete RGBA image.
    bool IsValid() const {
      if (size.GetWidth() <= 0 || size.GetHeight() <= 0 || renderZoom <= 0.0 ||
          contentHash == 0)
        return false;
      const size_t width = static_cast<size_t>(size.GetWidth());
      const size_t height = static_cast<size_t>(size.GetHeight());
      return height <= std::numeric_limits<size_t>::max() / width / 4 &&
             rgba.size() == width * height * 4;
    }
  };

  struct LegendCache {
    std::shared_ptr<gui::LegendPreview> preview;
    bool drafting = false;
    bool draftAttempted = false;
    PersistentRasterSnapshot draft;
    size_t previewHash = 0;
    wxSize logical, uploadedLogical;
    wxImage converting;
    std::vector<unsigned char> converted;
    double conversionZoom = 0;
    int nextRow = 0;
    void InvalidateResources() {
      draftAttempted = false;
      draft = {};
      preview.reset();
      symbols.reset();
      converting = {};
      converted.clear();
      persistentRaster = {};
      contentHash = 0;
      renderDirty = true;
    }
    unsigned int texture = 0;
    unsigned int pixelUnpackPbo = 0;
    size_t pboBytes = 0;
    wxSize textureSize{0, 0};
    double renderZoom = 0.0;
    bool renderDirty = true;
    size_t contentHash = 0;
    std::shared_ptr<const SymbolDefinitionSnapshot> symbols;
    PersistentRasterSnapshot persistentRaster;
  };

  struct EventTableCache {
    unsigned int texture = 0;
    unsigned int pixelUnpackPbo = 0;
    size_t pboBytes = 0;
    wxSize textureSize{0, 0};
    double renderZoom = 0.0;
    bool renderDirty = true;
    size_t contentHash = 0;
  };

  struct TextCache {
    unsigned int texture = 0;
    unsigned int pixelUnpackPbo = 0;
    size_t pboBytes = 0;
    wxSize textureSize{0, 0};
    double renderZoom = 0.0;
    bool renderDirty = true;
    size_t contentHash = 0;
  };

  struct ImageCache {
    unsigned int texture = 0;
    unsigned int pixelUnpackPbo = 0;
    size_t pboBytes = 0;
    wxSize textureSize{0, 0};
    double renderZoom = 0.0;
    bool renderDirty = true;
    size_t contentHash = 0;
    wxImage sourceImage;
    std::string sourceImagePath;
    std::uintmax_t sourceFileSize = 0;
    std::int64_t sourceWriteTime = 0;
    bool hasSourceImage = false;
    bool hasSourceFileState = false;
  };

  void NotifyRenderReady();
  void OnPaint(wxPaintEvent &event);
  void OnSize(wxSizeEvent &event);
  void OnLeftDown(wxMouseEvent &event);
  void OnLeftUp(wxMouseEvent &event);
  void OnLeftDClick(wxMouseEvent &event);
  void OnMouseMove(wxMouseEvent &event);
  void OnMouseWheel(wxMouseEvent &event);
  void OnCaptureLost(wxMouseCaptureLostEvent &event);
  void OnRightUp(wxMouseEvent &event);
  void OnKeyDown(wxKeyEvent &event);
  void OnShow(wxShowEvent &event);
  void OnEditView(wxCommandEvent &event);
  void OnDeleteView(wxCommandEvent &event);
  void OnToggleViewFrame(wxCommandEvent &event);
  void OnEditLegend(wxCommandEvent &event);
  void OnDeleteLegend(wxCommandEvent &event);
  void OnEditEventTable(wxCommandEvent &event);
  void OnDeleteEventTable(wxCommandEvent &event);
  void OnEditText(wxCommandEvent &event);
  void OnDeleteText(wxCommandEvent &event);
  void OnToggleTextFrame(wxCommandEvent &event);
  void OnToggleTextTransparentBackground(wxCommandEvent &event);
  void OnEditImage(wxCommandEvent &event);
  void OnDeleteImage(wxCommandEvent &event);
  void OnBringToFront(wxCommandEvent &event);
  void OnSendToBack(wxCommandEvent &event);

  void DrawScaleAnnotation(int id);
  void RemoveStaleScaleTextures();
  void AppendDuplicateContent(wxMenu &menu);
  void DrawSelectionHandles(const wxRect &frameRect) const;
  void DrawElementOutline(const wxRect &frameRect,
                          const layouts::LayoutElementAppearance &appearance,
                          bool visible, bool selected) const;
  bool CaptureViewForPreview(const layouts::Layout2DViewDefinition &view,
                             Viewer2DPanel *capturePanel,
                             Viewer2DOffscreenRenderer *offscreenRenderer,
                             size_t viewContentHash);
  bool DrawViewElement(const layouts::Layout2DViewDefinition &view, int activeViewId);
  void DrawLegendElement(const layouts::LayoutLegendDefinition &legend,
                         int activeLegendId);
  void DrawEventTableElement(const layouts::LayoutEventTableDefinition &table);
  void DrawTextElement(const layouts::LayoutTextDefinition &text,
                       int activeTextId);
  void DrawImageElement(const layouts::LayoutImageDefinition &image,
                        int activeImageId);
  void DrawDeferredResizeOverlay();
  void DrawLoadingOverlay(const wxSize &size);
  void EnsureLoadingTextTexture();
  void ClearLoadingTextTexture();

  void ResetViewToFit();
  bool IsViewportReadyForAutomaticFit() const;
  bool TryCompletePendingFitToViewport();
  void SchedulePendingFitToViewport();
  wxRect GetPageRect() const;
  layouts::ViewportFramePoints GetDisplayedFrame(gui::layoutselection::LayoutElementRef element,
      const layouts::Layout2DViewFrame &fallback) const;
  bool GetFrameRect(const layouts::ViewportFramePoints &frame, wxRect &rect) const;
  wxSize GetFrameSizeForZoom(const layouts::ViewportFramePoints &frame, double zoom) const;
  bool GetFrameRect(const layouts::Layout2DViewFrame &frame,
                    wxRect &rect) const;
  wxSize GetFrameSizeForZoom(const layouts::Layout2DViewFrame &frame,
                             double targetZoom) const;
  double GetRenderZoom() const;
  bool ShouldRebuildCacheForRenderZoom(double cachedRenderZoom,
                                       double targetRenderZoom) const;
  void UpdateFrame(const layouts::Layout2DViewFrame &frame,
                   bool updatePosition);
  void UpdateLegendFrame(const layouts::Layout2DViewFrame &frame,
                         bool updatePosition);
  void UpdateEventTableFrame(const layouts::Layout2DViewFrame &frame,
                             bool updatePosition);
  void UpdateTextFrame(const layouts::Layout2DViewFrame &frame,
                       bool updatePosition);
  void UpdateImageFrame(const layouts::Layout2DViewFrame &frame,
                        bool updatePosition);
  void ApplyFrameUpdateToSelection(const layouts::Layout2DViewFrame &frame,
                                   bool updatePosition);
  void CommitPendingFrameUpdate();
  void CancelFrameGesture();
  void ReloadDocumentPlacement();
  void DrawDocumentSelection() const;
  std::vector<gui::layoutselection::SelectionFrame> SelectionFrames();
  std::optional<layouts::LayoutElementRef> HitElement(const wxPoint &pos);
  bool HandleSelectionDown(wxMouseEvent &event, const wxPoint &pos);
  bool HandleSelectionUp(const wxPoint &pos);
  bool HandleSelectionMotion(wxMouseEvent &event, const wxPoint &pos);

  bool InitGL();
  bool RebuildCachedTexture(bool &legendPending);
  void ClearCachedTexture();
  void ClearCachedTexture(ViewCache &cache);
  void ClearCachedTexture(LegendCache &cache);
  void ClearCachedTexture(EventTableCache &cache);
  void ClearCachedTexture(TextCache &cache);
  void ClearCachedTexture(ImageCache &cache);
  bool HasDirtyRenderCaches() const;
  bool NeedsRenderRebuild() const;
  bool NeedsViewSceneCapture() const;
  bool ShouldDeferMissingElementTexture(bool cacheRenderDirty,
                                        unsigned int texture,
                                        const wxSize &textureSize,
                                        const wxSize &renderSize) const;
  void RequestRenderRebuild();
  void CheckTypographyRefresh();
  std::string typographySignature_;
  void InvalidateViewCacheForSceneContent(ViewCache &cache);
  void InvalidateRenderIfFrameChanged(bool includeSceneContent = true,
                                      bool resolutionOnly = false);
  size_t ComputeSceneContentHash() const;
  size_t HashViewContent(const layouts::Layout2DViewDefinition &view) const;
  void OnLoadingTimer(wxTimerEvent &event);
  void OnRenderDelayTimer(wxTimerEvent &event);
  void ProcessDeferredRenderRebuild();
  bool AreTexturesReady() const;
  void EmitEditViewRequest();
  bool SelectElementAtPosition(const wxPoint &pos);
  bool GetElementFrame(gui::layoutselection::LayoutElementRef element,
                       layouts::Layout2DViewFrame &frame) const;
  bool GetViewFrameById(int viewId,
                        layouts::Layout2DViewFrame &frame) const;
  bool GetLegendFrameById(int legendId,
                          layouts::Layout2DViewFrame &frame) const;
  bool GetEventTableFrameById(int tableId,
                              layouts::Layout2DViewFrame &frame) const;
  bool GetTextFrameById(int textId, layouts::Layout2DViewFrame &frame) const;
  bool GetImageFrameById(int imageId, layouts::Layout2DViewFrame &frame) const;
  const layouts::LayoutLegendDefinition *GetSelectedLegend() const;
  layouts::LayoutLegendDefinition *GetSelectedLegend();
  const layouts::LayoutEventTableDefinition *GetSelectedEventTable() const;
  layouts::LayoutEventTableDefinition *GetSelectedEventTable();
  const layouts::LayoutTextDefinition *GetSelectedText() const;
  layouts::LayoutTextDefinition *GetSelectedText();
  const layouts::LayoutImageDefinition *GetSelectedImage() const;
  layouts::LayoutImageDefinition *GetSelectedImage();
  bool GetSelectedFrame(layouts::Layout2DViewFrame &frame) const;
  ViewCache &GetViewCache(int viewId);
  LegendCache &GetLegendCache(int legendId);
  EventTableCache &GetEventTableCache(int tableId);
  TextCache &GetTextCache(int textId);
  ImageCache &GetImageCache(int imageId);
  struct LegendPopulation;
  const LegendPopulation &LegendSnapshot(const layouts::LayoutLegendDefinition &legend) const;
  const std::vector<LegendItem> &BuildLegendItems(
      const layouts::LayoutLegendDefinition *legend = nullptr) const;
  size_t HashLegendItems(
      const std::vector<LegendItem> &items,
      const layouts::LayoutLegendDefinition *legend = nullptr) const;
  size_t
  ComputeLegendContentHash(const layouts::LayoutLegendDefinition &legend) const;
  void EnsureLegendDataCurrentForCacheValidation();
  bool AdvanceLegendRaster(LegendCache &cache, const layouts::LayoutLegendDefinition &legend,
      wxSize size, double zoom, const LegendPopulation &population,
      gui::layoutperf::LayoutRenderProfiler &profiler);
  size_t
  HashEventTableFields(const layouts::LayoutEventTableDefinition &table) const;
  wxImage
  BuildEventTableImage(const wxSize &size, const wxSize &logicalSize,
                       double renderZoom,
                       const layouts::LayoutEventTableDefinition &table) const;
  size_t HashTextContent(const layouts::LayoutTextDefinition &text) const;
  size_t HashImageContent(const layouts::LayoutImageDefinition &image) const;
  void ClearCachedImageSource(ImageCache &cache);
  bool EnsureCachedImageSource(const layouts::LayoutImageDefinition &image,
                               ImageCache &cache);
  void HydratePendingPersistentViewCache();
  wxImage BuildTextImage(const wxSize &size, const wxSize &logicalSize,
                         double renderZoom,
                         const layouts::LayoutTextDefinition &text) const;

  using FrameDragMode = gui::layoutinteraction::FrameDragMode;
  wxCursor CursorForMode(FrameDragMode mode) const;

  using LayoutElementKind = gui::layoutselection::LayoutElementKind;
  using ZOrderedElement = gui::layoutselection::ZOrderedElement;

  struct SelectionIndexCache {
    bool dirty = true;
    std::vector<ZOrderedElement> zOrderedElements;
    std::unordered_map<int, const layouts::Layout2DViewDefinition *> viewById;
    std::unordered_map<int, const layouts::LayoutLegendDefinition *> legendById;
    std::unordered_map<int, const layouts::LayoutEventTableDefinition *>
        eventTableById;
    std::unordered_map<int, const layouts::LayoutTextDefinition *> textById;
    std::unordered_map<int, const layouts::LayoutImageDefinition *> imageById;
  };

  void InvalidateSelectionIndexCache();
  void EnsureSelectionIndexCache();
  std::vector<ZOrderedElement> BuildZOrderedElements() const;
  gui::layoutselection::ElementRefsByKind BuildElementIdsByKind() const;
  bool IsLayoutEmpty() const;

  static constexpr double kLegendContentScale = 0.7;
  static constexpr double kLegendFontScale = (2.0 / 3.0) * kLegendContentScale;

  layouts::LayoutDefinition currentLayout;
  gui::layoutviewport::LayoutViewerViewportState viewportState_;
  gui::layoutinteraction::LayoutViewerInteractionSession interactionSession_;
  bool snapToGrid_ = false;
  gui::layoutinteraction::LayoutViewerGroupGesture groupGesture_;
  std::optional<layouts::LayoutElementRef> groupClick_;
  std::optional<wxPoint> marqueeStart_;
  wxPoint marqueeEnd_;

  ui::MouseCaptureOwner mouseCapture_{*this, "LayoutViewerPanel"};
  int layoutVersion = 0;
  int viewRenderVersion = 0;
  bool captureInProgress = false;
  gui::layoutselection::LayoutViewerSelectionState selectionState_;
  wxGLContext *glContext_ = nullptr;
  bool glInitialized_ = false;
  bool isReadyToRender_ = false;
  bool renderDirty = true;
  double lastRenderZoom = 0.0;
  double lastPageWidthPt = 0.0;
  double lastPageHeightPt = 0.0;
  size_t lastSceneContentHash = 0;
  bool hasSceneContentHash = false;
  struct PreviewKey {
    int viewId, layout, scene;
    size_t hash, epoch, revision;
    double zoom;
    wxSize size;
  };
  std::optional<PreviewKey> pendingPreview_;
  std::shared_ptr<const int> readback_;
  gui::layoutpreview::Schedule previewSchedule_;
  bool PollViewportReadback(gui::layoutperf::LayoutRenderProfiler &profiler);
  bool PreviewGestureActive() const;
  void DeferZoomRefinement();
  bool renderPending = false;
  bool isLoading = false;
  bool loadingRequested = false;
  wxTimer loadingTimer_;
  wxTimer renderDelayTimer_;
  unsigned int loadingTextTexture_ = 0;
  wxSize loadingTextTextureSize_{0, 0};
  std::string pendingPersistentViewCacheJson_;
  std::unordered_map<std::string, std::vector<unsigned char>>
      pendingPersistentViewCacheRasters_;
  project_cache::ValidationContext pendingCacheValidationContext_;
  std::shared_ptr<startup::Metrics> startupMetrics_;
  std::optional<std::chrono::steady_clock::time_point> renderQueuedAt_;
  bool initialRenderScheduled_ = false;
  std::unordered_map<int, ViewCache> viewCaches_;
  std::shared_ptr<const SymbolDefinitionSnapshot> legendFallback_;
  std::unordered_map<int, LegendCache> legendCaches_;
  std::unordered_map<int, EventTableCache> eventTableCaches_;
  struct ScaleTexture {
    TextCache raster;
    layouts::LayoutScaleAnnotation item;
    layouts::ViewportFramePoints frame;
    double denominator = 0;
    int status = -1;
    Units::DistanceUnitSystem units = Units::DistanceUnitSystem::Metric;
  };
  std::unordered_map<int, ScaleTexture> scaleTextures_;
  std::unordered_map<int, TextCache> textCaches_;
  std::unordered_map<int, ImageCache> imageCaches_;
  struct LegendPopulation {
    size_t epoch = 0, revision = 0, hash = 0;
    std::optional<layouts::LayoutContentFilter> filter;
    layouts::LayoutLegendDefinition definition;
    std::shared_ptr<const std::vector<layouts::LegendSourceItem>> population;
    std::vector<LegendItem> items;
  };
  mutable std::unordered_map<int, LegendPopulation> legendPopulations_;
  std::vector<LegendItem> legendItems_;
  size_t legendDataHash = 0;
  bool legendDataDirty_ = true;
  bool deferredFitToViewportScheduled_ = false;
  bool pendingFrameCommit_ = false;
  SelectionIndexCache selectionIndexCache_;

  wxDECLARE_EVENT_TABLE();
};
