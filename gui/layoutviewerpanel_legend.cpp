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
#include "symbols/fixture_symbol_operation_counters.h"
#include "layouts/LayoutContentJson.h"
#include "layoutviewerpanel.h"

#include <algorithm>
#include <functional>
#include <vector>

// Include GLEW or other OpenGL loader first if present
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#ifdef __APPLE__
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#else
#include <GL/gl.h>
#include <GL/glu.h>
#endif

#include "LayoutManager.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "layoutlegendeditdialog.h"
#include "layoutlegenditems.h"
#include "layoutlegendrenderer.h"
#include "legendsymbolcapture.h"
#include "legend_composition_adapter.h"
#include "startup_profile.h"
#include "viewer2doffscreenrenderer.h"
#include "layoutlegendcachepolicy.h"
#include "mainwindow.h"
#include "project_cache_validation.h"


layouts::LayoutLegendDefinition *LayoutViewerPanel::GetSelectedLegend() {
  if (currentLayout.legendViews.empty())
    return nullptr;
  if (selectionState_.Current().kind == LayoutElementKind::Legend &&
      selectionState_.Current().id >= 0) {
    for (auto &legend : currentLayout.legendViews) {
      if (legend.id == selectionState_.Current().id)
        return &legend;
    }
  }
  return &currentLayout.legendViews.front();
}

const layouts::LayoutLegendDefinition *
LayoutViewerPanel::GetSelectedLegend() const {
  if (currentLayout.legendViews.empty())
    return nullptr;
  if (selectionState_.Current().kind == LayoutElementKind::Legend &&
      selectionState_.Current().id >= 0) {
    for (const auto &legend : currentLayout.legendViews) {
      if (legend.id == selectionState_.Current().id)
        return &legend;
    }
  }
  if (!currentLayout.legendViews.empty())
    return &currentLayout.legendViews.front();
  return nullptr;
}

bool LayoutViewerPanel::GetLegendFrameById(
    int legendId, layouts::Layout2DViewFrame &frame) const {
  if (legendId <= 0)
    return false;
  for (const auto &legend : currentLayout.legendViews) {
    if (legend.id == legendId) {
      frame = legend.frame;
      return true;
    }
  }
  return false;
}

// Updates legend geometry and invalidates only the legend cache when resizing
// completes.
void LayoutViewerPanel::UpdateLegendFrame(
    const layouts::Layout2DViewFrame &frame, bool updatePosition) {
  layouts::LayoutLegendDefinition *legend = GetSelectedLegend();
  if (!legend)
    return;
  legend->frame.width = frame.width;
  legend->frame.height = frame.height;
  if (updatePosition) {
    legend->frame.x = frame.x;
    legend->frame.y = frame.y;
  }
  if (updatePosition) {
    pendingFrameCommit_ = true;
    Refresh();
    return;
  }
  if (!currentLayout.name.empty()) {
    layouts::LayoutManager::Get().UpdateLayoutLegend(currentLayout.name,
                                                     *legend);
  }
  LegendCache &cache = GetLegendCache(legend->id);
  cache.renderDirty = true;
  renderDirty = true;
  RequestRenderRebuild();
  Refresh();
}

void LayoutViewerPanel::OnDeleteLegend(wxCommandEvent &) {
  if (selectionState_.Current().kind != LayoutElementKind::Legend)
    return;
  const layouts::LayoutLegendDefinition *legend = GetSelectedLegend();
  if (!legend)
    return;
  const int legendId = legend->id;
  if (!currentLayout.name.empty()) {
    if (layouts::LayoutManager::Get().RemoveLayoutLegend(currentLayout.name,
                                                         legendId)) {
      auto &legends = currentLayout.legendViews;
      legends.erase(std::remove_if(legends.begin(), legends.end(),
                                   [legendId](const auto &entry) {
                                     return entry.id == legendId;
                                   }),
                    legends.end());
      InvalidateSelectionIndexCache();
      if (selectionState_.Current().id == legendId) {
        if (!currentLayout.view2dViews.empty()) {
          selectionState_.Select(LayoutElementKind::View2D,
                                 currentLayout.view2dViews.front().id);
        } else if (!legends.empty()) {
          selectionState_.Select(LayoutElementKind::Legend, legends.front().id);
        } else if (!currentLayout.textViews.empty()) {
          selectionState_.Select(LayoutElementKind::Text,
                                 currentLayout.textViews.front().id);
        } else if (!currentLayout.eventTables.empty()) {
          selectionState_.Select(LayoutElementKind::EventTable,
                                 currentLayout.eventTables.front().id);
        } else if (!currentLayout.imageViews.empty()) {
          selectionState_.Select(LayoutElementKind::Image,
                                 currentLayout.imageViews.front().id);
        } else {
          selectionState_.Clear();
        }
      }
    }
  }
  auto cacheIt = legendCaches_.find(legendId);
  if (cacheIt != legendCaches_.end()) {
    ClearCachedTexture(cacheIt->second);
    legendCaches_.erase(cacheIt);
  }
  Refresh();
}

void LayoutViewerPanel::OnEditLegend(wxCommandEvent &) {
  if (selectionState_.Current().kind != LayoutElementKind::Legend)
    return;
  layouts::LayoutLegendDefinition *legend = GetSelectedLegend();
  if (!legend)
    return;

  const auto revision = layouts::LayoutManager::Get().Revision();
  auto candidate = *legend;
  const auto pageName = currentLayout.name;
  LayoutLegendEditDialog dialog(this, currentLayout, candidate, BuildSharedLayoutLegendItems());
  if (dialog.ShowModal() != wxID_OK || layouts::LayoutManager::Get().Revision() != revision ||
      currentLayout.name != pageName) return;

  candidate.options = dialog.Options();
  candidate.showChannelColumn = dialog.GetShowChannelColumn();
  candidate.fontFamily = dialog.GetFontFamily();
  candidate.itemSettings = dialog.GetItemSettings();
  if (!layouts::LayoutManager::Get().UpdateLayoutLegend(currentLayout.name, candidate)) return;
  ReloadDocumentPlacement();
  legendDataDirty_ = true;
  RefreshLegendData();
  RequestRenderRebuild();
  Refresh();
}

void LayoutViewerPanel::DrawLegendElement(
    const layouts::LayoutLegendDefinition &legend, int activeLegendId) {
  LegendCache &cache = GetLegendCache(legend.id);
  wxRect frameRect;
  if (!GetFrameRect(legend.frame, frameRect))
    return;
  const int frameRight = frameRect.GetLeft() + frameRect.GetWidth();
  const int frameBottom = frameRect.GetTop() + frameRect.GetHeight();

  if (cache.texture != 0) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, cache.texture);
    glColor4ub(255, 255, 255, 255);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 1.0f);
    glVertex2f(static_cast<float>(frameRect.GetLeft()),
               static_cast<float>(frameRect.GetTop()));
    glTexCoord2f(1.0f, 1.0f);
    glVertex2f(static_cast<float>(frameRight),
               static_cast<float>(frameRect.GetTop()));
    glTexCoord2f(1.0f, 0.0f);
    glVertex2f(static_cast<float>(frameRight), static_cast<float>(frameBottom));
    glTexCoord2f(0.0f, 0.0f);
    glVertex2f(static_cast<float>(frameRect.GetLeft()),
               static_cast<float>(frameRect.GetBottom()));
    glEnd();
    glDisable(GL_TEXTURE_2D);
  } else {
    glColor4ub(245, 245, 245, 255);
    glBegin(GL_QUADS);
    glVertex2f(static_cast<float>(frameRect.GetLeft()),
               static_cast<float>(frameRect.GetTop()));
    glVertex2f(static_cast<float>(frameRect.GetRight()),
               static_cast<float>(frameRect.GetTop()));
    glVertex2f(static_cast<float>(frameRight), static_cast<float>(frameBottom));
    glVertex2f(static_cast<float>(frameRect.GetLeft()),
               static_cast<float>(frameRect.GetBottom()));
    glEnd();
  }

  DrawElementOutline(frameRect, legend.appearance, legend.appearance.outline.value_or(true),
                     legend.id == activeLegendId);
}

// Rebuilds cached legend items and marks legend textures dirty when legend
// content changes.
void LayoutViewerPanel::RefreshLegendData() {
  if (auto *mw = MainWindow::Instance();
      mw && mw->IsMvrImportPipelineActive()) {
    return;
  }
  if (!legendDataDirty_)
    return;
  // Undo or a multi-delete can remove a row while its CPU work is pending.
  std::unordered_set<int> live;
  for (const auto &legend : currentLayout.legendViews) live.insert(legend.id);
  for (auto it = legendCaches_.begin(); it != legendCaches_.end();) {
    if (live.contains(it->first)) {
      ++it;
      continue;
    }
    ClearCachedTexture(it->second);
    it = legendCaches_.erase(it);
  }
  std::erase_if(legendPopulations_, [&](const auto &entry) { return !live.contains(entry.first); });
  if (currentLayout.legendViews.empty()) {
    legendItems_.clear();
    legendDataHash = 0;
    legendDataDirty_ = false;
    return;
  }
  if (gui::InvalidateChangedLegendRasters(currentLayout.legendViews,
      legendCaches_, [this](const auto &legend) {
        return ComputeLegendContentHash(legend);
      })) {
    renderDirty = true;
    RequestRenderRebuild();
  }
  const auto *selectedLegend =
      static_cast<const LayoutViewerPanel *>(this)->GetSelectedLegend();
  std::vector<LegendItem> items = BuildLegendItems(selectedLegend);
  size_t newHash = HashLegendItems(items, selectedLegend);
  if (newHash == legendDataHash) {
    legendDataDirty_ = false;
    return;
  }
  legendItems_ = std::move(items);
  legendDataHash = newHash;
  legendDataDirty_ = false;
}

// Builds the visible Legend items for the specified Legend definition.
const std::vector<LayoutViewerPanel::LegendItem> &LayoutViewerPanel::BuildLegendItems(
    const layouts::LayoutLegendDefinition *legend) const {
  if (!legend) legend = GetSelectedLegend();
  static const std::vector<LegendItem> empty;
  return legend ? LegendSnapshot(*legend).items : empty;
}

// Paper zoom and frame size affect rasterization only.
const LayoutViewerPanel::LegendPopulation &LayoutViewerPanel::LegendSnapshot(
    const layouts::LayoutLegendDefinition &legend) const {
  const auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto *filter = layouts::LegendFilter(currentLayout, legend.options);
  const auto matches = [&](const LegendPopulation &entry) {
    return entry.population && entry.epoch == cfg.GetSceneEpoch() &&
        entry.revision == cfg.GetRenderRevision() &&
        (filter ? entry.filter && *entry.filter == *filter : !entry.filter) &&
        entry.definition.options.manufacturer == legend.options.manufacturer;
  };
  auto &cache = legendPopulations_[legend.id];
  const auto &old = cache.definition;
  if (matches(cache) && old.options == legend.options && old.appearance == legend.appearance &&
      old.showChannelColumn == legend.showChannelColumn && old.fontFamily == legend.fontFamily &&
      std::equal(old.itemSettings.begin(), old.itemSettings.end(),
                 legend.itemSettings.begin(), legend.itemSettings.end(), [](const auto &a, const auto &b) {
        return a.typeName == b.typeName && a.visible == b.visible && a.customName == b.customName &&
            a.showFrontSymbol == b.showFrontSymbol && a.showBottomSymbol == b.showBottomSymbol &&
            a.showSideSymbol == b.showSideSymbol;
      }))
    return cache;
  gui::layoutperf::LayoutRenderProfiler profile("legend_snapshot");
  profile.BeginPhase("population");
  if (!matches(cache)) {
    cache.population.reset();
    for (const auto &[id, other] : legendPopulations_)
      if (matches(other)) {
        cache.population = other.population;
        break;
      }
    if (!cache.population) {
      symbols::diagnostics::Count(symbols::diagnostics::Operation::LegendPopulation);
      cache.population = std::make_shared<const std::vector<layouts::LegendSourceItem>>(
          BuildLegendPopulation(cfg.GetScene(), filter, legend.options.manufacturer));
    }
    cache.epoch = cfg.GetSceneEpoch();
    cache.revision = cfg.GetRenderRevision();
    cache.filter.reset();
    if (filter) cache.filter = *filter;
  }
  profile.BeginPhase("resolve_rows");
  cache.definition = legend;
  cache.items = layouts::ResolveLegendItems(*cache.population, &legend);
  cache.hash = HashLegendItems(cache.items, &legend);
  profile.Finish("resolved");
  return cache;
}

// Hashes the ordered semantic inputs that determine a Legend raster.
size_t LayoutViewerPanel::HashLegendItems(
    const std::vector<LegendItem> &items,
    const layouts::LayoutLegendDefinition *legend) const {
  project_cache::FingerprintAccumulator hash;
  auto appendString = [&hash](const std::string &value) {
    hash.Update(value.data(), value.size());
    const char separator = '\0';
    hash.Update(&separator, 1);
  };
  auto appendInt = [&appendString](int value) {
    appendString(std::to_string(value));
  };
  // Invalidate legend rasters that predate filled SVG contour rendering.
  appendString("legend-composition-v4-svg-contours");
  appendInt(static_cast<int>(items.size()));
  for (const auto &item : items) {
    appendString(item.typeName);
    appendString(item.displayName);
    appendString(item.mode);
    appendString(item.manufacturer);
    appendInt(item.diagnostic);
    appendInt(item.count);
    appendInt(item.channelCount.value_or(-1));
    appendString(item.persistentSymbolIdentity);
    appendString(item.symbolFillHex.value_or(""));
    appendInt(item.showBottomSymbol ? 1 : 0);
    appendInt(item.showFrontSymbol ? 1 : 0);
    appendInt(item.showSideSymbol ? 1 : 0);
  }
  if (!legend)
    legend = GetSelectedLegend();
  if (legend) appendString(legend->fontFamily);
  if (legend) appendString(layouts::OptionsJson(legend->options).dump());
  appendInt((legend && legend->showChannelColumn) ? 1 : 0);
  if (legend) {
    if (!legend->appearance.solidBackground.value_or(true)) appendString("transparent");
    if (legend->appearance.backgroundColor)
      for (auto byte : *legend->appearance.backgroundColor) appendInt(byte);
    if (legend->appearance.HasCustomOutline()) appendString("custom-outline");
  }
  const std::string fingerprint = hash.Finish();
  return static_cast<size_t>(
      std::stoull(fingerprint.substr(fingerprint.find(':') + 1), nullptr, 16));
}

// Computes the deterministic content identity for one Legend definition.
size_t LayoutViewerPanel::ComputeLegendContentHash(
    const layouts::LayoutLegendDefinition &legend) const {
  return LegendSnapshot(legend).hash;
}

// Refreshes Legend semantics before persistent cache validation can inspect
// them.
void LayoutViewerPanel::EnsureLegendDataCurrentForCacheValidation() {
  if (!legendDataDirty_ &&
      (currentLayout.legendViews.empty() || legendDataHash != 0))
    return;
  RefreshLegendData();
}

bool LayoutViewerPanel::AdvanceLegendRaster(LegendCache &cache,
    const layouts::LayoutLegendDefinition &legend, wxSize size, double zoom,
    const LegendPopulation &population, gui::layoutperf::LayoutRenderProfiler &profiler) {
  const wxSize logical(legend.frame.width, legend.frame.height);
  if (!cache.preview || cache.previewHash != population.hash ||
      cache.logical != logical) {
    cache.drafting = !cache.texture && !cache.draftAttempted && !population.items.empty();
    cache.draftAttempted |= cache.drafting;
    cache.draft = {};
    using Preview = gui::LegendPreview;
    cache.preview = std::make_shared<Preview>(
        logical, population.items, legend, cache.drafting ? nullptr : cache.symbols,
        cache.drafting ? Preview::Detail::Markers : Preview::Detail::Full);
    cache.logical = logical;
    cache.previewHash = population.hash;
    cache.converting = {};
    symbols::diagnostics::Count(symbols::diagnostics::Operation::LegendRaster);
  }
  if (cache.drafting && zoom > 1.0) {
    zoom = 1.0;
    size = logical;
  }
  if (cache.converting.IsOk() &&
      (cache.converting.GetSize() != size || cache.conversionZoom != zoom))
    cache.converting = {};
  if (!cache.converting.IsOk()) {
    profiler.BeginPhase("legend_preview_step");
    const auto capture = [&](const LegendItem &item, SymbolViewKind orientation)
        -> gui::LegendPreview::Snapshot {
      if (viewer2d::HasLegendGeometry(legendFallback_.get(), item.symbolKey, orientation))
        return legendFallback_;
      auto *mw = MainWindow::Instance();
      auto *renderer = mw ? mw->GetOffscreenRenderer() : nullptr;
      if (!renderer || !renderer->GetPanel()) return {};
      auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
      profiler.BeginPhase("legend_symbol_capture");
      const auto start = std::chrono::steady_clock::now();
      renderer->PrepareForPreview(cfg.GetSceneEpoch(), cfg.GetRenderRevision());
      if (!legendFallback_) renderer->GetPanel()->InvalidateBottomSymbolCache();
      auto result = CaptureLegendFallback(*renderer->GetPanel(), cfg, item, orientation);
      if (result) legendFallback_ = result;
      if (startupMetrics_) {
        ++startupMetrics_->legendSymbolCaptureCount;
        startupMetrics_->legendSymbolCaptureMs +=
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
      }
      return result;
    };
    if (!cache.preview->Step(size, zoom, capture)) return true;
    if (!cache.drafting) cache.symbols = cache.preview->Symbols();
    cache.converting = cache.preview->TakeImage();
    if (!cache.converting.IsOk()) {
      cache.preview.reset();
      return cache.drafting;
    }
    cache.conversionZoom = zoom;
    cache.nextRow = 0;
    cache.converted.resize(static_cast<size_t>(size.x) * size.y * 4);
    return true;
  }
  profiler.BeginPhase("legend_rgba");
  const auto *rgb = cache.converting.GetData();
  const auto *alpha = cache.converting.GetAlpha();
  const int end = std::min(size.y, cache.nextRow + std::max(1, 262144 / size.x));
  for (; cache.nextRow < end; ++cache.nextRow) {
    size_t from = static_cast<size_t>(size.y - 1 - cache.nextRow) * size.x;
    auto *to = cache.converted.data() + static_cast<size_t>(cache.nextRow) * size.x * 4;
    for (int x = 0; x < size.x; ++x, ++from) {
      *to++ = rgb[from * 3];
      *to++ = rgb[from * 3 + 1];
      *to++ = rgb[from * 3 + 2];
      *to++ = alpha ? alpha[from] : 255;
    }
  }
  if (cache.nextRow == size.y) {
    auto &output = cache.drafting ? cache.draft : cache.persistentRaster;
    output = {std::move(cache.converted), size, zoom, population.hash};
    cache.converting = {};
  }
  return true;
}
