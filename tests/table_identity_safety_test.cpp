// This file is part of Perastage. License: GPL-3.0-or-later.
#include "columnutils.h"
#include "dataview_item_identity.h"
#include "dataview_row_drag.h"
#include "table_export_columns.h"
#include "scene_table_columns.h"
#include "table_transform_edit.h"

#include <cassert>
#include <wx/app.h>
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
  drag.Begin(1, generation);
  wxDataViewItemArray range;
  assert(drag.GetSelection(*table, 0, generation, range));
  assert(range.size() >= 3);
  assert(range.back() == table->RowToItem(0));
  assert(!drag.GetSelection(*table, 0, generation, range));

  sortColumn->SetSortOrder(false);
  assert(!drag.GetSelection(*table, 2, generation, range));
  drag.Begin(0, generation);
  assert(drag.GetSelection(*table, 2, generation, range));
  assert(range.size() == 2);
  assert(range[0] == table->RowToItem(0) && range[1] == table->RowToItem(2));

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
      wxVariant(wxString::Format("%.1f", euler[0]))});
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
      assert(column && column->GetTitle() == labels[binding.modelIndex]);
      assert(!column->IsHidden());
      if (binding.suffix == Suffix::Distance)
        assert(column->GetTitle().EndsWith("(ft)"));
      if (binding.suffix == Suffix::Mass)
        assert(column->GetTitle().EndsWith("(lb)"));
      if (binding.role == Role::Toggle)
        assert(column->GetRenderer()->GetMode() == wxDATAVIEW_CELL_ACTIVATABLE);
      else
        assert(column->GetRenderer()->GetMode() == wxDATAVIEW_CELL_INERT);
    }
  }
}

int main(int argc, char **argv) {
  if (!wxEntryStart(argc, argv) || !wxTheApp->CallOnInit())
    return 77;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Table identity");
  CheckColumnIdentity(frame);
  CheckSelectionIdentity(frame);
  CheckPreferenceMigration();
  CheckSupportExports(frame);
  CheckTransforms(frame);
  CheckSchemaColumns(frame);
  delete frame;
  wxTheApp->OnExit();
  wxEntryCleanup();
}
