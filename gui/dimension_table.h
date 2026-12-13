// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <wx/panel.h>

class IGuiConfigServices;

namespace gui {
wxPanel *CreateDimensionTable(wxWindow &parent, IGuiConfigServices &services);
}
