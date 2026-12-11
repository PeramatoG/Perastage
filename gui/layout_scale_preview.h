// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "LayoutScaleComposition.h"
#include <wx/image.h>

namespace gui {
wxImage RenderLayoutScalePreview(const layouts::LayoutScaleAnnotation &item,
    layouts::ScaleMapping mapping, Units::DistanceUnitSystem units, double requestedScale = 2);
}
