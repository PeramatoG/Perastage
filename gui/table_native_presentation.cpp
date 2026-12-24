// This file is part of Perastage. License: GPL-3.0-or-later.
#include "table_native_presentation.h"

#include "columnutils.h"
#include "dataview_edit_commit.h"
#include "scene_table_columns.h"

#include <algorithm>
#include <wx/dcclient.h>
#include <wx/headerctrl.h>
#include <wx/wupdlock.h>

namespace gui::scene_tables {
using namespace perastage::tables;
namespace {
std::vector<std::pair<int, wxDataViewColumn *>> NativeColumns(const wxDataViewCtrl &table) {
  std::vector<std::pair<int, wxDataViewColumn *>> result;
  result.reserve(table.GetColumnCount());
  for (unsigned index = 0; index < table.GetColumnCount(); ++index) {
    auto *column = table.GetColumn(index);
    result.emplace_back(table.GetColumnPosition(column), column);
  }
  std::ranges::sort(result, {}, &std::pair<int, wxDataViewColumn *>::first);
  return result;
}

const ColumnSetting *Setting(const ColumnLayout &layout, std::string_view id) {
  const auto it = std::ranges::find(layout, id, &ColumnSetting::id);
  return it == layout.end() ? nullptr : &*it;
}

int DipWidth(const ColumnSetting &setting, const Column &column) {
  return setting.width.value_or(column.width);
}

void SetWidth(wxDataViewListCtrl &table, const Schema &schema,
              wxDataViewColumn &native, const Column &column,
              const ColumnSetting &setting) {
  const bool access = column.role == Role::Toggle && column.source == Source::Session && schema.row != Row::Dimension;
  const int min = access ? column.width : setting.width ? kMinWidth : schema.row == Row::Layer ? column.width : 50;
  native.SetMinWidth(table.FromDIP(min));
  native.SetWidth(table.FromDIP(DipWidth(setting, column)));
}
} // namespace

bool ApplyNativePresentation(wxDataViewListCtrl &table, const Schema &schema,
                            const ColumnLayout &before, const ColumnLayout &layout,
                            bool reorderable, const std::function<void()> &beforeTransition) {
  if (before == layout)
    return false;

  std::vector<const Column *> ordered;
  for (const auto &entry : layout)
    if (const auto *column = FindColumn(schema, entry.id))
      ordered.push_back(column);
  const auto native = NativeColumns(table);
  const bool rebuild = ordered.size() != native.size() ||
      !std::equal(ordered.begin(), ordered.end(), native.begin(), [](const Column *column, const auto &entry) {
        return entry.second->GetModelColumn() == static_cast<unsigned>(column->modelIndex);
      });

  DataViewEditCommit::CommitPendingEdit(&table);
  if (beforeTransition)
    beforeTransition();
  wxWindowUpdateLocker redraw(&table);
  wxEventBlocker selectionEvents(&table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  wxEventBlocker sortEvents(&table, wxEVT_DATAVIEW_COLUMN_SORTED);
  wxDataViewItemArray selected;
  table.GetSelections(selected);
  const auto current = table.GetCurrentItem();
  const auto top = rebuild ? table.GetTopItem() : wxDataViewItem{};
  auto *sort = table.GetSortingColumn();
  const int sortModel = sort ? static_cast<int>(sort->GetModelColumn()) : wxNOT_FOUND;
  const bool ascending = !sort || sort->IsSortOrderAscending();

  if (rebuild) {
    std::vector<wxString> labels(schema.columns.size());
    for (const auto &entry : native)
      labels[entry.second->GetModelColumn()] = entry.second->GetTitle();
    if (sort)
      sort->UnsetAsSortKey();
    // Call the control operation explicitly. wxDataViewListCtrl also clears
    // backing fields in its override.
    table.wxDataViewCtrl::ClearColumns();
    for (const auto *column : ordered) {
      const auto &setting = *Setting(layout, column->id);
      auto *newColumn = CreateNativeColumn(schema, *column, labels[column->modelIndex],
          table.FromDIP(DipWidth(setting, *column)), setting.visible, reorderable);
      SetWidth(table, schema, *newColumn, *column, setting);
      if (table.wxDataViewCtrl::AppendColumn(newColumn))
        newColumn->SetHidden(!setting.visible);
    }
  } else {
    for (const auto &[position, view] : native) {
      const auto &column = *ordered[position];
      const auto &setting = *Setting(layout, column.id);
      if (view->IsHidden() == setting.visible)
        view->SetHidden(!setting.visible);
      const auto *previous = Setting(before, column.id);
      if (!previous || previous->width != setting.width)
        SetWidth(table, schema, *view, column, setting);
    }
  }

  if (auto *key = ColumnUtils::FindModelColumn(table, sortModel);
      key && (!table.GetSortingColumn() || table.GetSortingColumn() != key)) {
    key->SetSortOrder(ascending);
    for (auto *child : table.GetChildren())
      if (wxDynamicCast(child, wxHeaderCtrl)) {
        table.GetModel()->Resort();
        break;
      }
  }
  if (current.IsOk() && table.GetCurrentItem() != current)
    table.SetCurrentItem(current);
  wxDataViewItemArray remaining;
  table.GetSelections(remaining);
  if (remaining != selected)
    table.SetSelections(selected);
  if (top.IsOk() && table.GetTopItem() != top)
    table.EnsureVisible(top);
  return true;
}

ColumnLayout CaptureNativePresentation(const wxDataViewListCtrl &table, const Schema &schema,
                                       ColumnLayout layout, bool order, int resizedModelColumn) {
  const auto native = NativeColumns(table);
  if (order) {
    ColumnLayout ordered;
    for (const auto &entry : native) {
      const auto *column = FindModelColumn(schema, entry.second->GetModelColumn());
      if (column)
        if (const auto *setting = Setting(layout, column->id))
          ordered.push_back(*setting);
    }
    for (const auto &setting : layout)
      if (!FindColumn(schema, setting.id))
        ordered.push_back(setting);
    layout = std::move(ordered);
  }
  if (resizedModelColumn != wxNOT_FOUND) {
    const auto *column = FindModelColumn(schema, resizedModelColumn);
    const auto *view = ColumnUtils::FindModelColumn(table, resizedModelColumn);
    if (column && view && view->GetWidth() > 0) {
      auto entry = std::ranges::find(layout, column->id, &ColumnSetting::id);
      if (entry != layout.end())
        entry->width = std::clamp(table.ToDIP(view->GetWidth()), kMinWidth, kMaxWidth);
    }
  }
  return NormalizeLayout(schema, layout);
}

void FitLayerColumns(wxDataViewListCtrl &table, const ColumnLayout &layout) {
  const auto &schema = GetSchema(Id::Layers);
  wxClientDC dc(&table);
  dc.SetFont(table.GetFont());
  wxDataViewColumn *stretch = nullptr;
  int occupied = 0;
  const auto name = std::string_view("layer.name");
  for (const auto &field : schema.columns) {
    auto *column = ColumnUtils::FindModelColumn(table, field.modelIndex);
    if (!column || column->IsHidden())
      continue;
    const auto *setting = Setting(layout, field.id);
    if (setting && setting->width) {
      occupied += table.FromDIP(*setting->width);
      continue;
    }
    if (name == field.id) {
      stretch = column;
      column->SetMinWidth(table.FromDIP(field.width));
      continue;
    }
    const int width = std::max(table.FromDIP(36),
        dc.GetTextExtent(column->GetTitle()).x + table.FromDIP(16));
    column->SetMinWidth(width);
    if (column->GetWidth() != width)
      column->SetWidth(width);
    occupied += width;
  }
  if (stretch) {
    const int width = std::max(stretch->GetMinWidth(),
        table.GetClientSize().x - occupied - table.FromDIP(8));
    if (stretch->GetWidth() != width)
      stretch->SetWidth(width);
  }
}
} // namespace gui::scene_tables
