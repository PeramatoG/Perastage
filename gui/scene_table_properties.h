// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "properties/scene_properties.h"
#include "scene_table_columns.h"

class ConfigManager;
namespace gui { class StableDataViewIdentityIndex; }

namespace gui::scene_tables {
struct CommonCells {
  wxString name;
  std::array<wxString, 3> position;
};
CommonCells FormatCommonCells(const perastage::query::SceneRow &row,
                              Units::DistanceUnitSystem distance);

enum class CellEdit { Specialized, Rejected, Unchanged, Changed };
struct CellEditResult {
  CellEdit status;
  std::vector<perastage::scene_identity::ObjectReference> affected{};
};
CellEditResult EditPropertyCell(ConfigManager &config, wxDataViewListCtrl &table,
                                const StableDataViewIdentityIndex &identity,
                                const wxDataViewItemArray &selection,
                                perastage::tables::Id tableId, int modelColumn,
                                const wxString &input, Units::DistanceUnitSystem units,
                                const char *undoLabel, bool handleName = true);
} // namespace gui::scene_tables
