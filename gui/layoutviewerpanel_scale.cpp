// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layoutviewerpanel.h"

#include "layout_scale_preview.h"
#include "guiconfigservices.h"

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

void LayoutViewerPanel::SelectScaleAnnotation(int id) {
  selectionState_.Select(layouts::LayoutElementKind::ScaleAnnotation, id);
  Refresh();
}

void LayoutViewerPanel::RemoveStaleScaleTextures() {
  for (auto it = scaleTextures_.begin(); it != scaleTextures_.end();) {
    const auto current = std::ranges::find(currentLayout.scaleAnnotations, it->first,
                                          &layouts::LayoutScaleAnnotation::id);
    if (current != currentLayout.scaleAnnotations.end()) { ++it; continue; }
    if (it->second.raster.texture) glDeleteTextures(1, &it->second.raster.texture);
    it = scaleTextures_.erase(it);
  }
}

void LayoutViewerPanel::DrawScaleAnnotation(int id) {
  const auto found = std::ranges::find(currentLayout.scaleAnnotations, id,
                                      &layouts::LayoutScaleAnnotation::id);
  if (found == currentLayout.scaleAnnotations.end()) return;
  const auto mapping = layouts::ResolveScaleAnnotation(currentLayout, *found);
  const auto units = Units::ParseDistanceUnitSystem(
      GetDefaultGuiConfigServices().Preferences().GetValue("ui_distance_unit_system"));
  auto style = *found;
  style.x = style.y = 0;
  style.zIndex = 0;
  auto &cache = scaleTextures_[id];
  const int status = static_cast<int>(mapping.status);
  if (!cache.raster.texture || cache.raster.renderDirty || style != cache.item || cache.denominator != mapping.denominator ||
      cache.units != units || cache.status != status) {
    const auto image = gui::RenderLayoutScalePreview(style, mapping, units, 2, &cache.frame);
    if (!image.IsOk()) return;
    const auto pixels = static_cast<std::size_t>(image.GetWidth()) * image.GetHeight();
    std::vector<unsigned char> rgba(pixels * 4);
    for (std::size_t i = 0; i < pixels; ++i) {
      std::copy_n(image.GetData() + i * 3, 3, rgba.data() + i * 4);
      rgba[i * 4 + 3] = image.GetAlpha()[i];
    }
    if (!cache.raster.texture) glGenTextures(1, &cache.raster.texture);
    glBindTexture(GL_TEXTURE_2D, cache.raster.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.GetWidth(), image.GetHeight(), 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    cache.raster.renderDirty = false;
    cache.item = std::move(style);
    cache.denominator = mapping.denominator;
    cache.units = units;
    cache.status = status;
  }
  auto frame = cache.frame;
  frame.x = found->x;
  frame.y = found->y;
  wxRect rect, page;
  if (!GetFrameRect(frame, rect) || !GetFrameRect(
          layouts::ViewportFramePoints{0, 0, currentLayout.pageSetup.PageWidthPt(),
                                      currentLayout.pageSetup.PageHeightPt()}, page)) return;
  wxRect clip = rect;
  clip.Intersect(page);
  if (clip.IsEmpty()) return;
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, cache.raster.texture);
  glColor4ub(255, 255, 255, 255);
  const auto vertex = [&](int x, int y) {
    glTexCoord2d(double(x - rect.x) / rect.width, double(y - rect.y) / rect.height);
    glVertex2i(x, y);
  };
  glBegin(GL_QUADS);
  vertex(clip.x, clip.y);
  vertex(clip.x + clip.width, clip.y);
  vertex(clip.x + clip.width, clip.y + clip.height);
  vertex(clip.x, clip.y + clip.height);
  glEnd();
  glDisable(GL_TEXTURE_2D);
}
