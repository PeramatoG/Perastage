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
#include <GL/glew.h>
#include "layoutviewerpanel.h"
#include "LayoutManager.h"
#include <wx/log.h>

std::vector<gui::layoutselection::SelectionFrame> LayoutViewerPanel::SelectionFrames() {
  EnsureSelectionIndexCache();
  std::vector<gui::layoutselection::SelectionFrame> frames;
  for (const auto &entry : selectionIndexCache_.zOrderedElements) {
    layouts::Layout2DViewFrame frame;
    wxRect rect;
    if (GetElementFrame(entry.element, frame) &&
        GetFrameRect(GetDisplayedFrame(entry.element, frame), rect))
      frames.push_back({entry.element, double(rect.x), double(rect.y),
                        double(rect.width), double(rect.height)});
  }
  return frames;
}
std::optional<layouts::LayoutElementRef> LayoutViewerPanel::HitElement(const wxPoint &pos) {
  const auto hit = gui::layoutselection::HitFrame(SelectionFrames(), pos.x, pos.y);
  return hit.kind == LayoutElementKind::None ? std::nullopt : std::optional(hit);
}

bool LayoutViewerPanel::HandleSelectionDown(wxMouseEvent &event, const wxPoint &pos) {
  const auto hit = HitElement(pos);
  if (event.ControlDown() || event.ShiftDown()) {
    if (hit) {
      if (event.ControlDown()) selectionState_.Toggle(*hit);
      else selectionState_.Add(*hit);
    } else if (event.ShiftDown()) {
      marqueeStart_ = marqueeEnd_ = pos;
      if (!mouseCapture_.TryAcquire("selection-marquee")) marqueeStart_.reset();
    }
    Refresh();
    return true;
  }
  if (!hit) {
    // Resize handles extend beyond the frame interior. Keep their existing
    // single-selection hit area before treating the point as empty page.
    if (SelectedElementCount() == 1 && selectionState_.Current().kind != LayoutElementKind::ScaleAnnotation) {
      layouts::Layout2DViewFrame frame;
      wxRect rect;
      if (GetSelectedFrame(frame) && GetFrameRect(GetDisplayedFrame(selectionState_.Current(),frame),rect)) {
        const auto mode = gui::layoutinteraction::HitTestFrame(
            {pos.x,pos.y}, {rect.x,rect.y,rect.width,rect.height});
        if (mode != FrameDragMode::None && mode != FrameDragMode::Move) return false;
      }
    }
    selectionState_.Clear();
    Refresh();
    return false; // Ordinary empty-page drag pans.
  }
  if (!selectionState_.Matches(*hit)) selectionState_.Select(hit->kind, hit->id);
  Refresh();
  if (SelectedElementCount() == 1 && hit->kind != LayoutElementKind::ScaleAnnotation) {
    layouts::Layout2DViewFrame frame;
    wxRect rect;
    if (GetElementFrame(*hit, frame) && GetFrameRect(GetDisplayedFrame(*hit, frame), rect)) {
      const auto mode = gui::layoutinteraction::HitTestFrame(
          {pos.x,pos.y}, {rect.x,rect.y,rect.width,rect.height});
      if (mode != FrameDragMode::Move && mode != FrameDragMode::None) return false;
    }
  }
  try {
    groupGesture_.Begin(currentLayout, selectionState_.Ordered(), pos.x, pos.y, viewportState_.Zoom(), snapToGrid_);
    groupClick_ = hit;
    if (!mouseCapture_.TryAcquire("frame-drag")) groupGesture_.Cancel();
  } catch (const std::exception &e) {
    wxLogWarning("%s", wxString::FromUTF8(e.what()));
  }
  return true;
}
bool LayoutViewerPanel::HandleSelectionMotion(wxMouseEvent &event, const wxPoint &pos) {
  if (marqueeStart_) {
    marqueeEnd_ = pos;
    Refresh();
    return true;
  }
  if (!groupGesture_.Active()) return false;
  if (event.Dragging()) {
    try {
      currentLayout = groupGesture_.Preview(pos.x, pos.y);
      InvalidateSelectionIndexCache();
      SetCursor(wxCursor(wxCURSOR_SIZING));
      Refresh(); // Placement only: retain scene capture and element textures.
    } catch (const std::exception &e) {
      wxLogWarning("%s", wxString::FromUTF8(e.what()));
      CancelFrameGesture();
      mouseCapture_.Release("frame-drag");
    }
  }
  return true;
}
bool LayoutViewerPanel::HandleSelectionUp(const wxPoint &pos) {
  if (marqueeStart_) marqueeEnd_ = pos;
  if (marqueeStart_) {
    const wxRect rect(*marqueeStart_, marqueeEnd_);
    const auto refs = gui::layoutselection::IntersectingFrames(
        SelectionFrames(), rect.x, rect.y, rect.width, rect.height);
    for (auto ref : refs) selectionState_.Add(ref);
    marqueeStart_.reset();
    mouseCapture_.Release("selection-marquee");
    Refresh();
    return true;
  }
  if (!groupGesture_.Active()) return false;
  if (groupGesture_.DeltaX() != 0 || groupGesture_.DeltaY() != 0) {
    currentLayout = groupGesture_.Original();
    InvalidateSelectionIndexCache();
  }
  groupGesture_.SamplePointer(pos.x, pos.y);
  const auto refs = groupGesture_.Refs();
  const double dx = groupGesture_.DeltaX(), dy = groupGesture_.DeltaY();
  groupGesture_.Cancel();
  mouseCapture_.Release("frame-drag");
  if (dx == 0 && dy == 0) {
    if (groupClick_) selectionState_.Select(groupClick_->kind, groupClick_->id);
    groupClick_.reset();
    RefreshAfterSelectionOnlyUpdate();
    return true;
  }
  groupClick_.reset();
  std::string error;
  if (!layouts::LayoutManager::Get().TranslateElements(currentLayout.name, refs, dx, dy, &error))
    wxLogWarning("%s", wxString::FromUTF8(error));
  ReloadDocumentPlacement();
  return true;
}

// Apply persisted placements without invalidating expensive scene captures.
void LayoutViewerPanel::ReloadDocumentPlacement() {
  for (const auto &page : layouts::LayoutManager::Get().GetLayouts().Items()) {
    if (page.name != currentLayout.name) continue;
    currentLayout = page;
    InvalidateSelectionIndexCache();
    selectionState_.Retain(BuildElementIdsByKind());
    Refresh();
    return;
  }
  selectionState_.Clear();
}

void LayoutViewerPanel::ApplyInspectorSnapshot(const layouts::LayoutDefinition &page,
                                               bool overlayOnly) {
  const auto ref = selectionState_.Current();
  if (ref.kind == LayoutElementKind::None || page.name != currentLayout.name) {
    SetLayoutDefinition(page);
    RequestFitToViewport();
    return;
  }
  ReloadDocumentPlacement();
  if (overlayOnly || ref.kind == LayoutElementKind::ScaleAnnotation) return;
  ++layoutVersion;
  captureInProgress = false;
  switch (ref.kind) {
  case LayoutElementKind::View2D: GetViewCache(ref.id).renderDirty = true; break;
  case LayoutElementKind::Legend: GetLegendCache(ref.id).renderDirty = true; break;
  case LayoutElementKind::EventTable: GetEventTableCache(ref.id).renderDirty = true; break;
  case LayoutElementKind::Text: GetTextCache(ref.id).renderDirty = true; break;
  case LayoutElementKind::Image: GetImageCache(ref.id).renderDirty = true; break;
  default: break;
  }
  RequestRenderRebuild();
}

bool LayoutViewerPanel::EditSelectedProperties() {
  if (SelectedElementCount() != 1) return false;
  wxCommandEvent event;
  switch (selectionState_.Current().kind) {
  case LayoutElementKind::View2D: OnEditView(event); break;
  case LayoutElementKind::Legend: OnEditLegend(event); break;
  case LayoutElementKind::EventTable: OnEditEventTable(event); break;
  case LayoutElementKind::Text: OnEditText(event); break;
  case LayoutElementKind::Image: OnEditImage(event); break;
  default: return false;
  }
  return true;
}
bool LayoutViewerPanel::AlignSelectedElements(alignment::Reference reference,
    alignment::Operation operation, bool origins) {
  if (groupGesture_.Active() || marqueeStart_ ||
      interactionSession_.DragMode() != FrameDragMode::None) {
    CancelFrameGesture();
    mouseCapture_.Release("frame-drag");
  }
  std::string error;
  if (!layouts::LayoutManager::Get().AlignElements(currentLayout.name,
      selectionState_.Ordered(), reference, operation, origins, &error)) {
    wxLogWarning("%s", wxString::FromUTF8(error));
    return false;
  }
  ReloadDocumentPlacement();
  return true;
}

void LayoutViewerPanel::DrawDocumentSelection() const {
  const auto outline = [](const wxRect &r) {
    glBegin(GL_LINE_LOOP);
    glVertex2d(r.GetLeft(), r.GetTop()); glVertex2d(r.GetRight()+1, r.GetTop());
    glVertex2d(r.GetRight()+1, r.GetBottom()+1); glVertex2d(r.GetLeft(), r.GetBottom()+1);
    glEnd();
  };
  wxRect combined;
  bool first = true;
  for (auto ref : selectionState_.Ordered()) {
    layouts::Layout2DViewFrame frame;
    wxRect rect;
    if (!GetElementFrame(ref, frame) || !GetFrameRect(GetDisplayedFrame(ref, frame), rect)) continue;
    if (first) { combined = rect; first = false; } else combined.Union(rect);
    const bool primary = ref == selectionState_.Current();
    glColor4ub(primary ? 30 : 60, primary ? 110 : 160, 240, 255);
    glLineWidth(primary ? 2.0f : 1.0f);
    outline(rect);
  }
  glLineWidth(1.0f);
  glColor4ub(60,160,240,255);
  if (SelectedElementCount() > 1 && !first) { combined.Inflate(4); outline(combined); }
  if (marqueeStart_) outline(wxRect(*marqueeStart_, marqueeEnd_));
}

void LayoutViewerPanel::DrawElementOutline(const wxRect &rect,
    const layouts::LayoutElementAppearance &appearance, bool visible, bool selected) const {
  if (!visible && !selected) return;
  const double x = rect.GetLeft(), y = rect.GetTop();
  const double right = x + rect.GetWidth(), bottom = y + rect.GetHeight();
  const bool custom = visible && appearance.HasCustomOutline();
  const double halfStroke = custom
      ? appearance.outlineWidthPt.value_or(layouts::kDefaultOutlineWidthPt) *
            viewportState_.Zoom() / 2.0
      : 0.0;
  if (custom) {
    const auto color = appearance.outlineColor.value_or(layouts::kLayoutBlack);
    glColor4ub(color[0], color[1], color[2], 255);
    const double innerTop = std::min(y + halfStroke, (y + bottom) / 2.0);
    const double innerBottom = std::max(bottom - halfStroke, innerTop);
    const double innerLeft = std::min(x + halfStroke, (x + right) / 2.0);
    const double innerRight = std::max(right - halfStroke, innerLeft);
    glBegin(GL_QUADS);
    const auto bar = [](double l, double t, double r, double b) {
      glVertex2d(l, t); glVertex2d(r, t); glVertex2d(r, b); glVertex2d(l, b);
    };
    bar(x - halfStroke, y - halfStroke, right + halfStroke, innerTop);
    bar(x - halfStroke, innerBottom, right + halfStroke, bottom + halfStroke);
    bar(x - halfStroke, innerTop, innerLeft, innerBottom);
    bar(innerRight, innerTop, right + halfStroke, innerBottom);
    glEnd();
  }
  if (selected || !custom) {
    const double offset = custom ? halfStroke + 2.0 : 0.0;
    glColor4ub(selected ? 60 : 160, 160, selected ? 240 : 160, 255);
    glLineWidth(selected ? 2.0f : 1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2d(x - offset, y - offset);
    glVertex2d(right + offset, y - offset);
    glVertex2d(right + offset, bottom + offset);
    glVertex2d(x - offset, bottom + offset);
    glEnd();
    glLineWidth(1.0f);
  }
  if (selected) DrawSelectionHandles(rect);
}
