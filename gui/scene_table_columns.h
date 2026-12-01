// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_schema.h"
#include "units/units.h"

#include <wx/dataview.h>

namespace gui::scene_tables {
wxString Title(perastage::tables::Id id);
std::vector<wxString> Labels(
    perastage::tables::Id id,
    Units::DistanceUnitSystem distance = Units::DistanceUnitSystem::Metric,
    Units::WeightUnitSystem weight = Units::WeightUnitSystem::Metric);
void AppendColumns(wxDataViewListCtrl &table, perastage::tables::Id id,
                   const std::vector<wxString> &labels, bool interactive = false);
bool CanReorderNativeColumns(const wxDataViewListCtrl &table);
wxDataViewColumn *CreateNativeColumn(const perastage::tables::Schema &schema,
                                     const perastage::tables::Column &column,
                                     const wxString &label, int width, bool visible,
                                     bool reorderable = false);
} // namespace gui::scene_tables
