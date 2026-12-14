#include "fixture_label_preview.h"
#include "symbols/svg_symbol_presentation.h"

void FixtureLabelPreview::RebuildComposition() {
  if (!fonts_) { composition_ = {}; return; }
  const auto current = typography::GetFontCatalog(fonts_->resourceRoot);
  if (current != fonts_->catalog) {
    const auto root = fonts_->resourceRoot;
    fonts_.emplace(root);
  }
  displayedStyles_ = viewer2d::ResolveEditableFieldStyles(cfg_, styles_, fixture_.uuid, view_, *fonts_, &fixture_);
  composition_ = viewer2d::ComposeFixtureLabels(cfg_, styles_, fixture_, view_, bounds_, *fonts_);
}

label_preview::Point FixtureLabelPreview::SymbolPoint(const PerastageSvgPoint &v) const {
  const double x = (v.x + symbol_->offsetXmm - symbolAnchor_.x) / 1000;
  const double y = (v.y + symbol_->offsetYmm - symbolAnchor_.y) / 1000;
  return {symbolTransform_.a*x + symbolTransform_.c*y, symbolTransform_.b*x + symbolTransform_.d*y};
}

void FixtureLabelPreview::UpdateSymbolBounds() {
  fitBounds_ = bounds_;
  if (symbol_) {
    const auto anchor = symbols::SvgPresentationAnchor(*symbol_);
    symbolAnchor_ = {anchor[0],anchor[1]};
    const auto include = [&](const auto &points, double radius) {
      for (const auto &v : points) {
        const auto p = SymbolPoint(v);
        label_preview::Include(fitBounds_, {p.x-radius,p.y-radius,p.x+radius,p.y+radius});
      }
    };
    symbols::VisitSvgPresentation(*symbol_,
        [&](const auto &polygon) { include(polygon.points, 0); },
        [&](const auto &line) { include(line.points, line.strokeWidthMm.value_or(0)/2000); });
  }
}

viewer2d::LabelFieldStyle FixtureLabelPreview::ResolveEditingStyle(
    const viewer2d::FixtureLabelOverrideMap &styles, const std::string &uuid,
    int view, int field) const {
  if (!fonts_) return viewer2d::ResolveFieldStyle(cfg_, styles, uuid, view, field);
  return viewer2d::ResolveEditableFieldStyles(cfg_, styles, uuid, view, *fonts_)[field];
}
