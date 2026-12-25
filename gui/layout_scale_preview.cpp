// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_scale_preview.h"

#include "LayoutScaleTypography.h"
#include "document_text_renderer.h"
#include "layout_element_surface.h"
#include "projectutils.h"
#include "typography/font_resources.h"

#include <wx/brush.h>
#include <wx/pen.h>
#include <wx/graphics.h>

namespace {
wxColour Color(layouts::LayoutColor color) { return {color[0], color[1], color[2]}; }
} // namespace

namespace gui {
layouts::ViewportFramePoints MeasureLayoutScalePreview(const layouts::LayoutScaleAnnotation &item,
    layouts::ScaleMapping mapping, Units::DistanceUnitSystem units) {
  const auto fonts = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  return layouts::ShapeScaleAnnotation(item, mapping, units, *fonts).frame;
}

wxImage RenderLayoutScalePreview(const layouts::LayoutScaleAnnotation &item, layouts::ScaleMapping mapping,
                                                     Units::DistanceUnitSystem units, double requestedScale, layouts::ViewportFramePoints *bounds) {
  if (!std::isfinite(requestedScale) || requestedScale <= 0) return {};
  const auto fonts = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  const auto plan = layouts::ShapeScaleAnnotation(item, mapping, units, *fonts);
  const auto &frame = plan.frame;
  if (!std::isfinite(frame.width) || !std::isfinite(frame.height) ||
      frame.width <= 0 || frame.height <= 0) return {};
  if (bounds) *bounds = frame;
  const double scale = std::min({requestedScale, 2048 / frame.width, 1024 / frame.height});
  const wxSize size(std::max(1, int(std::ceil(frame.width * scale))),
                    std::max(1, int(std::ceil(frame.height * scale))));
  const bool unresolved = mapping.status != layouts::ScaleStatus::Resolved;
  auto image = gui::MakeLayoutElementSurface(size, unresolved, {255, 247, 225});
  if (!image.IsOk()) return {};
  {
    std::unique_ptr<wxGraphicsContext> graphics(wxGraphicsContext::Create(image));
    if (!graphics) return {};
    graphics->Scale(size.x / frame.width, size.y / frame.height);
    graphics->SetPen(*wxTRANSPARENT_PEN);
    for (const auto &rect : plan.rectangles) {
      graphics->SetBrush(wxBrush(Color(rect.color)));
      graphics->DrawRectangle(rect.x, rect.y, rect.width, rect.height);
    }
    graphics->SetBrush(wxBrush(unresolved ? wxColour(145, 75, 4) : Color(item.ink)));
    for (const auto &text : plan.texts) {
      graphics->PushState();
      graphics->Translate(text.x, text.baseline);
      if (text.vertical) graphics->Rotate(-std::acos(-1.0) / 2);
      gui::DrawComposedDocumentText(*graphics, text.run, *fonts, 0, 0, 1);
      graphics->PopState();
    }
  }
  return image;
}
} // namespace
