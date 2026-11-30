// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_schema.h"

#include <functional>

class IGuiPreferencesService;
class wxBoxSizer;
class wxDataViewListCtrl;
class wxWindow;

namespace gui::scene_tables {

void AddTablePresentationControls(wxBoxSizer &sizer, wxDataViewListCtrl &table,
                                  perastage::tables::Id id,
                                  IGuiPreferencesService &preferences,
                                  std::function<void()> beforeTransition = {});

void RefreshTablePresentationControls(wxWindow *window, const IGuiPreferencesService &preferences);

} // namespace gui::scene_tables
