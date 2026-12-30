// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_definition_store.h"
#include "columnutils.h"
#include "access_toggle_renderer.h"
#include "dataview_item_identity.h"
#include "dataview_row_drag.h"
#include "table_export_columns.h"
#include "csv_table_export.h"
#include "table_print_document.h"
#include <wx/html/htmprint.h>
#include <set>
#include "scene_table_columns.h"
#include "table_cell_input.h"
#include "scene_entity_store.h"
#include "table_transform_edit.h"
#include "table_native_presentation.h"
#include <algorithm>
#include <chrono>
#include <iostream>

#include <cassert>
#include <wx/app.h>
#include <wx/dcmemory.h>
#include <wx/image.h>
#include <wx/frame.h>

namespace {
class TableTestApp final : public wxApp {};

enum class InterleavedColumn { PositionX, Name, Roll, Width, PositionY, Yaw, Layer, PositionZ, Pitch };
static_assert(TableColumnIndices::IsTransform(InterleavedColumn::PositionZ));
static_assert(TableColumnIndices::IsRotation(InterleavedColumn::Pitch));
static_assert(!TableColumnIndices::IsTransform(InterleavedColumn::Name));
static_assert(!TableColumnIndices::IsRotation(InterleavedColumn::Layer));
}
wxIMPLEMENT_APP_NO_MAIN(TableTestApp);

void CheckColumnIdentity(wxWindow *parent) {
  auto *table = new wxDataViewListCtrl(parent, wxID_ANY);
  for (unsigned modelColumn : {2, 0, 1})
    table->AppendColumn(new wxDataViewColumn("Old", new wxDataViewTextRenderer, modelColumn));
  table->AppendItem({wxVariant("name value"), wxVariant("layer value"), wxVariant("file value")});
  const std::vector<wxString> titles{"Name", "Layer", "Model File"};
  ColumnUtils::SetModelTitles(*table, titles);
  auto *file = table->GetColumn(0);
  assert(file->GetTitle() == "Model File" && file->GetModelColumn() == 2);
  assert(ColumnUtils::FindModelColumn(*table, 0)->GetTitle() == "Name");
  auto *hidden = ColumnUtils::FindModelColumn(*table, 1);
  hidden->SetHidden(true);
  assert(ColumnUtils::FindModelColumn(*table, 1) == hidden);
  wxDataViewEvent edit(wxEVT_DATAVIEW_ITEM_ACTIVATED, table, file, table->RowToItem(0));
  edit.SetColumn(0);
  assert(ColumnUtils::ModelIndex(edit) == 2);
  wxDataViewEvent missing(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, table, table->RowToItem(0));
  missing.SetColumn(0);
  assert(ColumnUtils::ModelIndex(missing) == wxNOT_FOUND);
  wxDataViewColumn foreign("Foreign", new wxDataViewTextRenderer, 0);
  assert(ColumnUtils::ModelIndex(*table, &foreign) == wxNOT_FOUND);

  const auto exportCells = TablePrinter::DescribeExportColumns(titles, {2, 1, 0});
  assert(exportCells[0].title == "Model File" && exportCells[1].title == "Layer");
  wxVariant value;
  table->GetValue(value, 0, exportCells[0].modelIndex);
  assert(value.GetString() == "file value");
  table->GetValue(value, 0, exportCells[1].modelIndex);
  assert(value.GetString() == "layer value");
}

void CheckSelectionIdentity(wxWindow *parent) {
  auto *table = new wxDataViewListCtrl(parent, wxID_ANY, wxDefaultPosition,
                                      wxDefaultSize, wxDV_MULTIPLE);
  auto *sortColumn = table->AppendTextColumn("Label", wxDATAVIEW_CELL_INERT,
      wxDVC_DEFAULT_WIDTH, wxALIGN_LEFT, wxDATAVIEW_COL_SORTABLE);
  gui::StableDataViewIdentityIndex index;
  const wxString labels[] = {"Zulu", "Alpha", "Beta", "Alpha"};
  for (unsigned row = 0; row < 4; ++row) {
    table->AppendItem({labels[row]}, row + 1);
    assert(index.Add(row + 1, std::to_string(row)));
    index.SetModelRow(row + 1, row);
  }

  sortColumn->SetSortOrder(true);
  gui::DataViewRowDrag drag;
  const auto generation = index.Generation();
  drag.Begin(1, generation, *table, false);
  wxDataViewItemArray range;
  assert(drag.GetSelection(*table, 0, generation, range));
  assert(range.size() >= 3);
  assert(range.back() == table->RowToItem(0));
  assert(!drag.GetSelection(*table, 0, generation, range));

  sortColumn->SetSortOrder(false);
  assert(!drag.GetSelection(*table, 2, generation, range));
  drag.Begin(0, generation, *table, false);
  assert(drag.GetSelection(*table, 2, generation, range));
  assert(range.size() == 2);
  assert(range[0] == table->RowToItem(0) && range[1] == table->RowToItem(2));

  // An upward additive drag retains the previously selected row.
  table->Select(table->RowToItem(1));
  drag.Begin(2, generation, *table, true);
  assert(drag.GetSelection(*table, 0, generation, range));
  assert(range.size() == 3);
  assert(range[0] == table->RowToItem(2) && range[1] == table->RowToItem(0));
  assert(range[2] == table->RowToItem(1));

  const auto removed = table->RowToItem(0);
  const auto surviving = table->RowToItem(1);
  index.ClearModelRows();
  index.RemoveKey(1);
  table->DeleteItem(0);
  assert(gui::StableItemKey(*table, removed) == 0);
  assert(gui::StableItemKey(*table, surviving) == 2);
  assert(!drag.GetSelection(*table, 1, index.Generation(), range));
  for (unsigned row = 0; row < 3; ++row)
    index.SetModelRow(gui::StableItemKey(*table, table->RowToItem(row)), row);
  gui::RestoreTableSelection(*table, index, {"missing", "1", "3"});
  assert(table->IsSelected(surviving));
  assert(table->IsSelected(table->RowToItem(2)));
  assert(!gui::ItemForUuid(*table, index, "0").IsOk());

  index.Clear();
  table->DeleteAllItems();
  table->AppendItem({"Same label"}, 9);
  assert(index.Add(9, "new-entity"));
  index.SetModelRow(9, 0);
  assert(!gui::ItemForUuid(*table, index, "1").IsOk());
  assert(gui::StableItemKey(*table, table->RowToItem(0)) == 9);
}

void CheckPreferenceMigration() {
  using namespace TablePrinter;
  using Column = TrussTableColumns::Column;
  const auto fields = ExportFields(TableType::Trusses);
  std::vector<wxString> titles;
  for (const auto &field : fields) titles.emplace_back(field.legacyLabel);
  titles[TableColumnIndices::ToIndex(Column::Weight)] = "Weight (lb)";
  const auto resolved = ResolveExportPreferences(TableType::Trusses, titles,
      {"transform.position.x", "Anchura (m)", "Weight (kg)", "physical.weight", "invalid"});
  assert((resolved == std::vector<int>{
      TableColumnIndices::ToIndex(Column::PositionX),
      TableColumnIndices::ToIndex(Column::Width),
      TableColumnIndices::ToIndex(Column::Weight)}));
}

void CheckSupportExports(wxWindow *parent) {
  using namespace TablePrinter;
  using Column = SupportTableColumns::Column;
  constexpr auto index = TableColumnIndices::ToIndex<Column>;
  const auto fields = ExportFields(TableType::Supports);
  std::vector<wxString> titles;
  wxVector<wxVariant> row;
  for (const auto &field : fields) {
    titles.emplace_back(field.legacyLabel);
    row.push_back(wxVariant(wxString::FromUTF8(field.id)));
  }
  titles[index(Column::SupportId)] = "Support ID";
  titles[index(Column::Capacity)] = "Capacity (lb)";

  const std::vector<int> expected{index(Column::SupportId), index(Column::Type),
      index(Column::ChainLength), index(Column::Function), index(Column::Motor),
      index(Column::DummyPreset), index(Column::HangPosition), index(Column::Capacity)};
  const auto selected = ResolveExportPreferences(TableType::Supports, titles,
      {"hoist.id", "support.id", "ID del motor", "hoist.type", "Type",
       "hoist.chain_length", "Longueur de chaîne", "hoist.function",
       "hoist.motor", "hoist.dummy_preset", "position", "Capacidad (kg)",
       "hoist.unknown", "height"});
  assert(selected == expected);
  for (const auto *oldId : {"Hoist ID", "ID del motor", "ID du palan",
                            "Kettenzug-ID", "电动葫芦 ID", "id"}) {
    assert(ResolveExportPreferences(TableType::Supports, titles, {oldId}) ==
           std::vector<int>{index(Column::SupportId)});
  }
  assert(ResolveExportPreferences(TableType::Supports, titles,
                                  {"position", "type", "height"}) ==
         (std::vector<int>{index(Column::HangPosition), index(Column::Type)}));

  assert((ResolveExportPreferences(TableType::Supports, titles,
                                  {"group.reference", "class.reference"}) ==
          std::vector<int>{index(Column::Group), index(Column::Class)}));

  std::vector<std::string> canonical;
  for (int i : selected)
    canonical.emplace_back(fields[i].id);
  assert((canonical == std::vector<std::string>{
      "support.id", "support.type", "support.chain_length", "hoist.function",
      "hoist.motor", "hoist.dummy_preset", "position.name", "rigging.capacity"}));
  assert(ResolveExportPreferences(TableType::Supports, titles, canonical) == selected);
  auto ambiguous = titles;
  ambiguous[index(Column::Name)] = "Old custom label";
  ambiguous[index(Column::Motor)] = "Old custom label";
  assert(ResolveExportPreferences(TableType::Supports, ambiguous,
                                  {"Old custom label"}).empty());

  auto *table = new wxDataViewListCtrl(parent, wxID_ANY);
  for (unsigned i : {2, 0, 1})
    table->AppendColumn(new wxDataViewColumn(titles[i], new wxDataViewTextRenderer, i));
  for (unsigned i = 3; i < titles.size(); ++i)
    table->AppendColumn(new wxDataViewColumn(titles[i], new wxDataViewTextRenderer, i));
  table->AppendItem(row);
  ColumnUtils::FindModelColumn(*table, index(Column::Type))->SetHidden(true);
  const auto exported = DescribeExportColumns(titles, selected);
  assert(exported.size() == selected.size() && exported.front().title == "Support ID");
  for (std::size_t i = 0; i < exported.size(); ++i) {
    wxVariant value;
    table->GetValue(value, 0, exported[i].modelIndex);
    assert(exported[i].title == titles[selected[i]]);
    assert(value.GetString() == wxString::FromUTF8(canonical[i].c_str()));
  }
}

void CheckTransforms(wxWindow *parent) {
  using Column = SceneObjectTableColumns::Column;
  auto *table = new wxDataViewListCtrl(parent, wxID_ANY);
  for (size_t i = 0; i < TableColumnIndices::Count<Column>(); ++i)
    table->AppendTextColumn("Field");
  Matrix authored = MatrixUtils::EulerToMatrix(45.123f, 10.125f, 36.111f);
  authored.o = {101.111f, -234.333f, 543.567f};
  const auto euler = MatrixUtils::MatrixToEuler(authored);
  table->AppendItem({wxVariant("name"), wxVariant("layer"), wxVariant("file"),
      wxVariant("3.333"), wxVariant("4.500"), wxVariant("5.600"),
      wxVariant("invalid"), wxVariant(wxString::Format("%.1f", euler[1])),
      wxVariant(wxString::Format("%.1f", euler[0])), wxVariant(""), wxVariant("")});
  const auto unchanged = gui::ReadTableTransform<Column>(
      *table, 0, authored, Units::DistanceUnitSystem::Metric, static_cast<int>(Column::Name));
  assert(!gui::TableTransformChanged(unchanged, authored));
  const auto translated = gui::ReadTableTransform<Column>(
      *table, 0, authored, Units::DistanceUnitSystem::Imperial, static_cast<int>(Column::PositionX));
  assert(translated.u == authored.u && translated.v == authored.v && translated.w == authored.w);
  assert(std::abs(translated.o[0] - 3.333 * 304.8) < 0.01);
  assert(translated.o[1] == authored.o[1] && translated.o[2] == authored.o[2]);
  const auto invalid = gui::ReadTableTransform<Column>(
      *table, 0, authored, Units::DistanceUnitSystem::Metric, static_cast<int>(Column::Roll));
  assert(!gui::TableTransformChanged(invalid, authored));

  table->SetValue(wxVariant("36.1"), 0, static_cast<unsigned>(Column::Roll));
  const auto rounded = gui::ReadTableTransform<Column>(
      *table, 0, authored, Units::DistanceUnitSystem::Metric, static_cast<int>(Column::Roll));
  assert(!gui::TableTransformChanged(rounded, authored));
  table->SetValue(wxVariant("90"), 0, static_cast<unsigned>(Column::Roll));
  const auto rotated = gui::ReadTableTransform<Column>(
      *table, 0, authored, Units::DistanceUnitSystem::Metric, static_cast<int>(Column::Roll));
  const auto angles = MatrixUtils::MatrixToEuler(rotated);
  assert(rotated.o == authored.o);
  assert(std::abs(angles[0] - 45.123) < 1e-5);
  assert(std::abs(angles[1] - 10.125) < 1e-5);
  assert(std::abs(angles[2] - 90.0) < 1e-5);
  assert(gui::FormatTableAngle(-0.02) == gui::FormatTableAngle(0.0));
}

static void CheckRendererMode(const perastage::tables::Schema &schema,
                              const perastage::tables::Column &binding,
                              const wxDataViewColumn &column) {
  using namespace perastage::tables;
  auto expected = wxDATAVIEW_CELL_INERT;
  if (binding.role == Role::Toggle && std::string_view(binding.id) != "layer.active")
    expected = wxDATAVIEW_CELL_ACTIVATABLE;
  else if (schema.id == Id::Dimensions && binding.role == Role::Text &&
           binding.edit == Edit::Direct)
    expected = wxDATAVIEW_CELL_EDITABLE;
  assert(column.GetRenderer()->GetMode() == expected);
}

void CheckCellDispatch(wxWindow *parent) {
  using namespace perastage;
  using namespace gui::scene_tables;
  constexpr auto metric = Units::DistanceUnitSystem::Metric;
  const auto &function = *query::FindProperty("fixture.function");
  for (const auto *raw : {"", "  ", "0123", "++12", "1 thru 4", "  Luz lateral \xC3\xB1  "}) {
    const auto text = wxString::FromUTF8(raw);
    const auto value = ParseCell(function, text, std::string{}, 0, 3, metric);
    assert(value && std::get<std::string>(*value) == raw);
    assert(FormatCell(function, *value, metric) == text);
  }
  const auto &x = *query::FindProperty("transform.position.x");
  assert(!ParseCell(x, "invalid", 3.0, 0, 1, metric));
  assert(!ParseCell(x, "23", std::string{}, 0, 1, metric));
  assert(!FormatCell(function, 123.0, metric));
  assert(std::get<double>(*ParseCell(x, "++2", 3.0, 0, 1, metric)) == 2003.0);
  assert(std::get<double>(*ParseCell(x, "1 thru 3", 0.0, 1, 3, metric)) == 2000.0);
  for (auto id : {tables::Id::FocusPoints, tables::Id::VideoDevices}) {
    auto *table = new wxDataViewListCtrl(parent, wxID_ANY, wxDefaultPosition,
                                         wxSize(320, 220), wxDV_MULTIPLE);
    auto *store = new gui::SceneEntityStore(id);
    store->BindSortSelection(*table);
    table->AssociateModel(store);
    store->DecRef();
    AppendColumns(*table, id, Labels(id));
    const auto &schema = tables::GetSchema(id);
    const auto pos = tables::FindColumn(schema, "transform.position.x")->modelIndex;
    gui::StableDataViewIdentityIndex identities;
    for (int i = 0; i < 3; ++i) {
      wxVector<wxVariant> cells(schema.columns.size(), wxVariant(wxString{}));
      cells[0] = wxString::Format("Point %d", i == 0 ? 10 : 2);
      gui::SceneEntityStore::Numbers numbers(cells.size());
      if (i != 2) {
        numbers[pos] = i == 0 ? 1000.0001 : 1000.0002;
        cells[pos] = "3.281 ft";
      }
      const auto uuid = std::to_string(i);
      const auto key = store->Append(uuid, cells, std::move(numbers));
      assert(identities.Add(key, uuid));
      identities.SetModelRow(key, i);
    }
    auto a = gui::ItemForUuid(*table, identities, "0"), b = gui::ItemForUuid(*table, identities, "1");
    assert(a.IsOk() && b.IsOk());
    assert(store->Compare(a, b, pos, true) < 0 && store->Compare(a, b, pos, false) > 0);
    assert(store->Compare(a, b, 0, true) > 0);
    assert(store->Compare(table->RowToItem(2), a, pos, true) < 0);
    table->Select(a);
    assert(table->IsSelected(a));
    ColumnUtils::FindModelColumn(*table, pos)->SetSortOrder(false);
    wxTheApp->ProcessPendingEvents();
    wxDataViewItemArray selected;
    assert(table->GetSelections(selected) == 1);
    assert(table->GetSelection() == a);
    assert(selected[0] == a && identities.UuidForKey(gui::StableItemKey(*table, selected[0])) == "0");
  }
}

void CheckSchemaColumns(wxWindow *parent) {
  using namespace perastage::tables;
  for (const auto &schema : Registry()) {
    auto *table = new wxDataViewListCtrl(parent, wxID_ANY);
    const auto labels = gui::scene_tables::Labels(
        schema.id, Units::DistanceUnitSystem::Imperial,
        Units::WeightUnitSystem::Imperial);
    gui::scene_tables::AppendColumns(*table, schema.id, labels);
    assert(table->GetColumnCount() == schema.columns.size());
    for (const auto &binding : schema.columns) {
      auto *column = ColumnUtils::FindModelColumn(*table, binding.modelIndex);
      const bool compactAccess = binding.role == Role::Toggle &&
          binding.source == Source::Session && schema.row != Row::Dimension;
      assert(column && column->GetTitle() ==
          (compactAccess ? wxString{} : labels[binding.modelIndex]));
      assert(column->IsHidden() == !binding.visible);
      if (binding.suffix == Suffix::Distance)
        assert(column->GetTitle().EndsWith("(ft)"));
      if (binding.suffix == Suffix::Mass)
        assert(column->GetTitle().EndsWith("(lb)"));
      CheckRendererMode(schema, binding, *column);
    }
  }
}

void CheckNativePresentation(wxWindow *parent, perastage::tables::Id id,
                             std::size_t rowCount) {
  using namespace perastage::tables;
  using namespace gui::scene_tables;
  const auto &schema = GetSchema(id);
  auto *table = new wxDataViewListCtrl(parent, wxID_ANY, wxDefaultPosition,
                                      wxSize(320, 220), wxDV_MULTIPLE);
  const auto labels = Labels(id);
  AppendColumns(*table, id, labels);
  const auto backingCols = table->GetStore()->m_cols;
  wxVector<wxVariant> row(schema.columns.size());
  for (const auto &column : schema.columns) {
    wxVariant value;
    switch (column.role) {
    case Role::IconText: value << wxDataViewIconText("Swatch"); break;
    case Role::Toggle: value = false; break;
    case Role::Text: value = labels[column.modelIndex]; break;
    }
    row[column.modelIndex] = value;
  }
  for (std::size_t i = 0; i < rowCount; ++i)
    table->AppendItem(row, i + 1);
  auto *model = table->GetModel();
  const auto items = table->GetStore()->m_data;
  const auto first = table->RowToItem(0);
  const auto last = table->RowToItem(rowCount - 1);
  table->Select(first);
  table->Select(last);
  auto *initialSort = table->GetSortingColumn();
  if (schema.row != Row::Layer) {
    initialSort = ColumnUtils::FindModelColumn(*table, 0);
    initialSort->SetSortOrder(false);
  }

  const auto defaults = NormalizeLayout(schema, {});
  if (schema.row == Row::Layer || schema.row == Row::Class || schema.row == Row::Position) {
    const std::size_t offset = schema.row == Row::Layer ? 1 : 0;
    if (offset)
      assert(defaults.at(0).id == "layer.active" && defaults.at(0).visible);
    assert(defaults.at(offset).id.ends_with(".visible") && defaults.at(offset).visible);
    assert(defaults.at(offset + 1).id.ends_with(".editable") && defaults.at(offset + 1).visible);
    for (std::size_t i = 0; i < offset + 2; ++i)
      assert(ColumnUtils::FindModelColumn(*table, FindColumn(schema, defaults[i].id)->modelIndex) ==
             table->GetColumn(i));
  }
  auto working = defaults;
  if (schema.row == Row::Layer) {
    const auto name = std::ranges::find(working, "layer.name", &ColumnSetting::id);
    std::rotate(working.begin(), name, std::next(name));
    std::ranges::find(working, "layer.color", &ColumnSetting::id)->visible = false;
  } else {
    std::rotate(working.begin(), std::next(working.begin()), working.end());
  }
  working.front().width = 180;
  if (schema.exportable)
    working.back().visible = false;
  int transitions = 0;
  auto apply = [&](const ColumnLayout &old, const ColumnLayout &next) {
    return ApplyNativePresentation(*table, schema, old, next, false,
                                  [&] { ++transitions; });
  };
  const auto start = std::chrono::steady_clock::now();
  assert(apply(defaults, working));
  const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - start);
  std::cout << schema.key << " " << rowCount << " rows native presentation: "
            << elapsed.count() << " us\n";
  const auto *leading = FindColumn(schema, working.front().id);
  assert(table->GetColumnPosition(ColumnUtils::FindModelColumn(*table, leading->modelIndex)) == 0);
  for (const auto &column : working) {
    const auto *field = FindColumn(schema, column.id);
    auto *view = ColumnUtils::FindModelColumn(*table, field->modelIndex);
    assert(view && view->IsHidden() == !column.visible);
    const bool compactAccess = field->role == Role::Toggle &&
        field->source == Source::Session && schema.row != Row::Dimension;
    assert(view->GetTitle() ==
        (compactAccess ? wxString{} : labels[field->modelIndex]));
    CheckRendererMode(schema, *field, *view);
  }
  if (initialSort) {
    assert(table->GetSortingColumn() &&
           table->GetSortingColumn()->GetModelColumn() == 0 &&
           !table->GetSortingColumn()->IsSortOrderAscending());
  }
  if (schema.row == Row::Layer) {
    for (int width : {210, 390, 160}) {
      table->SetSize(width, 220);
      FitLayerColumns(*table, working);
      const auto *name = ColumnUtils::FindModelColumn(*table, leading->modelIndex);
      assert(name && !name->IsHidden() && name->GetMinWidth() == table->FromDIP(kMinWidth));
    }
  }
  if (schema.row == Row::Layer || schema.row == Row::Class || schema.row == Row::Position) {
    const std::string prefix = schema.row == Row::Layer ? "layer" :
                               schema.row == Row::Class ? "class" : "position";
    const auto *editable = FindColumn(schema, prefix + ".editable");
    const auto *visible = FindColumn(schema, prefix + ".visible");
    assert(editable && visible);
    auto *column = ColumnUtils::FindModelColumn(*table, editable->modelIndex);
    const auto expectedPosition = std::distance(working.begin(),
        std::ranges::find(working, editable->id, &ColumnSetting::id));
    assert(table->GetColumnPosition(column) == static_cast<unsigned>(expectedPosition));
    table->Bind(gui::EVT_ACCESS_TOGGLE, [table, first, modelIndex = editable->modelIndex](wxDataViewEvent &event) {
      assert(event.GetItem() == first && ColumnUtils::ModelIndex(event) == modelIndex);
      table->SetToggleValue(true, 0, modelIndex);
    });
    auto *renderer = dynamic_cast<gui::AccessToggleRenderer *>(column->GetRenderer());
    assert(renderer && renderer->ActivateCell({}, model, first, editable->modelIndex, nullptr));
    assert(table->GetToggleValue(0, editable->modelIndex));
    assert(!table->GetToggleValue(0, visible->modelIndex));
  }
  assert(!apply(working, working));
  assert(apply(working, defaults));
  assert(transitions == 2 && table->GetModel() == model);
  assert(table->GetStore()->m_cols == backingCols);
  assert(table->GetStore()->m_data == items);
  assert(table->GetItemCount() == rowCount);
  assert(table->GetItemData(first) == 1 && table->GetItemData(last) == rowCount);
  assert(table->IsSelected(first) && table->IsSelected(last));
  table->Destroy();
}

void CheckDefinitionAccessRendering(wxWindow *parent, perastage::tables::Id id) {
  using namespace perastage::tables;
  using gui::organization::DefinitionStore;
  auto *table = new wxDataViewListCtrl(parent, wxID_ANY);
  table->SetBackgroundColour(*wxWHITE);
  table->SetForegroundColour(*wxBLACK);
  auto *store = new DefinitionStore;
  table->AssociateModel(store);
  store->DecRef();
  gui::scene_tables::AppendColumns(*table, id, gui::scene_tables::Labels(id));
  table->AppendItem({wxVariant("Real"), wxVariant("0"), wxVariant("uuid"),
                     wxVariant(true), wxVariant(true)}, DefinitionStore::RowData(0, true));
  table->AppendItem({wxVariant("Synthetic"), wxVariant("0"), wxVariant(""),
                     wxVariant(false), wxVariant(false)}, DefinitionStore::RowData(1, false));
  const auto real = table->RowToItem(0);
  const auto synthetic = table->RowToItem(1);
  using Field = OrganizationTableColumns::Column;
  for (const auto field : {Field::Visible, Field::Editable}) {
    const auto modelColumn = static_cast<unsigned>(field);
    auto *column = ColumnUtils::FindModelColumn(*table, modelColumn);
    assert(column && !column->IsHidden());
    auto *renderer = dynamic_cast<gui::AccessToggleRenderer *>(column->GetRenderer());
    assert(renderer && renderer->PrepareForItem(store, synthetic, modelColumn));
    assert(!store->IsEnabled(synthetic, modelColumn));
    assert(!renderer->GetEnabled());
    assert(!renderer->ActivateCell({}, store, synthetic, modelColumn, nullptr));
    const auto paint = [&](const wxDataViewItem &item) {
      assert(renderer->PrepareForItem(store, item, modelColumn));
      const wxSize size(24, 24);
      wxBitmap bitmap(size);
      wxMemoryDC dc(bitmap);
      dc.SetBackground(*wxWHITE_BRUSH);
      dc.Clear();
      assert(renderer->Render(wxRect(size), &dc, 0));
      dc.SelectObject(wxNullBitmap);
      const auto image = bitmap.ConvertToImage();
      assert(image.IsOk());
      const auto *pixels = image.GetData();
      const auto length = 3 * size.x * size.y;
      assert(std::any_of(pixels, pixels + length, [](unsigned char channel) { return channel < 224; }));
      return std::vector<unsigned char>(pixels, pixels + length);
    };
    const auto unavailable = paint(synthetic);
    assert(store->IsEnabled(real, modelColumn));
    const auto enabled = paint(real);
    table->SetToggleValue(false, 0, modelColumn);
    const auto disabled = paint(real);
    assert(disabled != enabled);
    assert(unavailable != enabled && unavailable != disabled);
  }
  table->Destroy();
}

void CheckPrintTables(wxWindow *frame) {
  using namespace TablePrinter;
  PrintDocument document;
  int sections = 0;
  for (const auto &schema : perastage::tables::Registry()) {
    if (!schema.exportable) continue;
    auto *table = new wxDataViewListCtrl(frame, wxID_ANY);
    TableSource source{schema.id, table, gui::scene_tables::Labels(schema.id), false};
    wxVector<wxVariant> row;
    for (const auto &label : source.titles) {
      table->AppendTextColumn(label);
      row.push_back(wxString::Format("value<%d>&", static_cast<int>(row.size())));
    }
    const auto columns = AllColumns(source);
    assert(!columns.empty());
    PrintDocument single;
    assert(!single.Append(source, {}));
    assert(single.Append(source, {columns.back()}));
    assert(single.Html().Contains("<th>") && !single.Html().Contains("<td>"));
    table->AppendItem(row);
    table->AppendItem(row);
    table->SelectRow(0);
    PrintDocument populated;
    assert(populated.Append(source, columns));
    auto html = populated.Html();
    for (const auto &column : columns) {
      const auto cell = wxString::Format("value&lt;%d&gt;&amp;", column.modelIndex);
      assert(html.Replace(cell, "") >= 2);
    }
    assert(document.Append(source, {columns.front()}));
    assert(table->IsRowSelected(0));
    ++sections;
    table->Destroy();
  }
  assert(sections == 7);
  const auto html = document.Html();
  for (const auto &schema : perastage::tables::Registry())
    if (schema.exportable)
      assert(html.Contains("<h2>" + gui::scene_tables::Title(schema.id) + "</h2>"));
  wxBitmap bitmap(800, 1000);
  wxMemoryDC dc(bitmap);
  wxHtmlDCRenderer renderer;
  renderer.SetDC(&dc);
  renderer.SetSize(800, 1000);
  renderer.SetHtmlText(html);
  int pages = 0;
  for (int pos = 0; pos < renderer.GetTotalHeight();) {
    const auto next = renderer.FindNextPageBreak(pos);
    assert(next > pos);
    pos = next;
    ++pages;
  }
  assert(pages == sections);
}

void CheckCsvTables(wxWindow *frame) {
  using namespace TablePrinter;
  const wxString name = wxString::FromUTF8("Gijón V.4");
  const auto file = wxFileName::CreateTempFileName("perastage-csv");
  const auto read = [&]() {
    wxFile input(file);
    wxString content;
    assert(input.ReadAll(&content, wxConvUTF8));
    return content;
  };
  auto *table = new wxDataViewListCtrl(frame, wxID_ANY);
  table->AppendTextColumn("Name");
  table->AppendTextColumn("Mode");
  std::set<wxString> names;
  for (const auto &schema : perastage::tables::Registry()) {
    if (!schema.exportable) continue;
    assert(!ExportFields(schema.id).empty());
    names.insert(CsvName(schema.id, ""));
    assert(CsvName(schema.id, "/folder/" + name + ".pstg").EndsWith("_" + name + ".csv"));
    assert(WriteCsv(file, *table, {{0, "Name"}, {1, "Mode"}}));
    assert(read() == "Name,Mode\n");
  }
  assert((names == std::set<wxString>{"fixtures_untitled.csv", "trusses_untitled.csv",
      "supports_untitled.csv", "objects_untitled.csv", "focus_points_untitled.csv",
      "video_untitled.csv", "dimensions_untitled.csv"}));
  assert(CsvName(TableType::VideoDevices, "C:\\work\\a?b.pstg") == "video_a_b.csv");
  wxVector<wxVariant> cells;
  cells.push_back(name);
  cells.push_back(wxString("a,\"b\"\nc"));
  table->AppendItem(cells);
  table->AppendItem(cells);
  table->SelectRow(0);
  assert(WriteCsv(file, *table, {{1, "Mode"}, {0, "Name"}}));
  const wxString row = "\"a,\"\"b\"\"\nc\"," + name + "\n";
  assert(read() == "Mode,Name\n" + row + row);
  assert(!WriteCsv(file, *table, {}));
  assert(read() == "Mode,Name\n" + row + row);
  assert(wxRemoveFile(file));
  table->Destroy();
}

int main(int argc, char **argv) {
  if (!wxEntryStart(argc, argv) || !wxTheApp->CallOnInit())
    return 77;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Table identity");
  CheckCsvTables(frame);
  CheckPrintTables(frame);
  CheckColumnIdentity(frame);
  CheckSelectionIdentity(frame);
  CheckPreferenceMigration();
  CheckSupportExports(frame);
  CheckTransforms(frame);
  CheckSchemaColumns(frame);
  CheckCellDispatch(frame);
  using perastage::tables::Id;
  CheckDefinitionAccessRendering(frame, Id::Classes);
  CheckDefinitionAccessRendering(frame, Id::Positions);
  for (const auto &schema : perastage::tables::Registry())
    CheckNativePresentation(frame, schema.id, 100);
  CheckNativePresentation(frame, Id::Fixtures, 1000);
  CheckNativePresentation(frame, Id::Fixtures, 10000);
  delete frame;
  wxTheApp->OnExit();
  wxEntryCleanup();
}
