#include "fixture_label_preview.h"

void FixtureLabelPreview::SetActiveField(int field) {
  field = std::clamp(field, 0, fixture_labels::count - 1);
  if (field == activeField_) return;
  CancelDrag();
  activeField_ = field;
  hover_ = false;
  Refresh(false);
}
void FixtureLabelPreview::SetDarkBackground(bool dark) {
  darkBackground_ = dark;
  Refresh(false);
}
bool FixtureLabelPreview::HitSelected(const wxPoint &pointer) const {
  return size_t(activeField_) < composition_.fields.size() && composition_.fields[activeField_] &&
      previewTransform_.scale > 0 && composition_.fields[activeField_]->Contains(
          (pointer.x-previewTransform_.centerX)/previewTransform_.scale,
          (previewTransform_.centerY-pointer.y)/previewTransform_.scale);
}
void FixtureLabelPreview::BindNavigation() {
  const auto manual = [this] {
    autoZoom_ = fitOnce_ = false;
    if (manual_) manual_();
  };
  Bind(wxEVT_MOUSEWHEEL, [this, manual](wxMouseEvent &e) {
    if (drag_.Active() || pan_ || !e.GetWheelDelta() || !e.GetWheelRotation()) return;
    manual();
    previewTransform_.ZoomAt({double(e.GetX()), double(e.GetY())},
                             double(e.GetWheelRotation())/e.GetWheelDelta());
    Refresh(false);
  });
  Bind(wxEVT_MIDDLE_DOWN, [this, manual](wxMouseEvent &e) {
    if (drag_.Active() || pan_ || !mouseCapture_.TryAcquire("preview pan")) return;
    SetFocus();
    manual();
    pan_ = e.GetPosition();
  });
  Bind(wxEVT_MIDDLE_UP, [this](wxMouseEvent &e) {
    if (!pan_) return;
    MouseMove(e);
    CancelDrag();
  });
}
void FixtureLabelPreview::MouseDown(wxMouseEvent &event) {
  if (pan_ || !HitSelected(event.GetPosition()) || !mouseCapture_.TryAcquire("label drag")) return;
  SetFocus();
  drag_.Begin({static_cast<double>(event.GetX()), static_cast<double>(event.GetY())},
              displayedStyles_[activeField_], previewTransform_.scale);
  if (dragCallback_)
    dragCallback_(label_preview::DragPhase::Begin, displayedStyles_[activeField_]);
  Refresh(false);
}
void FixtureLabelPreview::MouseMove(wxMouseEvent &event) {
  if (pan_) {
    const auto delta = event.GetPosition() - *pan_;
    previewTransform_.Pan(delta.x, delta.y);
    pan_ = event.GetPosition();
    Refresh(false);
    return;
  }
  if (drag_.Active()) {
    const auto style = drag_.Move({static_cast<double>(event.GetX()),
                                   static_cast<double>(event.GetY())});
    if (style && dragCallback_)
      dragCallback_(label_preview::DragPhase::Move, *style);
    Refresh(false);
    return;
  }
  const bool hit = HitSelected(event.GetPosition());
  if (hover_ != hit) {
    hover_ = hit;
    SetCursor(hit ? wxCURSOR_HAND : wxCURSOR_ARROW);
    Refresh(false);
  }
}
void FixtureLabelPreview::MouseUp(wxMouseEvent &event) {
  if (!drag_.Active()) return;
  MouseMove(event);
  const bool changed = drag_.Changed();
  drag_.Finish();
  if (mouseCapture_.IsOwned()) mouseCapture_.Release("label drag end");
  if (dragCallback_)
    dragCallback_(changed ? label_preview::DragPhase::End : label_preview::DragPhase::Cancel,
                  displayedStyles_[activeField_]);
  Refresh(false);
}
void FixtureLabelPreview::CancelDrag() {
  if (pan_) {
    pan_.reset();
    if (mouseCapture_.IsOwned()) mouseCapture_.Release("preview pan");
  }
  if (!drag_.Active()) return;
  drag_.Finish();
  if (mouseCapture_.IsOwned()) mouseCapture_.Release("label drag cancel");
  if (dragCallback_)
    dragCallback_(label_preview::DragPhase::Cancel, displayedStyles_[activeField_]);
  Refresh(false);
}
void FixtureLabelPreview::CaptureLost(wxMouseCaptureLostEvent &) {
  mouseCapture_.AbandonOnLoss("label drag");
  CancelDrag();
}
