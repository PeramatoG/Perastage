// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_scale_preview.h"

#include "LayoutScaleTypography.h"
#include "document_text_renderer.h"
#include "layout_element_surface.h"
#include "layout_scale_properties.h"
#include "projectutils.h"
#include "typography/font_resources.h"

#include <wx/brush.h>
#include <wx/pen.h>
#include <wx/graphics.h>

namespace {
wxColour Color(layouts::LayoutColor color) { return {color[0], color[1], color[2]}; }
} // namespace

namespace gui {
wxImage RenderLayoutScalePreview(const layouts::LayoutScaleAnnotation &item, layouts::ScaleMapping mapping,
                                                     Units::DistanceUnitSystem units, double requestedScale) {
  if (!std::isfinite(requestedScale) || requestedScale <= 0) return {};
  auto plan = layouts::ComposeScaleAnnotation(item, mapping, units);
  const auto &frame = plan.frame;
  const double scale = std::min({requestedScale, 2048 / frame.width, 1024 / frame.height});
  const wxSize size(std::max(1, int(std::ceil(frame.width * scale))),
                    std::max(1, int(std::ceil(frame.height * scale))));
  const bool unresolved = plan.status != layouts::ScaleStatus::Resolved;
  auto image = gui::MakeLayoutElementSurface(size, unresolved, {255, 247, 225});
  if (!image.IsOk()) return {};
  const auto fonts = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  {
    std::unique_ptr<wxGraphicsContext> graphics(wxGraphicsContext::Create(image));
    if (!graphics) return {};
    graphics->Scale(size.x / frame.width, size.y / frame.height);
    graphics->SetPen(*wxTRANSPARENT_PEN);
    for (const auto &rect : plan.rectangles) {
      graphics->SetBrush(wxBrush(Color(rect.color)));
      graphics->DrawRectangle(rect.x, rect.y, rect.width, rect.height);
    }
    if (unresolved)
      plan.texts.push_back({2, item.fontSize, false,
          gui::layoutproperties::ScaleStatusText(plan.status).utf8_string()});
    graphics->SetBrush(wxBrush(unresolved ? wxColour(145, 75, 4) : Color(item.ink)));
    for (const auto &text : plan.texts) {
      const auto run = layouts::ComposeScaleText(text, item, *fonts);
      gui::DrawComposedDocumentText(*graphics, run, *fonts,
                                   layouts::ScaleTextOrigin(text, run), text.baseline, 1);
    }
  }
  return image;
}
} // namespace
