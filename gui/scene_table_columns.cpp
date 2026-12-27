// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_table_columns.h"

#include "colorfulrenderers.h"
#include "access_toggle_renderer.h"
#include "columnutils.h"
#include "localized_unit_labels.h"

#include <memory>
#include <wx/intl.h>
#include <wx/headerctrl.h>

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

wxDataViewColumn *CreateNativeColumn(const Schema &schema, const Column &column,
                                     const wxString &label, int width, bool visible,
                                     bool reorderable) {
  const bool layerTable = schema.row == Row::Layer;
  const int flags = wxDATAVIEW_COL_RESIZABLE |
                    (layerTable ? 0 : wxDATAVIEW_COL_SORTABLE) |
                    (reorderable ? wxDATAVIEW_COL_REORDERABLE : 0) |
                    (visible ? 0 : wxDATAVIEW_COL_HIDDEN);
  const wxAlignment alignment =
      column.alignment == Alignment::Center ? wxALIGN_CENTER : wxALIGN_LEFT;
  wxDataViewRenderer *renderer = nullptr;
  switch (column.role) {
  case Role::Text:
    if (schema.row == Row::Class || schema.row == Row::Position ||
        schema.row == Row::Dimension || schema.id == Id::FocusPoints || schema.id == Id::VideoDevices)
      renderer = new wxDataViewTextRenderer("string",
          schema.row == Row::Dimension && column.edit == Edit::Direct
              ? wxDATAVIEW_CELL_EDITABLE : wxDATAVIEW_CELL_INERT);
    else
      renderer = new ColorfulTextRenderer(wxDATAVIEW_CELL_INERT, alignment);
    break;
  case Role::Toggle:
    if (column.source == Source::Session && schema.row != Row::Dimension) {
      const bool editable = std::string_view(column.id).ends_with(".editable");
      const bool active = std::string_view(column.id) == "layer.active";
      renderer = new AccessToggleRenderer(editable, active ? _("Active layer") : editable ? _("Editable") : _("Visible"),
                                          active ? wxString{} : editable ? _("Locked") : _("Hidden"), active);
    } else {
      renderer = new wxDataViewToggleRenderer("bool", wxDATAVIEW_CELL_ACTIVATABLE, alignment);
    }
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
  const bool compactAccess = column.role == Role::Toggle &&
      column.source == Source::Session && schema.row != Row::Dimension;
  return new wxDataViewColumn(compactAccess ? wxString{} : label, renderer,
                              column.modelIndex, width, alignment, flags);
}

bool CanReorderNativeColumns(const wxDataViewListCtrl &table) {
#ifdef __WXOSX_COCOA__
  static_cast<void>(table);
  return true;
#else
  for (auto *child : table.GetChildren())
    if (wxDynamicCast(child, wxHeaderCtrl))
      return true;
  return false;
#endif
}

void AppendColumns(wxDataViewListCtrl &table, Id id,
                   const std::vector<wxString> &labels, bool interactive) {
  const auto &schema = GetSchema(id);
  if (labels.size() != schema.columns.size())
    return;
  const bool reorderable = interactive && CanReorderNativeColumns(table);
  std::vector<wxString> storageTypes(labels.size());
  std::vector<std::unique_ptr<wxDataViewColumn>> nativeColumns;
  nativeColumns.reserve(labels.size());
  for (const auto &column : schema.columns) {
    auto native = std::unique_ptr<wxDataViewColumn>(CreateNativeColumn(
        schema, column, labels[column.modelIndex], table.FromDIP(column.width), column.visible, reorderable));
    storageTypes[column.modelIndex] = native->GetRenderer()->GetVariantType();
    nativeColumns.push_back(std::move(native));
  }
  // Backing fields are installed only here. Presentation changes own view columns.
  for (const auto &type : storageTypes)
    table.GetStore()->AppendColumn(type);
  for (std::size_t i = 0; i < nativeColumns.size(); ++i) {
    auto *view = nativeColumns[i].release();
    if (table.wxDataViewCtrl::AppendColumn(view))
      view->SetHidden(!schema.columns[i].visible);
  }
  if (schema.row != Row::Layer) {
    for (unsigned index = 0; index < table.GetColumnCount(); ++index) {
      auto *view = table.GetColumn(index);
      if (!dynamic_cast<AccessToggleRenderer *>(view->GetRenderer()))
        view->SetMinWidth(table.FromDIP(50));
    }
  }
}
} // namespace gui::scene_tables
