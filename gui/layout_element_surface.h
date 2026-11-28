// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "layouts/LayoutElementAppearance.h"
#include <algorithm>
#include <wx/image.h>

namespace gui {
inline wxImage MakeLayoutElementSurface(const wxSize &size, bool solid,
                                        layouts::LayoutColor color) {
  wxImage image(size);
  if (!image.IsOk()) return {};
  if (solid)
    image.SetRGB(wxRect(wxPoint(), size), color[0], color[1], color[2]);
  image.InitAlpha();
  if (!solid)
    std::fill_n(image.GetAlpha(), static_cast<std::size_t>(size.x) * size.y, 0);
  return image;
}
} // namespace gui
