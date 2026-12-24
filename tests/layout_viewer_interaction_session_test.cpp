#include "layout_viewer_interaction_session.h"

#include <cassert>

namespace {
using gui::layoutinteraction::FrameDragMode;
using gui::layoutinteraction::LayoutViewerInteractionSession;
using gui::layoutinteraction::Point;
using gui::layoutinteraction::Rect;

// Reports whether two layout frames contain identical geometry.
bool FramesEqual(const layouts::Layout2DViewFrame &lhs,
                 const layouts::Layout2DViewFrame &rhs) {
  return lhs.x == rhs.x && lhs.y == rhs.y && lhs.width == rhs.width &&
         lhs.height == rhs.height;
}

// Verifies transient frame, hover, pan, completion, and reset state.
void TestSessionLifecycle() {
  LayoutViewerInteractionSession session;
  assert(session.DragMode() == FrameDragMode::None);
  assert(session.HoverMode() == FrameDragMode::None);
  assert(!session.IsPanning());
  assert(!session.DeferredResize());

  const layouts::Layout2DViewFrame start{10, 20, 100, 80};
  session.UpdateHoverMode(FrameDragMode::ResizeRight);
  session.BeginFrameDrag(FrameDragMode::ResizeCorner, {30, 40}, start);
  assert(session.DragMode() == FrameDragMode::ResizeCorner);
  assert(session.HoverMode() == FrameDragMode::ResizeRight);
  assert(session.DragStartPointer().x == 30);
  assert(FramesEqual(session.DragStartFrame(), start));
  session.SetDeferredResize({10, 20, 120, 90});
  assert(session.DeferredResize()->width == 120);
  session.CompleteFrameDrag();
  assert(session.DragMode() == FrameDragMode::None);
  assert(!session.DeferredResize());

  session.BeginPan({5, 7});
  assert(session.IsPanning());
  const Point delta = session.UpdatePan({2, 12});
  assert(delta.x == -3 && delta.y == 5);
  session.EndPan();
  assert(!session.IsPanning());

  session.BeginFrameDrag(FrameDragMode::Move, {1, 2}, start);
  session.CancelAfterCaptureLoss();
  assert(session.DragMode() == FrameDragMode::None);
  assert(!session.IsPanning());
  session.UpdateHoverMode(FrameDragMode::Move);
  session.ResetForLayoutReplacement();
  assert(session.HoverMode() == FrameDragMode::None);
}

// Verifies clicks, pointer round trips, free movement and cancellation.
void TestGestureCommit() {
  LayoutViewerInteractionSession session;
  const layouts::Layout2DViewFrame unsnapped{12, 17, 102, 79};
  session.BeginFrameDrag(FrameDragMode::Move, {0, 0}, unsnapped);
  assert(!session.FinalFrame(unsnapped));
  assert(session.FinalFrame({32, 17, 102, 79}));
  assert(!session.FinalFrame(unsnapped));
  session.CancelAfterCaptureLoss();
  assert(!session.FinalFrame({32, 17, 102, 79}));
  const layouts::Layout2DViewFrame snapped{10, 20, 100, 80};
  session.BeginFrameDrag(FrameDragMode::Move, {0, 0}, snapped);
  assert(session.FinalFrame({11, 20, 100, 80}));
  const auto move = session.FinalFrame({24, 26, 100, 80});
  assert(move && FramesEqual(*move, {24, 26, 100, 80}));
  session.CompleteFrameDrag();
  assert(!session.FinalFrame({24, 26, 100, 80}));
  session.BeginFrameDrag(FrameDragMode::ResizeCorner, {0, 0}, unsnapped);
  assert(!session.FinalFrame(unsnapped));
  session.SetDeferredResize({12, 17, 121, 94});
  const auto resize = session.FinalFrame(*session.DeferredResize());
  assert(resize && FramesEqual(*resize, {12, 17, 121, 94}));
  session.CancelAfterCaptureLoss();
  assert(!session.DeferredResize());
}

// Verifies resize handles, interior movement, padding boundaries, and misses.
void TestHitTesting() {
  const Rect frame{100, 100, 100, 80};
  for (const auto &handle : gui::layoutinteraction::FrameResizeHandles(frame)) {
    const auto &r = handle.bounds;
    assert(gui::layoutinteraction::HitTestFrame(
        {r.x + r.width / 2, r.y + r.height / 2}, frame) == handle.mode);
  }
  assert(gui::layoutinteraction::HitTestFrame({120, 120}, frame) ==
         FrameDragMode::Move);
  assert(gui::layoutinteraction::HitTestFrame({199, 140}, frame) ==
         FrameDragMode::ResizeRight);
  assert(gui::layoutinteraction::HitTestFrame({150, 179}, frame) ==
         FrameDragMode::ResizeBottom);
  assert(gui::layoutinteraction::HitTestFrame({199, 179}, frame) ==
         FrameDragMode::ResizeCorner);
  assert(gui::layoutinteraction::HitTestFrame({50, 50}, frame) ==
         FrameDragMode::None);
  assert(gui::layoutinteraction::HitTestFrame({188, 129}, frame) ==
         FrameDragMode::ResizeRight);
  assert(gui::layoutinteraction::HitTestFrame({210, 129}, frame) ==
         FrameDragMode::None);
  assert(gui::layoutinteraction::HitTestFrame({103, 103}, {100, 100, 8, 8}) ==
         FrameDragMode::ResizeCorner);
}

// Verifies move and ordinary resize geometry at multiple zoom levels.
void TestFrameGeometry() {
  const layouts::Layout2DViewFrame start{10, 20, 100, 80};
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::Move, start, {0, 0}, {20, -10}, 1.0),
                     {30, 10, 100, 80}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::Move, start, {0, 0}, {-20, 10}, 2.0),
                     {0, 25, 100, 80}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::Move, start, {0, 0}, {5, 5}, 0.5),
                     {20, 30, 100, 80}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeRight, start, {0, 0}, {30, 9},
                         1.0),
                     {10, 20, 130, 80}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeBottom, start, {0, 0}, {9, 30},
                         1.0),
                     {10, 20, 100, 110}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeCorner, start, {0, 0}, {30, 40},
                         1.0),
                     {10, 20, 130, 120}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeCorner, start, {0, 0},
                         {-1000, -1000}, 1.0),
                     {10, 20, 24, 24}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::None, start, {0, 0}, {50, 50}, 1.0),
                     start));
}

// Verifies the existing width-, height-, and dominant-axis image ratio rules.
void TestAspectRatioGeometry() {
  const layouts::Layout2DViewFrame start{10, 20, 100, 50};
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeRight, start, {0, 0}, {20, 5},
                         1.0, 2.0),
                     {10, 20, 120, 60}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeBottom, start, {0, 0}, {5, 20},
                         1.0, 2.0),
                     {10, 20, 140, 70}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeCorner, start, {0, 0}, {30, 10},
                         1.0, 2.0),
                     {10, 20, 130, 65}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeCorner, start, {0, 0}, {10, 30},
                         1.0, 2.0),
                     {10, 20, 160, 80}));
  assert(FramesEqual(gui::layoutinteraction::ComputeDraggedFrame(
                         FrameDragMode::ResizeRight, start, {0, 0}, {-200, 0},
                         1.0, 2.0),
                     {10, 20, 24, 24}));
}

// Snap paper coordinates during the preview, never a second time on release.
void TestGrid() {
  using gui::layoutinteraction::ComputeDraggedFrame;
  const layouts::Layout2DViewFrame frame{12, -7, 100, 50};
  auto drag = [&](FrameDragMode mode, int x, int y, double zoom, bool grid) {
    return ComputeDraggedFrame(mode, frame, {0, 0}, {x, y}, zoom, 2.0, grid);
  };
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeRight, frame,
      {0, 0}, {24, 0}, 2, 2.0, true, 5.0), {12, -7, 116, 58}));
  assert(FramesEqual(drag(FrameDragMode::Move, 0, 0, 1, true), frame));
  assert(FramesEqual(drag(FrameDragMode::Move, 12, -7, 1, false), {24, -14, 100, 50}));
  assert(FramesEqual(drag(FrameDragMode::Move, 24, -14, 2, true), {23, -11, 100, 50}));
  assert(FramesEqual(drag(FrameDragMode::ResizeRight, 12, 0, 1, true),
                     {12, -7, 113, 57}));
  assert(FramesEqual(drag(FrameDragMode::ResizeBottom, 0, 12, 1, true),
                     {12, -7, 128, 64}));
}

// Verifies frame candidates can be applied without changing sibling elements.
void TestElementFrameIsolation() {
  layouts::Layout2DViewFrame view{10, 20, 100, 80};
  layouts::Layout2DViewFrame legend{200, 210, 120, 90};
  layouts::Layout2DViewFrame eventTable{300, 310, 130, 100};
  layouts::Layout2DViewFrame text{400, 410, 140, 110};
  layouts::Layout2DViewFrame image{500, 510, 160, 80};

  const layouts::Layout2DViewFrame originalLegend = legend;
  view = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::Move, view, {0, 0}, {25, -15}, 1.0);
  assert(FramesEqual(view, {35, 5, 100, 80}));
  assert(FramesEqual(legend, originalLegend));

  view = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::ResizeCorner, view, {0, 0}, {20, 30}, 1.0);
  assert(FramesEqual(view, {35, 5, 120, 110}));
  assert(FramesEqual(legend, originalLegend));

  legend = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::Move, legend, {0, 0}, {-10, 15}, 1.0);
  legend = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::ResizeRight, legend, {0, 0}, {20, 0}, 1.0);
  assert(FramesEqual(legend, {190, 225, 140, 90}));

  eventTable = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::Move, eventTable, {0, 0}, {5, 7}, 1.0);
  text = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::Move, text, {0, 0}, {-8, 3}, 1.0);
  image = gui::layoutinteraction::ComputeDraggedFrame(
      FrameDragMode::Move, image, {0, 0}, {12, -6}, 1.0, 2.0);
  assert(FramesEqual(eventTable, {305, 317, 130, 100}));
  assert(FramesEqual(text, {392, 413, 140, 110}));
  assert(FramesEqual(image, {512, 504, 160, 80}));
}
} // namespace

// Runs deterministic interaction-session and frame-policy checks.
int main() {
  TestSessionLifecycle();
  TestGestureCommit();
  TestHitTesting();
  TestFrameGeometry();
  TestAspectRatioGeometry();
  const layouts::Layout2DViewFrame start{10, 20, 100, 80};
  using gui::layoutinteraction::ComputeDraggedFrame;
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeLeft, start,
      {0, 0}, {-20, 0}, 1), {-10, 20, 120, 80}));
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeTop, start,
      {0, 0}, {0, -20}, 1), {10, 0, 100, 100}));
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeTopLeft, start,
      {0, 0}, {-20, -30}, 1), {-10, -10, 120, 110}));
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeTopRight, start,
      {0, 0}, {20, -30}, 1), {10, -10, 120, 110}));
  assert(FramesEqual(ComputeDraggedFrame(FrameDragMode::ResizeBottomLeft, start,
      {0, 0}, {-20, 30}, 1), {-10, 20, 120, 110}));
  TestGrid();
  TestElementFrameIsolation();
  return 0;
}
