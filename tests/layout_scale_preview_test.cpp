// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_scale_preview.h"
#include "layout_properties_provider.h"
#include "LayoutScaleTypography.h"
#include "projectutils.h"
#include "typography/font_resources.h"

#include <cassert>

void TestLayoutScalePreview() {
  using namespace layouts;
  LayoutDefinition page;
  page.name = "Scale preview";
  auto &view = page.view2dViews.emplace_back();
  view.id = 1;
  view.scaleMode = ViewportScaleMode::Fixed;
  view.physicalScale = PhysicalViewport{50};
  view.frame = {0, 0, 400, 200};
  auto &item = page.scaleAnnotations.emplace_back();
  item.id = 1;
  item.source.id = view.id;
  item.presentation = ScalePresentation::Both;
  item.dark = {190, 20, 10};
  item.light = {20, 190, 10};
  const auto mapping = ResolveScaleAnnotation(page, item);
  const auto fonts = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  const auto plan = ShapeScaleAnnotation(item, mapping, Units::DistanceUnitSystem::Metric, *fonts);
  for (const double resolution : {1.0, 2.0, 3.0}) {
    const auto image = gui::RenderLayoutScalePreview(item, mapping, Units::DistanceUnitSystem::Metric, resolution);
    assert(image.IsOk() && image.HasAlpha());
    const auto sample = [&](const ScaleRectangle &rect) {
      return wxPoint{int((rect.x + rect.width / 2) * image.GetWidth() / plan.frame.width),
                     int((rect.y + rect.height / 2) * image.GetHeight() / plan.frame.height)};
    };
    for (int index = 0; index < item.subdivisions; ++index) {
      const auto &rect = plan.rectangles[index];
      const auto p = sample(rect);
      assert(image.GetAlpha(p.x, p.y) == 255);
      assert(image.GetRed(p.x, p.y) == rect.color[0] && image.GetGreen(p.x, p.y) == rect.color[1]);
    }
    assert(image.GetAlpha(image.GetWidth() - 3, 2) == 0);
  }

  using namespace gui::layoutproperties;
  const Context context{page.name, {{LayoutElementKind::ScaleAnnotation, item.id}}, 0,
                        Units::DistanceUnitSystem::Imperial};
  const auto sheet = Build(&page, context);
  assert(sheet.sections.size() == 4);
  const auto &geometry = sheet.sections.front().rows;
  assert(geometry[0].editable && geometry[1].editable && !geometry[2].editable && !geometry[3].editable);
  const auto &rows = sheet.sections.back().rows;
  const auto distance = std::ranges::find(rows, ScaleDistance, &gui::properties::Row::id);
  assert(distance != rows.end() && distance->label.Contains("(ft)"));
  view.scaleMode = ViewportScaleMode::Free;
  assert(ResolveScaleAnnotation(page, item).status == ScaleStatus::Resolved);
  auto label = item;
  label.presentation = ScalePresentation::Label;
  label.prefix = "Échelle —";
  const auto labelPlan = ShapeScaleAnnotation(label, mapping, Units::DistanceUnitSystem::Metric, *fonts);
  const auto image = gui::RenderLayoutScalePreview(label, mapping, Units::DistanceUnitSystem::Metric, 4);
  assert(image.IsOk() && labelPlan.texts.size() == 1);
  const auto &text = labelPlan.texts.front();
  assert(text.run.glyphs.size() == 14);
  for (const auto &glyph : text.run.glyphs) {
    if (glyph.ink.right <= glyph.ink.left || glyph.ink.top <= glyph.ink.bottom) continue;
    const auto pixelX = [&](double x) { return x * image.GetWidth() / labelPlan.frame.width; };
    const auto pixelY = [&](double y) { return y * image.GetHeight() / labelPlan.frame.height; };
    const int left = static_cast<int>(std::floor(pixelX(text.x + glyph.x + glyph.offsetX + glyph.ink.left)));
    const int right = static_cast<int>(std::ceil(pixelX(text.x + glyph.x + glyph.offsetX + glyph.ink.right)));
    const double baseline = text.baseline - glyph.baseline - glyph.offsetY;
    const int top = static_cast<int>(std::floor(pixelY(baseline - glyph.ink.top)));
    const int bottom = static_cast<int>(std::ceil(pixelY(baseline - glyph.ink.bottom)));
    assert(left > 0 && right < image.GetWidth() && top > 0 && bottom < image.GetHeight());
    int coverage = 0;
    for (int y = top; y < bottom; ++y)
      for (int x = left; x < right; ++x)
        coverage += image.GetAlpha(x, y) > 80;
    assert(coverage > 0);
  }
  view.camera.zoom = 0;
  const auto unresolved = gui::RenderLayoutScalePreview(item,
      ResolveScaleAnnotation(page, item), Units::DistanceUnitSystem::Metric);
  assert(unresolved.IsOk());
  assert(unresolved.GetRed(unresolved.GetWidth() - 3, 2) == 255);
  assert(unresolved.GetGreen(unresolved.GetWidth() - 3, 2) == 247);
}
