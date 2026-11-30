// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_presentation_settings.h"
#include <functional>
#include <wx/dataview.h>

namespace gui::scene_tables {

bool ApplyNativePresentation(wxDataViewListCtrl &table,
                            const perastage::tables::Schema &schema,
                            const perastage::tables::ColumnLayout &before,
                            const perastage::tables::ColumnLayout &layout,
                            bool reorderable,
                            const std::function<void()> &beforeTransition = {});

perastage::tables::ColumnLayout CaptureNativePresentation(
    const wxDataViewListCtrl &table, const perastage::tables::Schema &schema,
    perastage::tables::ColumnLayout layout, bool order,
    int resizedModelColumn = wxNOT_FOUND);

void FitLayerColumns(wxDataViewListCtrl &table,
                     const perastage::tables::ColumnLayout &layout);

} // namespace gui::scene_tables
