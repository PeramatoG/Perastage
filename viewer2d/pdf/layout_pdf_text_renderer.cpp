#include "layout_pdf_element_appearance.h"
#include "layouts/LayoutScaleTypography.h"
#include "layout_pdf_text_renderer.h"
#include "layout_pdf_page_mapping.h"
#include "pdf_unicode_fonts.h"
#include <cmath>

namespace layout_pdf_internal {
void RenderLayoutTextPdf(std::ostringstream &out, const LayoutTextExportData &text,
    double pageH, double scaleX, double scaleY, PdfUnicodeFonts &ink,
    const FloatFormatter &fmt) {
  const double width = text.frame.width, height = text.frame.height;
  if (width <= 0 || height <= 0) return;
  ScopedDocumentPageMapping pageMapping(out, pageH, scaleX, scaleY, fmt);
  const double top = pageH - text.frame.y;
  const auto rect = fmt.Format(text.frame.x) + ' ' + fmt.Format(top - height) + ' ' +
                    fmt.Format(width) + ' ' + fmt.Format(height) + " re ";
  out << "q\n" << rect << "W n\n";
  if (text.solidBackground) {
    WriteLayoutPdfColor(out, text.appearance.backgroundColor.value_or(layouts::kLayoutWhite), fmt);
    out << rect << "f\n";
  }

  const auto plan = typography::ComposeTextBlock(text, width, height, ink.Catalog(), typography::FontUsage::Pdf);
  for (const auto &warning : plan.diagnostics) ink.AddDiagnostic(warning);
  const auto color = [&](const auto &rgb) {
    out << fmt.Format(rgb[0] / 255.0) << ' ' << fmt.Format(rgb[1] / 255.0) << ' '
        << fmt.Format(rgb[2] / 255.0) << " rg\n";
  };
  AppendTextClusters(out, 0, plan.glyphs.size(),
      [&](size_t i) -> const auto & { return plan.glyphs[i].glyph.text; },
      [&](size_t i) { return plan.glyphs[i].glyph.clusterContinuation; },
      [&](size_t a, size_t b) {
        const auto &left = plan.glyphs[a];
        const auto &right = plan.glyphs[b];
        return !left.glyph.rightToLeft && !right.glyph.rightToLeft &&
            std::abs((left.baseline + left.glyph.offsetY) - (right.baseline + right.glyph.offsetY)) < 1e-7;
      },
      [&](size_t i) {
        const auto &entry = plan.glyphs[i];
        color(entry.color);
        ink.AppendGlyph(out, fmt, entry.glyph, text.frame.x + entry.x, top - entry.baseline, entry.size);
      });
  for (const auto &line : plan.decorations) {
    color(line.color);
    out << fmt.Format(text.frame.x + line.x) << ' ' << fmt.Format(top - line.y - line.height)
        << ' ' << fmt.Format(line.width) << ' ' << fmt.Format(line.height) << " re f\n";
  }
  out << "Q\n";
  if (text.drawFrame) {
    BeginLayoutPdfOutline(out, text.appearance, layouts::kDefaultOutlineWidthPt, fmt);
    out << rect << "S\nQ\n";
  }
}
void RenderLayoutScalePdf(std::ostringstream &out, const LayoutScaleExportData &scale,
    double pageH, double scaleX, double scaleY, PdfUnicodeFonts &ink) {
  const auto &item = scale.annotation;
  const auto plan = layouts::ShapeScaleAnnotation(item, scale.mapping, scale.units,
                                                   ink.Catalog(), typography::FontUsage::Pdf);
  const FloatFormatter format(6);
  ScopedDocumentPageMapping pageMapping(out, pageH, scaleX, scaleY, format);
  const double top = pageH - plan.frame.y;
  out << "q\n" << format.Format(plan.frame.x) << ' ' << format.Format(top - plan.frame.height)
      << ' ' << format.Format(plan.frame.width) << ' ' << format.Format(plan.frame.height)
      << " re W n\n";
  for (const auto &rect : plan.rectangles) {
    WriteLayoutPdfColor(out, rect.color, format);
    out << '\n' << format.Format(plan.frame.x + rect.x) << ' ' << format.Format(top - rect.y - rect.height)
        << ' ' << format.Format(rect.width) << ' ' << format.Format(rect.height) << " re f\n";
  }
  WriteLayoutPdfColor(out, item.ink, format);
  out << '\n';
  for (const auto &text : plan.texts) {
    const auto &run = text.run;
    const auto x = plan.frame.x + text.x;
    const auto baseline = top - text.baseline;
    if (text.vertical)
      out << "q\n0 1 -1 0 " << format.Format(x) << ' ' << format.Format(baseline) << " cm\n";
    AppendTextClusters(out, 0, run.glyphs.size(),
      [&](size_t i) -> const auto & { return run.glyphs[i].text; },
      [&](size_t i) { return run.glyphs[i].clusterContinuation; },
      [&](size_t a, size_t b) {
        const auto &left = run.glyphs[a];
        const auto &right = run.glyphs[b];
        return !left.rightToLeft && !right.rightToLeft &&
            std::abs(left.baseline + left.offsetY - right.baseline - right.offsetY) < 1e-7;
      },
      [&](size_t i) {
        const auto &glyph = run.glyphs[i];
        ink.AppendGlyph(out, format, glyph, (text.vertical ? 0 : x) + glyph.x,
                        (text.vertical ? 0 : baseline) + glyph.baseline, item.fontSize);
      });
    if (text.vertical) out << "Q\n";
  }
  out << "Q\n";
}

}
