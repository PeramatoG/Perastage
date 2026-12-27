// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <wx/panel.h>

class IGuiConfigServices;
class wxDataViewListCtrl;

namespace gui {
wxDataViewListCtrl *DimensionTableCtrl(wxPanel &panel);
wxPanel *CreateDimensionTable(wxWindow &parent, IGuiConfigServices &services);
}
