// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "layouts/LayoutElementAppearance.h"
#include "pdf_draw_commands.h"

namespace layout_pdf_internal {
inline void WriteLayoutPdfColor(std::ostringstream &out, layouts::LayoutColor color,
                                const FloatFormatter &formatter, bool stroke = false) {
  out << formatter.Format(color[0] / 255.0) << ' '
      << formatter.Format(color[1] / 255.0) << ' '
      << formatter.Format(color[2] / 255.0) << (stroke ? " RG " : " rg ");
}

inline void BeginLayoutPdfOutline(std::ostringstream &out,
                                   const layouts::LayoutElementAppearance &appearance,
                                   double defaultWidth, const FloatFormatter &formatter) {
  out << "q\n";
  WriteLayoutPdfColor(out, appearance.outlineColor.value_or(layouts::kLayoutBlack), formatter, true);
  out << formatter.Format(appearance.outlineWidthPt.value_or(defaultWidth)) << " w ";
}
} // namespace layout_pdf_internal
