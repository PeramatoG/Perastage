// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_scale_preview.h"
#include "layout_properties_provider.h"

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
  const auto plan = ComposeScaleAnnotation(item, mapping, Units::DistanceUnitSystem::Metric);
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
  const auto unresolved = gui::RenderLayoutScalePreview(item,
      ResolveScaleAnnotation(page, item), Units::DistanceUnitSystem::Metric);
  assert(unresolved.IsOk());
  assert(unresolved.GetRed(unresolved.GetWidth() - 3, 2) == 255);
  assert(unresolved.GetGreen(unresolved.GetWidth() - 3, 2) == 247);
}
