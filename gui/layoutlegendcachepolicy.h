#pragma once

#include "layouts/LayoutCollection.h"
#include <cmath>

namespace gui {
// The saved zoom describes the logical frame that produced the pixels.
inline bool AdequateLegendRaster(const layouts::Layout2DViewFrame &frame,
    int width, int height, double savedZoom, double targetZoom) {
  return std::isfinite(savedZoom) && savedZoom >= targetZoom && targetZoom > 0 &&
      width > 0 && height > 0 && width == std::round(frame.width * savedZoom) &&
      height == std::round(frame.height * savedZoom);
}

// Check every existing raster against its own semantic identity before the
// selected-legend summary can short-circuit a refresh. Keep valid symbols and
// persistent rasters; the renderer already validates their content identities.
template <typename CacheMap, typename ContentHash>
bool InvalidateChangedLegendRasters(
    const std::vector<layouts::LayoutLegendDefinition> &legends,
    CacheMap &caches, const ContentHash &contentHash) {
  bool changed = false;
  for (const auto &legend : legends) {
    const auto it = caches.find(legend.id);
    if (it != caches.end() && it->second.contentHash != contentHash(legend)) {
      it->second.renderDirty = true;
      changed = true;
    }
  }
  return changed;
}
} // namespace gui
