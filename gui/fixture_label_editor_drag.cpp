#include "fixture_label_editor.h"
#include "fixture_label_preview.h"

void FixtureLabelEditor::OnPreviewDrag(label_preview::DragPhase phase,
                                      const viewer2d::LabelFieldStyle &style) {
  if (phase == label_preview::DragPhase::Begin) {
    dragDraft_ = draft_;
    changedBeforeDrag_ = changed_;
    if (scope_->GetSelection() == 1 && selection_.size() > 1) {
      // Capture each field once. Moving the selection must preserve individual
      // fonts, rotations, visibility and other inherited presentation settings.
      const auto effective = EffectiveDraft();
      for (const auto &id : selection_)
        draft_[id].fieldStyles[view_->GetSelection()][SelectedField()] =
            preview_->ResolveEditingStyle(effective, id, view_->GetSelection(), SelectedField());
    }
    return;
  }
  if (phase == label_preview::DragPhase::Cancel) {
    if (dragDraft_) {
      draft_ = std::move(*dragDraft_);
      changed_ = changedBeforeDrag_;
    }
    dragDraft_.reset();
    LoadField();
    return;
  }
  if (phase == label_preview::DragPhase::End) {
    dragDraft_.reset();
    return;
  }
  const auto ids = scope_->GetSelection() == 0
      ? std::vector<std::string>{viewer2d::kLabelDefaultsKey} : selection_;
  for (const auto &id : ids) {
    auto &field = draft_[id].fieldStyles[view_->GetSelection()][SelectedField()];
    if (!field) field = style;
    field->x = style.x;
    field->y = style.y;
  }
  changed_ = true;
  LoadField();
}
