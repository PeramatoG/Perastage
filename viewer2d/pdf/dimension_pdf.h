// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "dimensions/DimensionComposition.h"
#include "pdf_draw_commands.h"

namespace viewer2d::pdf {

inline std::string RenderDimensions(
    const std::vector<dimensions::LinearDimension> &records,
    Units::DistanceUnitSystem units, const layout_pdf_internal::Mapping &mapping,
    const layout_pdf_internal::FloatFormatter &formatter, layout_pdf_internal::PdfUnicodeFonts &fonts) {
  using namespace layout_pdf_internal;
  std::ostringstream stream;
  GraphicsStateCache state;
  const auto paper = [&](dimensions::Point point) {
    return MapWithMapping(point[0], point[1], mapping);
  };
  const auto color = [](dimensions::Color c) {
    return CanvasColor{c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f, 1};
  };
  if (!records.empty()) stream << "q\n";
  for (const auto &d : records) {
    const auto m = dimensions::Measure(d);
    if (!d.visible || !m) continue;
    const auto plan = dimensions::Compose(d, *m, mapping.scale,
        dimensions::Format(m->metres, d.units, d.precision, units));
    const CanvasStroke stroke{color(d.lineColor), static_cast<float>(d.lineWidth)};
    for (const auto &line : plan.segments)
      AppendLine(stream, state, formatter, paper(line.first), paper(line.second), stroke);
    CanvasTextStyle style;
    style.fontFamily = "PerastageSans";
    style.fontSize = static_cast<float>(d.textSize);
    style.hAlign = CanvasTextStyle::HorizontalAlign::Center;
    style.vAlign = CanvasTextStyle::VerticalAlign::Middle;
    style.color = color(d.textColor);
    AppendText(stream, formatter, paper(plan.textAnchor), TextCommand{0, 0, plan.text, style},
               style, 1, &fonts);
  }
  if (!records.empty()) stream << "Q\n";
  return stream.str();
}

} // namespace viewer2d::pdf
