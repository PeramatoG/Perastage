// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "LayoutScaleComposition.h"
#include "typography/composition.h"

namespace layouts {
inline typography::Composition ComposeScaleText(const ScaleText &text,
    const LayoutScaleAnnotation &item, const typography::FontCatalog &fonts,
    typography::FontUsage usage = typography::FontUsage::Local) {
  return typography::Compose(text.value,
      {.size = item.fontSize, .unit = typography::TextUnit::PaperPoints},
      fonts, item.font, false, usage);
}
inline double ScaleTextOrigin(const ScaleText &text, const typography::Composition &run) {
  return text.centered && !run.lines.empty() ? text.x - run.lines.front().width / 2 : text.x;
}
} // namespace layouts
