// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_table_columns.h"

#include "colorfulrenderers.h"
#include "columnutils.h"
#include "localized_unit_labels.h"

#include <memory>
#include <wx/intl.h>

namespace gui::scene_tables {
using namespace perastage::tables;

wxString Title(Id id) { return wxGetTranslation(wxString::FromUTF8(GetSchema(id).label)); }

std::vector<wxString> Labels(Id id, Units::DistanceUnitSystem distance,
                             Units::WeightUnitSystem weight) {
  const auto columns = GetSchema(id).columns;
  std::vector<wxString> labels(columns.size());
  for (const auto &column : columns) {
    auto label = wxString::FromUTF8(column.label);
    if (column.localize)
      label = wxGetTranslation(label);
    if (column.suffix == Suffix::Distance)
      label = ui::LocalizedLabelWithUnit(
          label, wxString::FromUTF8(Units::DistanceUnitSuffix(distance)));
    if (column.suffix == Suffix::Mass)
      label = ui::LocalizedLabelWithUnit(
          label, wxString::FromUTF8(Units::WeightUnitSuffix(weight)));
    labels[column.modelIndex] = std::move(label);
  }
  return labels;
}

void AppendColumns(wxDataViewListCtrl &table, Id id,
                   const std::vector<wxString> &labels) {
  const auto &schema = GetSchema(id);
  if (labels.size() != schema.columns.size())
    return;
  const bool layerTable = id == Id::Layers;
  const int flags = wxDATAVIEW_COL_RESIZABLE |
                    (layerTable ? 0 : wxDATAVIEW_COL_SORTABLE);
  std::vector<wxString> storageTypes(labels.size());
  std::vector<std::unique_ptr<wxDataViewColumn>> nativeColumns;
  nativeColumns.reserve(labels.size());
  for (const auto &column : schema.columns) {
    const wxAlignment alignment = column.alignment == Alignment::Center
                                      ? wxALIGN_CENTER : wxALIGN_LEFT;
    wxDataViewRenderer *renderer = nullptr;
    switch (column.role) {
    case Role::Text:
      renderer = layerTable ? static_cast<wxDataViewRenderer *>(new wxDataViewTextRenderer())
                            : new ColorfulTextRenderer(wxDATAVIEW_CELL_INERT, alignment);
      break;
    case Role::Toggle:
      renderer = new wxDataViewToggleRenderer("bool", wxDATAVIEW_CELL_ACTIVATABLE,
                                              alignment);
      break;
    case Role::IconText:
      if (layerTable) {
        renderer = new wxDataViewIconTextRenderer();
      } else {
        renderer = new ColorfulIconTextRenderer(wxDATAVIEW_CELL_INERT, alignment);
        renderer->EnableEllipsize(wxELLIPSIZE_NONE);
      }
      break;
    }
    storageTypes[column.modelIndex] = renderer->GetVariantType();
    auto native = std::make_unique<wxDataViewColumn>(
        labels[column.modelIndex], renderer, column.modelIndex, column.width,
        alignment, flags);
    native->SetHidden(!column.visible);
    nativeColumns.push_back(std::move(native));
  }
  // Register the list-store fields in model order and attach native columns
  // in schema order. The list control's convenience method combines the two.
  for (const auto &type : storageTypes)
    table.GetStore()->AppendColumn(type);
  for (auto &native : nativeColumns)
    table.wxDataViewCtrl::AppendColumn(native.release());
  if (!layerTable)
    ColumnUtils::EnforceMinColumnWidth(&table);
}
} // namespace gui::scene_tables
