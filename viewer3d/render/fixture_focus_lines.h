// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "viewer3d_types.h"

class Viewer3DController;
void DrawFixtureFocusLines(Viewer3DController &controller, const RenderFrameContext &context,
                           const Viewer3DVisibleSet &visible);
