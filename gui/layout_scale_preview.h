// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "LayoutScaleComposition.h"
#include <wx/image.h>

namespace gui {
layouts::ViewportFramePoints MeasureLayoutScalePreview(const layouts::LayoutScaleAnnotation &item,
    layouts::ScaleMapping mapping, Units::DistanceUnitSystem units);
wxImage RenderLayoutScalePreview(const layouts::LayoutScaleAnnotation &item,
    layouts::ScaleMapping mapping, Units::DistanceUnitSystem units, double requestedScale = 2,
    layouts::ViewportFramePoints *bounds = nullptr);
}
