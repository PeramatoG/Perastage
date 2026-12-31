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
#include "layouts/LayoutContentJson.h"
#include "layouts/LayoutVisibility.h"
#include "FixtureLabelPresentationSerialization.h"
#include "fixture_label_composition.h"
#include "fixture_identifier_values.h"
#include "projectutils.h"
#include "LayoutManager.h"
#include "layoutviewerpanel.h"
#include "layout_view_raster_policy.h"

#include <functional>

#include "configmanager.h"
#include "../viewer_common/dimension_snapshot.h"
#include "guiconfigservices.h"
#include "symbols/project_fixture_symbol_runtime.h"

namespace {
constexpr int kLayoutFixtureSymbolProjectionVersion = 2;
// Mixes a value into an aggregate hash seed.
void HashCombine(size_t &seed, size_t value) {
  seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

// Mixes a floating-point value into an aggregate hash seed.
void HashCombineFloat(size_t &seed, float value) {
  HashCombine(seed, std::hash<float>{}(value));
}

// Hashes a transform matrix for scene-content change detection.
size_t HashMatrixValue(const Matrix &matrix) {
  size_t hash = 0;
  HashCombineFloat(hash, matrix.u[0]);
  HashCombineFloat(hash, matrix.u[1]);
  HashCombineFloat(hash, matrix.u[2]);
  HashCombineFloat(hash, matrix.v[0]);
  HashCombineFloat(hash, matrix.v[1]);
  HashCombineFloat(hash, matrix.v[2]);
  HashCombineFloat(hash, matrix.w[0]);
  HashCombineFloat(hash, matrix.w[1]);
  HashCombineFloat(hash, matrix.w[2]);
  HashCombineFloat(hash, matrix.o[0]);
  HashCombineFloat(hash, matrix.o[1]);
  HashCombineFloat(hash, matrix.o[2]);
  return hash;
}

// Hashes a scene object and its nested geometry data.
size_t HashSceneObjectValue(const SceneObject &object) {
  size_t hash = std::hash<std::string>{}(object.layer);
  HashCombine(hash, static_cast<size_t>(object.kind));
  HashCombine(hash, std::hash<std::string>{}(object.name));
  HashCombine(hash, std::hash<std::string>{}(object.modelFile));
  HashCombine(hash, HashMatrixValue(object.transform));
  HashCombine(hash, std::hash<size_t>{}(object.geometries.size()));
  for (const auto &geometry : object.geometries) {
    HashCombine(hash, std::hash<std::string>{}(geometry.modelFile));
    HashCombine(hash, HashMatrixValue(geometry.localTransform));
  }
  return hash;
}

// Hashes fixture fields that affect layout rendering output.
size_t HashFixtureValue(const Fixture &fixture) {
  size_t hash = std::hash<std::string>{}(fixture.layer);
  HashCombine(hash, std::hash<std::string>{}(fixture.instanceName));
  HashCombine(hash, std::hash<std::string>{}(fixture.typeName));
  HashCombine(hash, std::hash<std::string>{}(fixture.gdtfSpec));
  HashCombine(hash, std::hash<std::string>{}(fixture.gdtfMode));
  HashCombine(hash, std::hash<std::string>{}(symbols::BuildProjectFixtureSymbolSource(fixture)));
  HashCombine(hash, std::hash<std::string>{}(fixture.visualColorHex));
  for (const auto *value : {&fixture.address, &fixture.focus, &fixture.function,
                            &fixture.category, &fixture.mvrFixtureColorHex})
    HashCombine(hash, std::hash<std::string>{}(*value));
  HashCombine(hash, std::hash<std::string>{}(fixture_identity::Resolve(fixture).text));
  HashCombine(hash, fixture.fixtureId);
  HashCombine(hash, fixture.unitNumber);
  HashCombine(hash, fixture.identifierSource && fixture.identifierSource->unitNumberPresent);
  HashCombineFloat(hash, fixture.weightKg);
  HashCombineFloat(hash, fixture.InputPowerW().value_or(0.0f));
  HashCombine(hash, fixture.HasPlanningPower());
  HashCombine(hash, HashMatrixValue(fixture.transform));
  return hash;
}

// Hashes truss fields that affect layout rendering output.
size_t HashTrussValue(const Truss &truss) {
  size_t hash = std::hash<std::string>{}(truss.layer);
  HashCombine(hash, std::hash<std::string>{}(truss.name));
  HashCombine(hash, std::hash<std::string>{}(truss.symbolFile));
  HashCombine(hash, std::hash<std::string>{}(truss.modelFile));
  HashCombine(hash, HashMatrixValue(truss.transform));
  return hash;
}

// Hashes support fields that affect layout rendering output.
size_t HashSupportValue(const Support &support) {
  size_t hash = std::hash<std::string>{}(support.layer);
  HashCombine(hash, std::hash<std::string>{}(support.name));
  HashCombine(hash, std::hash<std::string>{}(support.hoistFunction));
  HashCombine(hash, HashMatrixValue(support.transform));
  return hash;
}

// Aggregates a scene map into an order-stable content hash.
template <typename TMap, typename ValueHasher>
size_t HashSceneMapWithValues(const TMap &items, ValueHasher hasher) {
  size_t aggregate = std::hash<size_t>{}(items.size());
  for (const auto &[uuid, value] : items) {
    size_t entryHash = std::hash<std::string>{}(uuid);
    HashCombine(entryHash, hasher(value));
    HashCombine(entryHash, std::hash<std::string>{}(value.layerUuid));
    HashCombine(entryHash, std::hash<std::string>{}(value.parentGroupUuid));
    HashCombine(entryHash, std::hash<std::string>{}(value.classing));
    if constexpr (requires { value.positionName; }) {
      HashCombine(entryHash, std::hash<std::string>{}(value.position));
      HashCombine(entryHash, std::hash<std::string>{}(value.positionName));
    }
    aggregate ^= entryHash + 0x9e3779b9 + (aggregate << 6) + (aggregate >> 2);
  }
  return aggregate;
}
} // namespace

// Computes a scene-wide hash for data that can affect layout previews.
size_t LayoutViewerPanel::ComputeSceneContentHash() const {
  const auto &scene =
      GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  size_t hash = std::hash<std::string>{}(
      GetDefaultGuiConfigServices().LegacyConfigManager().GetValue("label_fixture_overrides").value_or(""));
  HashCombine(hash, std::hash<int>{}(kLayoutFixtureSymbolProjectionVersion));
  HashCombine(hash, HashSceneMapWithValues(scene.groupObjects, [](const auto &group) { return std::hash<std::string>{}(group.name); }));
  for (const auto &[id, name] : scene.positions) {
    HashCombine(hash, std::hash<std::string>{}(id));
    HashCombine(hash, std::hash<std::string>{}(name));
  }
  for (const auto &[id, definition] : scene.classes) {
    HashCombine(hash, std::hash<std::string>{}(id));
    HashCombine(hash, std::hash<std::string>{}(definition.name.value_or("")));
  }
  for (const auto &[id, layer] : scene.layers) {
    HashCombine(hash, std::hash<std::string>{}(id));
    HashCombine(hash, std::hash<std::string>{}(layer.name));
  }
  HashCombine(hash, static_cast<size_t>(Units::ParseWeightUnitSystem(
      GetDefaultGuiConfigServices().LegacyConfigManager().GetValue("ui_weight_unit_system"))));
  HashCombine(hash, HashSceneMapWithValues(scene.fixtures, HashFixtureValue));
  HashCombine(hash, HashSceneMapWithValues(scene.trusses, HashTrussValue));
  HashCombine(hash,
              HashSceneMapWithValues(scene.sceneObjects, HashSceneObjectValue));
  HashCombine(hash, HashSceneMapWithValues(scene.supports, HashSupportValue));
  return hash;
}

// Computes a view-specific hash for camera, render options, and layer filters.
size_t LayoutViewerPanel::HashViewContent(
    const layouts::Layout2DViewDefinition &view) const {
  size_t seed = std::hash<int>{}(view.id);
  HashCombine(seed, std::hash<int>{}(viewer2d::kFixtureLabelCompositionRevision));
  const auto fontSignature = typography::GetFontCatalog(ProjectUtils::GetResourceRoot())->Signature();
  HashCombine(seed, std::hash<std::string>{}(fontSignature));
  HashCombine(seed, std::hash<std::string>{}(layouts::LabelPresentationJson(view.labelPresentation).dump()));
  const auto &profiles = layouts::LayoutManager::Get().GetLayouts().labelProfiles;
  if (const auto it = profiles.find(view.labelPresentation.profileId); it != profiles.end())
    HashCombine(seed, std::hash<std::string>{}(layouts::LabelFieldsJson(it->second.fields).dump()));
  HashCombine(seed, std::hash<int>{}(static_cast<int>(view.scaleMode)));
  if (view.physicalScale) {
    for (double v : {view.physicalScale->denominator, view.physicalScale->centerX,
                     view.physicalScale->centerY}) HashCombine(seed, std::hash<double>{}(v));
  }
  const auto frame = layouts::ResolveViewportFrame(view);
  HashCombine(seed, std::hash<double>{}(frame.width));
  HashCombine(seed, std::hash<double>{}(frame.height));
  HashCombine(seed, std::hash<int>{}(view.camera.viewportWidth));
  HashCombine(seed, std::hash<int>{}(view.camera.viewportHeight));
  HashCombine(seed, std::hash<float>{}(view.camera.offsetPixelsX));
  HashCombine(seed, std::hash<float>{}(view.camera.offsetPixelsY));
  HashCombine(seed, std::hash<float>{}(view.camera.zoom));
  HashCombine(seed, std::hash<int>{}(view.camera.view));
  HashCombine(seed, std::hash<int>{}(view.renderOptions.renderMode));
  HashCombine(seed, std::hash<bool>{}(view.renderOptions.darkMode));
  if (view.renderOptions.forceBottomViewForTopFixtures.has_value()) {
    HashCombine(seed, std::hash<int>{}(1));
    HashCombine(seed,
                std::hash<bool>{}(
                          view.renderOptions.forceBottomViewForTopFixtures.value()));
  } else {
    HashCombine(seed, std::hash<int>{}(0));
  }
  HashCombine(seed, std::hash<bool>{}(view.renderOptions.showGrid));
  HashCombine(seed, std::hash<int>{}(view.renderOptions.gridStyle));
  HashCombineFloat(seed, view.renderOptions.gridColorR);
  HashCombineFloat(seed, view.renderOptions.gridColorG);
  HashCombineFloat(seed, view.renderOptions.gridColorB);
  HashCombine(seed, std::hash<bool>{}(view.renderOptions.gridDrawAbove));
  HashCombineFloat(seed, view.renderOptions.gridSpacingMeters);
  HashCombine(seed, std::hash<bool>{}(view.renderOptions.showRuler));
  if (view.renderOptions.showDimensions && viewer_common::DimensionPlane(view.camera.view)) {
    const auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
    const auto key = viewer_common::DimensionSnapshot(config).fingerprints[view.camera.view];
    if (key) {
      HashCombine(seed, key);
      HashCombine(seed, static_cast<size_t>(Units::ParseDistanceUnitSystem(
          config.GetValue("ui_distance_unit_system"))));
    }
  }
  for (float red : view.renderOptions.rulerColorR)
    HashCombineFloat(seed, red);
  for (float green : view.renderOptions.rulerColorG)
    HashCombineFloat(seed, green);
  for (float blue : view.renderOptions.rulerColorB)
    HashCombineFloat(seed, blue);

  for (bool enabled : view.renderOptions.showLabelName)
    HashCombine(seed, std::hash<bool>{}(enabled));
  for (bool enabled : view.renderOptions.showLabelId)
    HashCombine(seed, std::hash<bool>{}(enabled));
  for (bool enabled : view.renderOptions.showLabelDmx)
    HashCombine(seed, std::hash<bool>{}(enabled));
  HashCombineFloat(seed, view.renderOptions.labelFontSizeName);
  HashCombineFloat(seed, view.renderOptions.labelFontSizeId);
  HashCombineFloat(seed, view.renderOptions.labelFontSizeDmx);
  for (float distance : view.renderOptions.labelOffsetDistance)
    HashCombineFloat(seed, distance);
  for (float angle : view.renderOptions.labelOffsetAngle)
    HashCombineFloat(seed, angle);

  HashCombine(seed, std::hash<std::string>{}(layouts::FilterJson(view.layers).dump()));
  return seed;
}

// Discards scene-dependent capture and raster data for one Layout 2D view.
void LayoutViewerPanel::InvalidateViewCacheForSceneContent(ViewCache &cache) {
  if (pendingPreview_) {
    const auto active = viewCaches_.find(pendingPreview_->viewId);
    if (active == viewCaches_.end() || &active->second == &cache) {
      pendingPreview_.reset();
      readback_.reset();
    }
  }
  cache.hasCapture = cache.hasRenderState = cache.hasCaptureContentHash = false;
  cache.contentHash = 0;
  cache.captureVersion = -1;
  cache.captureInProgress = false;
  cache.persistentRgba.clear();
  cache.persistentRgbaSize = wxSize(0, 0);
  cache.persistentRgbaRenderZoom = 0.0;
  cache.persistentRgbaContentHash = 0;
  cache.renderDirty = true;
}

// Marks cached layout rasters dirty only when content or LOD changes require it.
void LayoutViewerPanel::InvalidateRenderIfFrameChanged(
    bool includeSceneContent, bool resolutionOnly) {
  const double renderZoom = GetRenderZoom();
  const double pageWidth = currentLayout.pageSetup.PageWidthPt();
  const double pageHeight = currentLayout.pageSetup.PageHeightPt();
  const bool zoomChanged =
      ShouldRebuildCacheForRenderZoom(lastRenderZoom, renderZoom);
  const bool pageChanged =
      lastPageWidthPt != pageWidth || lastPageHeightPt != pageHeight;
  size_t sceneContentHash = lastSceneContentHash;
  bool sceneContentChanged = false;
  if (includeSceneContent) {
    sceneContentHash = ComputeSceneContentHash();
    sceneContentChanged =
        hasSceneContentHash && sceneContentHash != lastSceneContentHash;
  }
  if (sceneContentChanged) legendFallback_.reset();
  auto markDirty = [&](bool &cacheDirty) {
    if (cacheDirty)
      return;
    cacheDirty = true;
  };

  for (const auto &view : currentLayout.view2dViews) {
    ViewCache &cache = GetViewCache(view.id);
    const size_t contentHash = resolutionOnly ? cache.contentHash : HashViewContent(view);
    if (cache.contentHash != 0 && cache.contentHash != contentHash) {
      markDirty(cache.renderDirty);
    }
    if (sceneContentChanged) {
      InvalidateViewCacheForSceneContent(cache);
    }
    wxRect frameRect;
    if (!GetFrameRect(layouts::ResolveViewportFrame(view), frameRect)) {
      if (cache.texture != 0) {
        markDirty(cache.renderDirty);
        ClearCachedTexture(cache);
        cache.textureSize = wxSize(0, 0);
        cache.renderZoom = 0.0;
      }
      continue;
    }
    const wxSize renderSize = GetFrameSizeForZoom(layouts::ResolveViewportFrame(view), renderZoom);
    if (cache.texture == 0 ||
        cache.renderZoom < renderZoom || cache.textureSize.x < renderSize.x ||
        cache.textureSize.y < renderSize.y) {
      markDirty(cache.renderDirty);
    }
  }

  for (const auto &legend : currentLayout.legendViews) {
    LegendCache &cache = GetLegendCache(legend.id);
    if (sceneContentChanged) {
      cache.InvalidateResources();
    }
    wxRect frameRect;
    if (!GetFrameRect(legend.frame, frameRect)) {
      if (cache.texture != 0) {
        markDirty(cache.renderDirty);
        ClearCachedTexture(cache);
        cache.textureSize = wxSize(0, 0);
        cache.renderZoom = 0.0;
      }
      continue;
    }
    const wxSize renderSize = GetFrameSizeForZoom(legend.frame, renderZoom);
    if (!cache.texture || cache.uploadedLogical != wxSize(legend.frame.width, legend.frame.height) ||
        cache.renderZoom < renderZoom || cache.textureSize.x < renderSize.x ||
        cache.textureSize.y < renderSize.y) {
      markDirty(cache.renderDirty);
    }
  }

  for (const auto &table : currentLayout.eventTables) {
    EventTableCache &cache = GetEventTableCache(table.id);
    wxRect frameRect;
    if (!GetFrameRect(table.frame, frameRect)) {
      if (cache.texture != 0) {
        markDirty(cache.renderDirty);
        ClearCachedTexture(cache);
        cache.textureSize = wxSize(0, 0);
        cache.renderZoom = 0.0;
      }
      continue;
    }
    const wxSize renderSize = GetFrameSizeForZoom(table.frame, renderZoom);
    if (cache.texture == 0 ||
        ShouldRebuildCacheForRenderZoom(cache.renderZoom, renderZoom) ||
        renderSize != cache.textureSize) {
      markDirty(cache.renderDirty);
    }
  }

  for (const auto &text : currentLayout.textViews) {
    TextCache &cache = GetTextCache(text.id);
    wxRect frameRect;
    if (!GetFrameRect(text.frame, frameRect)) {
      if (cache.texture != 0) {
        markDirty(cache.renderDirty);
        ClearCachedTexture(cache);
        cache.textureSize = wxSize(0, 0);
        cache.renderZoom = 0.0;
      }
      continue;
    }
    const wxSize renderSize = GetFrameSizeForZoom(text.frame, renderZoom);
    if (cache.texture == 0 ||
        ShouldRebuildCacheForRenderZoom(cache.renderZoom, renderZoom) ||
        renderSize != cache.textureSize) {
      markDirty(cache.renderDirty);
    }
  }

  for (const auto &image : currentLayout.imageViews) {
    ImageCache &cache = GetImageCache(image.id);
    wxRect frameRect;
    if (!GetFrameRect(image.frame, frameRect)) {
      if (cache.texture != 0) {
        markDirty(cache.renderDirty);
        ClearCachedTexture(cache);
        cache.textureSize = wxSize(0, 0);
        cache.renderZoom = 0.0;
      }
      continue;
    }
    const wxSize renderSize = GetFrameSizeForZoom(image.frame, renderZoom);
    if (cache.texture == 0 ||
        ShouldRebuildCacheForRenderZoom(cache.renderZoom, renderZoom) ||
        renderSize != cache.textureSize) {
      markDirty(cache.renderDirty);
    }
  }

  if ((!resolutionOnly && zoomChanged) || pageChanged || sceneContentChanged) {
    renderDirty = true;
  }
  lastRenderZoom = renderZoom;
  lastPageWidthPt = pageWidth;
  lastPageHeightPt = pageHeight;
  if (includeSceneContent) {
    lastSceneContentHash = sceneContentHash;
    hasSceneContentHash = true;
  }
}

void LayoutViewerPanel::CheckTypographyRefresh() {
  const auto catalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  if (typographySignature_ == catalog->Signature()) return;
  const bool hadCatalog = !typographySignature_.empty();
  typographySignature_ = catalog->Signature();
  if (!hadCatalog) return;
  ++viewRenderVersion;
  captureInProgress = false;
  for (auto &entry : viewCaches_) InvalidateViewCacheForSceneContent(entry.second);
  for (auto &entry : legendCaches_) entry.second.InvalidateResources();
  for (auto &entry : eventTableCaches_) entry.second.renderDirty = true;
  for (auto &entry : textCaches_) entry.second.renderDirty = true;
  for (auto &entry : scaleTextures_) entry.second.raster.renderDirty = true;
  renderDirty = true;
}

// Invalidates render data after scene content changes and queues a rebuild.
void LayoutViewerPanel::RefreshAfterSceneContentUpdate() {
  legendFallback_.reset();
  legendPopulations_.clear();
  legendDataDirty_ = true;
  RefreshLegendData();
  viewRenderVersion++;
  captureInProgress = false;

  for (auto &entry : viewCaches_) {
    InvalidateViewCacheForSceneContent(entry.second);
  }

  for (auto &entry : legendCaches_) {
    entry.second.InvalidateResources();
  }

  renderDirty = true;
  InvalidateRenderIfFrameChanged(true);
  RequestRenderRebuild();
  Refresh();
}

// Refreshes the layout viewer after selection-only updates.
void LayoutViewerPanel::RefreshAfterSelectionOnlyUpdate() { Refresh(); }

// Only viewport content depends on fixture labels; legends keep their symbols.
void LayoutViewerPanel::RefreshAfterFixtureLabelUpdate() {
  ++viewRenderVersion;
  captureInProgress = false;
  for (auto &entry : viewCaches_)
    InvalidateViewCacheForSceneContent(entry.second);
  renderDirty = true;
  RequestRenderRebuild();
  Refresh(false);
}

// A publication changes symbol identities without changing label settings.
void LayoutViewerPanel::RefreshAutomaticSymbols(const std::unordered_set<std::string> &fixtureIds) {
  const auto &scene = GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  std::unordered_set<std::string> bindings;
  for (const auto &id : fixtureIds) {
    auto it = scene.fixtures.find(id);
    if (it != scene.fixtures.end() && !it->second.projectSymbolDefinitionId.empty())
      bindings.insert(it->second.projectSymbolDefinitionId);
  }
  auto affected = [&](const layouts::LayoutContentFilter &filter) {
    const auto hidden = layouts::ResolveContent(scene, filter);
    for (const auto &[id, fixture] : scene.fixtures)
      if ((fixtureIds.contains(id) || bindings.contains(fixture.projectSymbolDefinitionId)) &&
          (!hidden || !hidden->Contains(MvrNodeType::Fixture, id))) return true;
    return false;
  };
  for (const auto &view : currentLayout.view2dViews)
    if (affected(view.layers)) InvalidateViewCacheForSceneContent(GetViewCache(view.id));
  for (const auto &legend : currentLayout.legendViews) {
    const auto *filter = layouts::LegendFilter(currentLayout, legend.options);
    if (!filter || !affected(*filter)) continue;
    legendPopulations_.erase(legend.id);
    legendDataDirty_ = true;
  }
  // Keep the next visibility check from treating this batch as a scene edit.
  if (hasSceneContentHash) lastSceneContentHash = ComputeSceneContentHash();
  if (IsShownOnScreen()) {
    if (legendDataDirty_) RefreshLegendData();
    if (NeedsRenderRebuild()) RequestRenderRebuild();
    Refresh(false);
  }
}

// Invalidates render data after fixture symbol changes.
void LayoutViewerPanel::RefreshAfterFixtureSymbolUpdate() {
  legendFallback_.reset();
  // OnShow validates the scene fingerprint. Avoid walking an inactive Layout.
  legendPopulations_.clear();
  legendDataDirty_ = true;
  hasSceneContentHash = false;
  for (auto &[id, cache] : legendCaches_) {
    cache.InvalidateResources();
  }
  if (IsShownOnScreen()) RefreshLegendData();
  RefreshAfterFixtureLabelUpdate();
}

// Viewports use the ordinary scene renderer when their saved raster no
// longer matches. A valid saved raster still skips all scene preparation.
bool LayoutViewerPanel::NeedsViewSceneCapture() const {
  for (const auto &view : currentLayout.view2dViews) {
    const auto it=viewCaches_.find(view.id);
    if (it==viewCaches_.end() || !it->second.renderDirty) continue;
    const auto &cache=it->second;
    gui::layoutraster::Layout2DViewRasterRequest request;
    request.view=&view; request.renderZoom=GetRenderZoom();
    request.renderSize=GetFrameSizeForZoom(layouts::ResolveViewportFrame(view),request.renderZoom);
    request.contentHash=HashViewContent(view);
    gui::layoutraster::Layout2DViewRasterCacheInput input;
    input.persistentRgba=&cache.persistentRgba;
    input.persistentRgbaSize=cache.persistentRgbaSize;
    input.persistentRgbaRenderZoom=cache.persistentRgbaRenderZoom;
    input.persistentRgbaContentHash=cache.persistentRgbaContentHash;
    if (gui::layoutraster::NeedsLiveViewportScene(request,input)) return true;
  }
  return false;
}
