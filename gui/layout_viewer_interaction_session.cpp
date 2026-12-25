#include "layout_viewer_interaction_session.h"

#include "layout_snap_grid.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int kHandleSize = 10;
constexpr int kHandleHoverPadding = 6;
constexpr int kMinimumFrameSize = 24;

// Reports whether a point lies in a rectangle using inclusive pixel origins.
bool Contains(gui::layoutinteraction::Rect rect,
              gui::layoutinteraction::Point point) {
  return rect.width > 0 && rect.height > 0 && point.x >= rect.x &&
         point.y >= rect.y && point.x < rect.x + rect.width &&
         point.y < rect.y + rect.height;
}

} // namespace

namespace gui::layoutinteraction {

// Starts a frame-edit gesture from the supplied pointer and frame snapshot.
void LayoutViewerInteractionSession::BeginFrameDrag(
    FrameDragMode mode, Point pointer,
    const layouts::Layout2DViewFrame &frame) {
  dragMode_ = mode;
  dragStartPointer_ = pointer;
  dragStartFrame_ = frame;
  deferredResize_.reset();
  isPanning_ = false;
}

// Finalizes only a real gesture change; clicks never snap existing geometry.
std::optional<layouts::Layout2DViewFrame>
LayoutViewerInteractionSession::FinalFrame(
    const layouts::Layout2DViewFrame &preview) const {
  const auto equal = [](const auto &a, const auto &b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
  };
  if (dragMode_ == FrameDragMode::None || equal(preview, dragStartFrame_))
    return std::nullopt;
  return preview;
}

// Returns the session to a neutral state after a completed frame edit.
void LayoutViewerInteractionSession::CompleteFrameDrag() {
  dragMode_ = FrameDragMode::None;
  deferredResize_.reset();
}

// Records the frame interaction currently under the pointer.
void LayoutViewerInteractionSession::UpdateHoverMode(FrameDragMode mode) {
  hoverMode_ = mode;
}

// Stores the latest resize preview without mutating the layout model.
void LayoutViewerInteractionSession::SetDeferredResize(
    const layouts::Layout2DViewFrame &frame) {
  deferredResize_ = frame;
}

// Starts a viewport pan gesture at the supplied pointer.
void LayoutViewerInteractionSession::BeginPan(Point pointer) {
  isPanning_ = true;
  lastPanPointer_ = pointer;
  dragMode_ = FrameDragMode::None;
  deferredResize_.reset();
}

// Advances a pan gesture and returns its pointer delta.
Point LayoutViewerInteractionSession::UpdatePan(Point pointer) {
  const Point delta{pointer.x - lastPanPointer_.x,
                    pointer.y - lastPanPointer_.y};
  lastPanPointer_ = pointer;
  return delta;
}

// Ends the active viewport pan gesture.
void LayoutViewerInteractionSession::EndPan() { isPanning_ = false; }

// Cancels all gesture state after native mouse capture is lost.
void LayoutViewerInteractionSession::CancelAfterCaptureLoss() {
  isPanning_ = false;
  dragMode_ = FrameDragMode::None;
  deferredResize_.reset();
}

// Clears pointer interaction state when the represented layout is replaced.
void LayoutViewerInteractionSession::ResetForLayoutReplacement() {
  CancelAfterCaptureLoss();
  hoverMode_ = FrameDragMode::None;
}

// Returns the active frame drag mode.
FrameDragMode LayoutViewerInteractionSession::DragMode() const {
  return dragMode_;
}

// Returns the current frame hover mode.
FrameDragMode LayoutViewerInteractionSession::HoverMode() const {
  return hoverMode_;
}

// Returns the pointer position captured at frame-drag start.
Point LayoutViewerInteractionSession::DragStartPointer() const {
  return dragStartPointer_;
}

// Returns the frame snapshot captured at frame-drag start.
const layouts::Layout2DViewFrame &
LayoutViewerInteractionSession::DragStartFrame() const {
  return dragStartFrame_;
}

// Returns the current resize preview, if any.
const std::optional<layouts::Layout2DViewFrame> &
LayoutViewerInteractionSession::DeferredResize() const {
  return deferredResize_;
}

// Reports whether the viewport is currently being panned.
bool LayoutViewerInteractionSession::IsPanning() const { return isPanning_; }

// Shares handle geometry between painting and pointer hit testing.
std::array<ResizeHandle, 8> FrameResizeHandles(Rect frame) {
  const int left = frame.x, right = frame.x + frame.width - 1;
  const int top = frame.y, bottom = frame.y + frame.height - 1;
  const int midX = left + frame.width / 2, midY = top + frame.height / 2;
  const auto handle = [](FrameDragMode mode, int x, int y) {
    return ResizeHandle{mode, {x - kHandleSize / 2, y - kHandleSize / 2,
                               kHandleSize, kHandleSize}};
  };
  return {handle(FrameDragMode::ResizeCorner, right, bottom),
          handle(FrameDragMode::ResizeTopLeft, left, top),
          handle(FrameDragMode::ResizeTopRight, right, top),
          handle(FrameDragMode::ResizeBottomLeft, left, bottom),
          handle(FrameDragMode::ResizeRight, right, midY),
          handle(FrameDragMode::ResizeBottom, midX, bottom),
          handle(FrameDragMode::ResizeLeft, left, midY),
          handle(FrameDragMode::ResizeTop, midX, top)};
}

// Resolves frame interior and resize-handle hits using editor tolerances.
FrameDragMode HitTestFrame(Point pointer, Rect frame) {
  for (const auto &handle : FrameResizeHandles(frame)) {
    auto bounds = handle.bounds;
    bounds.x -= kHandleHoverPadding;
    bounds.y -= kHandleHoverPadding;
    bounds.width += 2 * kHandleHoverPadding;
    bounds.height += 2 * kHandleHoverPadding;
    if (Contains(bounds, pointer)) return handle.mode;
  }
  return Contains(frame, pointer) ? FrameDragMode::Move : FrameDragMode::None;
}

// Computes the unsnapped candidate frame for a pointer drag.
layouts::Layout2DViewFrame ComputeDraggedFrame(
    FrameDragMode mode, const layouts::Layout2DViewFrame &startFrame,
    Point startPointer, Point currentPointer, double zoom,
    std::optional<double> imageAspectRatio, bool snap, double gridStepMm) {
  const bool moving = mode == FrameDragMode::Move;
  const bool left = mode == FrameDragMode::ResizeLeft ||
      mode == FrameDragMode::ResizeTopLeft || mode == FrameDragMode::ResizeBottomLeft;
  const bool top = mode == FrameDragMode::ResizeTop ||
      mode == FrameDragMode::ResizeTopLeft || mode == FrameDragMode::ResizeTopRight;
  if (left || top) {
    // Reflect the gesture into the existing right/bottom resize policy.
    auto reflected = startFrame;
    if (left) reflected.x = -startFrame.x - startFrame.width;
    if (top) reflected.y = -startFrame.y - startFrame.height;
    const auto canonical = mode == FrameDragMode::ResizeLeft ? FrameDragMode::ResizeRight :
        mode == FrameDragMode::ResizeTop ? FrameDragMode::ResizeBottom : FrameDragMode::ResizeCorner;
    if (left) { startPointer.x = -startPointer.x; currentPointer.x = -currentPointer.x; }
    if (top) { startPointer.y = -startPointer.y; currentPointer.y = -currentPointer.y; }
    auto result = ComputeDraggedFrame(canonical, reflected, startPointer, currentPointer,
                                     zoom, imageAspectRatio, snap, gridStepMm);
    if (left) result.x = -result.x - result.width;
    if (top) result.y = -result.y - result.height;
    return result;
  }
  auto delta = [&](int origin, int pixels) {
    const double points = pixels / zoom;
    return static_cast<int>(std::lround(snap ? GridDelta(origin, points, gridStepMm) : points));
  };
  const Point logicalDelta{
      delta(startFrame.x + (moving ? 0 : startFrame.width), currentPointer.x - startPointer.x),
      delta(startFrame.y + (moving ? 0 : startFrame.height), currentPointer.y - startPointer.y)};
  if (!logicalDelta.x && !logicalDelta.y) return startFrame;
  layouts::Layout2DViewFrame frame = startFrame;
  if (mode == FrameDragMode::Move) {
    frame.x += logicalDelta.x;
    frame.y += logicalDelta.y;
    return frame;
  }

  const double ratio = imageAspectRatio.value_or(0.0);
  if (ratio > 0.0) {
    const bool useHeight =
        mode == FrameDragMode::ResizeBottom ||
        (mode == FrameDragMode::ResizeCorner &&
         std::abs(logicalDelta.y) > std::abs(logicalDelta.x));
    if (mode == FrameDragMode::ResizeRight ||
        mode == FrameDragMode::ResizeCorner) {
      frame.width =
          std::max(kMinimumFrameSize, startFrame.width + logicalDelta.x);
      frame.height = std::max(
          kMinimumFrameSize,
          static_cast<int>(std::lround(frame.width / ratio)));
    }
    if (mode == FrameDragMode::ResizeBottom ||
        mode == FrameDragMode::ResizeCorner) {
      const int candidateHeight =
          std::max(kMinimumFrameSize, startFrame.height + logicalDelta.y);
      const int candidateWidth = std::max(
          kMinimumFrameSize,
          static_cast<int>(std::lround(candidateHeight * ratio)));
      if (mode == FrameDragMode::ResizeBottom ||
          std::abs(logicalDelta.y) > std::abs(logicalDelta.x)) {
        frame.height = candidateHeight;
        frame.width = candidateWidth;
      }
    }
    if (useHeight) {
      frame.height = std::max(kMinimumFrameSize, frame.height);
      frame.width = std::max(
          kMinimumFrameSize,
          static_cast<int>(std::lround(frame.height * ratio)));
    } else {
      frame.width = std::max(kMinimumFrameSize, frame.width);
      frame.height = std::max(
          kMinimumFrameSize,
          static_cast<int>(std::lround(frame.width / ratio)));
    }
    return frame;
  }

  if (mode == FrameDragMode::ResizeRight ||
      mode == FrameDragMode::ResizeCorner) {
    frame.width =
        std::max(kMinimumFrameSize, startFrame.width + logicalDelta.x);
  }
  if (mode == FrameDragMode::ResizeBottom ||
      mode == FrameDragMode::ResizeCorner) {
    frame.height =
        std::max(kMinimumFrameSize, startFrame.height + logicalDelta.y);
  }
  return frame;
}

} // namespace gui::layoutinteraction
