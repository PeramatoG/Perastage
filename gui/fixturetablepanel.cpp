/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "dataview_edit_commit.h"
#include "columnutils.h"
#include "dataview_item_identity.h"
#include "layer_identity.h"
#include "fixturetablepanel.h"
#include "fixturetable/fixture_table_highlight_event.h"
#include "dataview_deferred_selection_guard.h"
#include "dataview_sort_profiles.h"
#include "table_presentation_controls.h"
#include "scene_table_properties.h"
#include "addressdialog.h"
#include "configmanager.h"
#include "consolepanel.h"
#include "fixtureeditdialog.h"
#include "fixture_label_access.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "layout_fixture_labels.h"
#include <wx/menu.h>
#include "fixturetable/fixture_table_columns.h"
#include "localized_unit_labels.h"
#include "fixturetable/fixture_table_edit_service.h"
#include "fixturetable/fixture_table_parser.h"
#include "fixturetablepanel_ui_helpers.h"
#include "fixturetablepanel_update_types.h"
#include "gdtf_fixture_category.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "guiconfigservices.h"
#include "hoist_load_recalculation_prompt.h"
#include "hang_position_dialog.h"
#include "layerpanel.h"
#include "mainwindow.h"
#include "table_transform_edit.h"
#include "patchmanager.h"
#include "fixture_patch_edit_plan.h"
#include "projectutils.h"
#include "riggingpanel.h"
#include "selection_origin_token.h"
#include "scene_view_refresh.h"
#include "scene_navigator_actions.h"
#include "scene_node_operations.h"
#include "stringutils.h"
#include "summarypanel.h"
#include "units/unit_label_utils.h"
#include "units/units.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <wx/aui/aui.h>
#include <wx/choicdlg.h>
#include <wx/colordlg.h>
#include <wx/dcmemory.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/notebook.h>
#include <wx/tokenzr.h>
#include <wx/version.h>
#include <wx/wupdlock.h>
namespace fs = std::filesystem;
namespace {
// Converts UUID selection order into the current row indexes for row-based edits.
std::vector<int> BuildRowsFromSelectionOrderUuids(
    const std::vector<std::string> &selectionOrderUuids,
    const gui::StableDataViewIdentityIndex &identityIndex) {
  std::vector<int> rows;
  rows.reserve(selectionOrderUuids.size());
  for (const auto &uuid : selectionOrderUuids)
    if (const auto row = identityIndex.ModelRowForUuid(uuid))
      rows.push_back(static_cast<int>(*row));
  return rows;
}

// Returns the UTF-8 degree symbol used across fixture table labels.
const wxString &DegreeSymbol() {
  static const wxString kDegreeSymbol = wxString::FromUTF8("\xC2\xB0");
  return kDegreeSymbol;
}

class ConfigManagerSceneAdapter
    : public FixtureTableEditService::ISceneAdapter {
public:
  // Stores an undo checkpoint for fixture table edits.
  void PushUndoState(const std::string &description) override {
    GetDefaultGuiConfigServices().LegacyConfigManager().PushUndoState(
        description);
  }

  // Exposes the active scene for fixture table edit operations.
  MvrScene &GetScene() override {
    return GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  }

  perastage::query::PropertyEditAccess GetPropertyEditAccess() const override {
    return std::cref(GetDefaultGuiConfigServices().LegacyConfigManager().GetSceneAccessIndex());
  }

  // Reads the configured distance unit system for formatting and parsing.
  Units::DistanceUnitSystem GetDistanceUnitSystem() const override {
    const auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
    return Units::ParseDistanceUnitSystem(
        cfg.GetValue("ui_distance_unit_system"));
  }

  // Reads the configured weight unit system for formatting and parsing.
  Units::WeightUnitSystem GetWeightUnitSystem() const override {
    const auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
    return Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system"));
  }
};

// Refreshes 2D/3D viewers after fixture data changes.
void RefreshViewersForFixtureUpdate(
    FixtureTablePanel::SceneDataUpdateType updateType) {
  const bool requiresFullSceneUpdate =
      FixtureTablePanel::RequiresFullViewerSceneUpdate(updateType);
  gui::sceneviewrefresh::RefreshSceneViewsAfterTableEdit(
      FixtureTablePanel::Instance(),
      requiresFullSceneUpdate ? gui::sceneviewrefresh::SceneUpdateScope::Full
                              : gui::sceneviewrefresh::SceneUpdateScope::Light);
}

// Determines whether a scene update type requires rigging panel refresh.
bool RequiresRiggingRefresh(FixtureTablePanel::SceneDataUpdateType updateType) {
  using SceneDataUpdateType = FixtureTablePanel::SceneDataUpdateType;
  switch (updateType) {
  case SceneDataUpdateType::kWeightOrPosition:
  case SceneDataUpdateType::kGeneral:
    return true;
  case SceneDataUpdateType::kVisualLabelOnly:
  case SceneDataUpdateType::kPatchOnly:
  case SceneDataUpdateType::kAppearanceOnly:
  case SceneDataUpdateType::kCategoryOnly:
  case SceneDataUpdateType::kTransformOnly:
  case SceneDataUpdateType::kMetadataOnly:
  case SceneDataUpdateType::kFixtureIdOnly:
    return false;
  }
  return true;
}

// Determines whether a scene update type requires summary panel refresh.
bool ShouldRefreshFixtureSummary(
    FixtureTablePanel::SceneDataUpdateType updateType) {
  using SceneDataUpdateType = FixtureTablePanel::SceneDataUpdateType;
  switch (updateType) {
  case SceneDataUpdateType::kGeneral:
  case SceneDataUpdateType::kCategoryOnly:
  case SceneDataUpdateType::kWeightOrPosition:
  case SceneDataUpdateType::kMetadataOnly:
    return true;
  case SceneDataUpdateType::kVisualLabelOnly:
  case SceneDataUpdateType::kPatchOnly:
  case SceneDataUpdateType::kAppearanceOnly:
  case SceneDataUpdateType::kTransformOnly:
  case SceneDataUpdateType::kFixtureIdOnly:
    return false;
  }
  return true;
}

// Checks whether a table cell is currently marked with a red validation color.
bool IsRedCell(const ColorfulDataViewListStore *store, int row, int col) {
  if (!store || row < 0 || col < 0)
    return false;

  const size_t rowIndex = static_cast<size_t>(row);
  const size_t colIndex = static_cast<size_t>(col);
  if (rowIndex >= store->cellAttrs.size())
    return false;
  if (colIndex >= store->cellAttrs[rowIndex].size())
    return false;

  const wxDataViewItemAttr &attr = store->cellAttrs[rowIndex][colIndex];
  return attr.HasColour() && attr.GetColour() == *wxRED;
}

// Renders and assigns the fixture color swatch cell for a given row.
void SetFixtureColorCell(wxDataViewListCtrl *table, int row,
                         const std::string &hexColor) {
  if (!table || row == wxNOT_FOUND || hexColor.empty())
    return;
  wxBitmap bmp(16, 16);
  wxMemoryDC dc(bmp);
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(wxBrush(wxColour(wxString::FromUTF8(hexColor))));
  dc.DrawRectangle(0, 0, 16, 16);
  dc.SelectObject(wxNullBitmap);

  wxVariant colorValue;
  colorValue << wxDataViewIconText(wxString::FromUTF8(hexColor), bmp);
  table->SetValue(
      colorValue, row,
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::VisualColor));
}
} // namespace

// Initializes the fixture table UI, columns, and event bindings.
FixtureTablePanel::FixtureTablePanel(wxWindow *parent,
                                     IGuiConfigServices *services,
                                     gui::InitialPopulationPolicy populationPolicy)
    : wxPanel(parent, wxID_ANY),
      guiConfigServices(services ? services : &GetDefaultGuiConfigServices()) {
  store = new ColorfulDataViewListStore();
  wxBoxSizer *sizer = new wxBoxSizer(wxVERTICAL);
  table = new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, wxDV_MULTIPLE | wxDV_ROW_LINES);
  table->AssociateModel(store);
  store->DecRef();

  table->SetAlternateRowColour(wxColour(40, 40, 40));
  const wxColour selectionBackground = gui::FixtureSelectionColor();
  const wxColour selectionForeground(0, 0, 0);
  store->SetSelectionColours(selectionBackground, selectionForeground);
  BindTableHoverEvents(table, this, &FixtureTablePanel::OnMouseMove,
                       &FixtureTablePanel::OnMouseLeave);
  table->CallAfter([this]() {
    BindTableHoverEvents(table, this, &FixtureTablePanel::OnMouseMove,
                         &FixtureTablePanel::OnMouseLeave);
  });
  table->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED,
              &FixtureTablePanel::OnSelectionChanged, this);

  table->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU,
              &FixtureTablePanel::OnItemActivated, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED,
              &FixtureTablePanel::OnContextMenu, this);
  table->Bind(wxEVT_DATAVIEW_COLUMN_SORTED, &FixtureTablePanel::OnColumnSorted,
              this);

  deferredSelectionGuard = std::make_unique<gui::DataViewDeferredSelectionGuard>(
      this, table,
      [this](const wxDataViewItem &item) { return UuidForItem(item); },
      [this](const std::string &uuid) {
        return gui::ItemForUuid(*table, identityIndex, uuid);
      },
      [this]() { SyncSelectionFromTable(); },
      [this]() { UpdateSelectionHighlight(); });

  InitializeTable();
  gui::scene_tables::AddTablePresentationControls(*sizer, *table,
      perastage::tables::Id::Fixtures, guiConfigServices->Preferences(), [this] {
        deferredSelectionGuard->Cancel();
        dragSelecting = false;
        startRow = wxNOT_FOUND;
      });
  if (populationPolicy == gui::InitialPopulationPolicy::Immediate)
    ReloadData();

  sizer->Add(table, 1, wxEXPAND | wxALL, 5);
  SetSizer(sizer);
}

// Releases singleton ownership when the fixture table panel is destroyed.
FixtureTablePanel::~FixtureTablePanel() {
  if (wxAuiManager *manager = wxAuiManager::GetManager(this))
    manager->DetachPane(this);
  SetInstance(nullptr);
  store = nullptr;
}

// Configures fixture table columns and unit-aware header labels.
void FixtureTablePanel::InitializeTable() {
  auto &cfg = guiConfigServices->LegacyConfigManager();
  const auto distanceUnit =
      Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
  const auto weightUnit =
      Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system"));
  columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Fixtures, distanceUnit, weightUnit);
  gui::scene_tables::AppendColumns(*table, perastage::tables::Id::Fixtures, columnLabels, true);
  DataViewSortProfiles::ConfigureFixture(*store);
}

// Rebuilds table rows from scene fixtures and reapplies validation highlights.
void FixtureTablePanel::ReloadData() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
  if (!table || !store)
    return;
  table->Freeze();
  wxWindowUpdateLocker locker(table);

  auto &cfg = guiConfigServices->LegacyConfigManager();
  const auto distanceUnit =
      Units::ParseDistanceUnitSystem(cfg.GetValue("ui_distance_unit_system"));
  const auto weightUnit =
      Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system"));
  columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Fixtures, distanceUnit, weightUnit);
  ColumnUtils::SetModelTitles(*table, columnLabels);

  wxEventBlocker selectionBlocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  identityIndex.Clear();

  store->DeleteAllItems();
  gdtfPaths.clear();
  rowUuids.clear();


  const perastage::organization::PositionIndex positions(guiConfigServices->LegacyConfigManager().GetScene());
  const auto &fixtures =
      guiConfigServices->LegacyConfigManager().GetScene().fixtures;

  std::vector<std::pair<std::string, const Fixture *>> sorted;
  sorted.reserve(fixtures.size());
  for (const auto &[uuid, fixture] : fixtures)
    sorted.emplace_back(uuid, &fixture);

  std::sort(sorted.begin(), sorted.end(), [&](const auto &A, const auto &B) {
    const Fixture *a = A.second;
    const Fixture *b = B.second;
    if (a->fixtureId != b->fixtureId)
      return a->fixtureId < b->fixtureId;
    if (a->gdtfSpec != b->gdtfSpec)
      return StringUtils::NaturalLess(a->gdtfSpec, b->gdtfSpec);
    auto addrA = FixtureTableParser::ParseAddress(a->address);
    auto addrB = FixtureTableParser::ParseAddress(b->address);
    if (addrA.universe != addrB.universe)
      return addrA.universe < addrB.universe;
    return addrA.channel < addrB.channel;
  });

  for (const auto &pair : sorted) {
    const std::string &uuid = pair.first;
    const Fixture *fixture = pair.second;
    wxVector<wxVariant> row;

    const auto cells = gui::scene_tables::FormatCommonCells(
        perastage::query::ProjectRow(*fixture), distanceUnit);
    const wxString &name = cells.name;
    long fixtureID = static_cast<long>(fixture->fixtureId);
    wxString layer = fixture->layerUuid == layerdomain::DefaultLayerUuid()
                         ? wxString()
                         : wxString::FromUTF8(fixture->layer);
    long universe = 0;
    long channel = 0;
    if (!fixture->address.empty()) {
      wxStringTokenizer tk(wxString::FromUTF8(fixture->address), ".");
      if (tk.HasMoreTokens())
        tk.GetNextToken().ToLong(&universe);
      if (tk.HasMoreTokens())
        tk.GetNextToken().ToLong(&channel);
    }
    std::string fullPath;
    if (!fixture->gdtfSpec.empty()) {
      const std::string &base =
          guiConfigServices->LegacyConfigManager().GetScene().basePath;
      fs::path p = base.empty() ? fs::path(fixture->gdtfSpec)
                                : fs::path(base) / fixture->gdtfSpec;
      fullPath = p.string();
    }
    wxString gdtfFull = wxString::FromUTF8(fullPath);
    gdtfPaths.push_back(gdtfFull);
    wxString gdtf = wxString::FromUTF8(fixture->ModelFileName());
    wxString type = wxString::FromUTF8(fixture->typeName);
    if (type.empty())
      type = wxFileName(gdtfFull).GetName();
    wxString mode = wxString::FromUTF8(fixture->gdtfMode);

    int chCount = GetGdtfModeChannelCount(std::string(gdtfFull.ToUTF8()),
                                          fixture->gdtfMode);
    wxString chCountStr =
        chCount >= 0 ? wxString::Format("%d", chCount) : wxString();

    const auto &[posX, posY, posZ] = cells.position;
    const auto positionKey = positions.For(*fixture);
    const wxString posName = positionKey.state == perastage::organization::PositionState::Unassigned
        ? wxString{} : gui::organization::PositionLabel(positions, positionKey);

    auto euler = MatrixUtils::MatrixToEuler(fixture->transform);
    wxString roll = gui::FormatTableAngle(euler[2]) + DegreeSymbol();
    wxString pitch = gui::FormatTableAngle(euler[1]) + DegreeSymbol();
    wxString yaw = gui::FormatTableAngle(euler[0]) + DegreeSymbol();

    row.push_back(fixtureID);
    row.push_back(name);
    row.push_back(type);
    row.push_back(layer);
    row.push_back(posName);
    row.push_back(universe);
    row.push_back(channel);
    row.push_back(mode);
    row.push_back(chCountStr);
    row.push_back(gdtf);
    row.push_back(posX);
    row.push_back(posY);
    row.push_back(posZ);
    row.push_back(roll);
    row.push_back(pitch);
    row.push_back(yaw);
    wxString power = fixture->HasPlanningPower() ? wxString::Format("%.1f", fixture->powerConsumptionW) : wxString::FromUTF8("—");
    wxString weight = wxString::FromUTF8(Units::FormatWeightFromKilograms(
        fixture->weightKg, weightUnit, Units::ValueFormatContext::Table));
    wxString category = wxString::FromUTF8(fixture->category);
    row.push_back(power);
    row.push_back(weight);
    row.push_back(category);
    wxString color = wxString::FromUTF8(fixture->visualColorHex);
    if (!color.IsEmpty()) {
      wxColour col(color);
      wxBitmap bmp(16, 16);
      {
        wxMemoryDC dc(bmp);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(col));
        dc.DrawRectangle(0, 0, 16, 16);
        dc.SelectObject(wxNullBitmap);
      }
      wxDataViewIconText iconText(color, bmp);
      wxVariant var;
      var << iconText;
      row.push_back(var);
    } else {
      wxVariant var;
      var << wxDataViewIconText();
      row.push_back(var);
    }
    wxString mvrColor = wxString::FromUTF8(fixture->mvrFixtureColorHex);
    if (!mvrColor.IsEmpty()) {
      wxColour col(mvrColor);
      wxBitmap bmp(16, 16);
      {
        wxMemoryDC dc(bmp);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(col));
        dc.DrawRectangle(0, 0, 16, 16);
        dc.SelectObject(wxNullBitmap);
      }
      wxVariant var;
      var << wxDataViewIconText(mvrColor, bmp);
      row.push_back(var);
    } else {
      wxVariant var;
      var << wxDataViewIconText();
      row.push_back(var);
    }
    row.push_back(gui::organization::ReferenceLabel(guiConfigServices->LegacyConfigManager().GetScene(),
        {perastage::organization::OrganizationKind::Class, fixture->classing}));
    row.push_back(gui::organization::ReferenceLabel(guiConfigServices->LegacyConfigManager().GetScene(),
        {perastage::organization::OrganizationKind::Group, fixture->parentGroupUuid}));
    const auto &objects = cfg.GetScene().sceneObjects;
    const auto focus = objects.find(fixture->focus);
    row.push_back(focus != objects.end() && focus->second.kind == SceneObjectKind::FocusPoint
        ? wxString::FromUTF8(focus->second.name) : wxString::FromUTF8(fixture->focus));
    row.push_back(wxString::FromUTF8(fixture->function));
    const wxUIntPtr rowKey = nextRowKey++;
    store->AppendItem(row, rowKey);
    rowUuids.push_back(uuid);
    identityIndex.Add(rowKey, uuid, {std::string(gdtfFull.ToUTF8()), {}});
    identityIndex.SetModelRow(rowKey, static_cast<unsigned>(rowUuids.size() - 1));
    rowUuids.back() = identityIndex.UuidForKey(rowKey);
  }

  RestoreTableSelection(cfg.GetSelectedFixtures());

  RunValidationHighlights(SceneDataUpdateType::kGeneral);
  HighlightFixture(highlightedUuid, highlightedRelatedUuids, true);

  // Let wxDataViewListCtrl manage column headers and sorting
  if (LayerPanel::Instance())
    LayerPanel::Instance()->ReloadLayers();
  if (SummaryPanel::Instance())
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
  table->Thaw();
}

// Handles context-menu editing actions and only applies scene updates when data
// actually changes.
void FixtureTablePanel::OnContextMenu(wxDataViewEvent &event) {
  const auto generation = identityIndex.Generation();
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyItemActivated(event.GetItem(), ColumnUtils::ModelIndex(event));
  wxDataViewItem item = event.GetItem();
  int col = ColumnUtils::ModelIndex(event);
  const auto namedColumn = FixtureTableColumns::FromIndex(col);
  if (UuidForItem(item).empty() || !namedColumn || *namedColumn == FixtureTableColumns::Column::FocusPoint ||
      static_cast<size_t>(col) >= columnLabels.size())
    return;

  wxDataViewItemArray selections;
  table->GetSelections(selections);
  if (selections.empty())
    selections.push_back(item);

  std::vector<std::string> selectedUuids;
  for (const auto &itSel : selections) {
    const std::string uuid = UuidForItem(itSel);
    if (!uuid.empty())
      selectedUuids.push_back(uuid);
  }
  std::vector<std::string> editUuids = selectedUuids;
  const auto &fixtures = guiConfigServices->LegacyConfigManager().GetScene().fixtures;
  using EditColumn = FixtureTableColumns::Column;
  if (FixtureTableColumns::IsTypeLevelPropagated(*namedColumn) || *namedColumn == EditColumn::ModelFile) {
    for (const auto &[uuid, fixture] : fixtures) {
      if (std::ranges::any_of(selectedUuids, [&](const auto &selected) {
            const auto source = fixtures.find(selected);
            return source != fixtures.end() && source->second.typeName == fixture.typeName &&
                   (!FixtureTableColumns::IsVisualColor(*namedColumn) ||
                    source->second.gdtfMode == fixture.gdtfMode);
          }))
        editUuids.push_back(uuid);
    }
  }
  if (*namedColumn == EditColumn::Mode) {
    const auto row = table->ItemToRow(item);
    if (row < gdtfPaths.size()) {
      for (std::size_t other = 0; other < gdtfPaths.size() && other < rowUuids.size(); ++other)
        if (gdtfPaths[other] == gdtfPaths[row])
          editUuids.push_back(rowUuids[other]);
    }
  }

  const gui::scene_tables::EditAccess editAccess(
      *this, guiConfigServices->LegacyConfigManager(),
      perastage::scene_identity::ObjectKind::Fixture, editUuids);
  if (!editAccess.Validate())
    return;


  // Model file column opens file dialog
  if (col ==
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::ModelFile)) {
    bool changed = false;
    wxString fixDir =
        wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("fixtures"));
    wxFileDialog fdlg(this, _("Select GDTF file"), fixDir, wxEmptyString, "*.gdtf",
                      wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() == wxID_OK && identityIndex.Generation() == generation && editAccess.Validate()) {
      wxString path = fdlg.GetPath();
      std::vector<std::string> pathUuids;
      for (std::size_t other = 0; other < gdtfPaths.size() && other < rowUuids.size(); ++other)
        if (gdtfPaths[other] == path)
          pathUuids.push_back(rowUuids[other]);
      const gui::scene_tables::EditAccess pathAccess(
          *this, guiConfigServices->LegacyConfigManager(),
          perastage::scene_identity::ObjectKind::Fixture, pathUuids);
      if (!pathAccess.Validate())
        return;
      float w = 0.0f, p = 0.0f;
      std::string pathUtf8(path.ToUTF8());
      GetGdtfProperties(pathUtf8, w, p);
      wxString typeName = wxString::FromUTF8(GetGdtfFixtureName(pathUtf8));
      if (typeName.empty())
        typeName = wxFileName(path).GetName();
      wxString fileName = fdlg.GetFilename();
      const std::string typeNameUtf8 = std::string(typeName.ToUTF8());
      const auto dictColor = GdtfDictionary::Get(typeNameUtf8);

      std::vector<std::string> prevTypes;
      std::unordered_set<std::string> prevTypeSet;

      for (const auto &itSel : selections) {
        int r = table->ItemToRow(itSel);
        if (r == wxNOT_FOUND)
          continue;

        wxVariant prevType;
        table->GetValue(
            prevType, r,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
        const std::string prevTypeUtf8 =
            std::string(prevType.GetString().ToUTF8());
        prevTypes.push_back(prevTypeUtf8);
        if (!prevTypeUtf8.empty())
          prevTypeSet.insert(prevTypeUtf8);

        if ((size_t)r >= gdtfPaths.size())
          gdtfPaths.resize(table->GetItemCount());

        wxVariant existingModelFile;
        table->GetValue(existingModelFile, r,
                        FixtureTableColumns::ToIndex(
                            FixtureTableColumns::Column::ModelFile));
        wxVariant existingTypeName;
        table->GetValue(
            existingTypeName, r,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));

        const bool rowChanged = gdtfPaths[static_cast<size_t>(r)] != path ||
                                existingModelFile.GetString() != fileName ||
                                existingTypeName.GetString() != typeName;
        if (!rowChanged)
          continue;

        SetGdtfPathForRow(static_cast<unsigned int>(r), path);
        table->SetValue(wxVariant(fileName), r,
                        FixtureTableColumns::ToIndex(
                            FixtureTableColumns::Column::ModelFile));
        table->SetValue(
            wxVariant(typeName), r,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));

        wxString pstr = wxString::Format("%.1f", p);
        wxString wstr = wxString::Format("%.2f", w);
        table->SetValue(
            wxVariant(pstr), r,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Power));
        table->SetValue(
            wxVariant(wstr), r,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Weight));
        if (dictColor && !dictColor->visualColorHex.empty())
          SetFixtureColorCell(table, r, dictColor->visualColorHex);
        changed = true;
      }

      for (unsigned int i = 0; i < table->GetItemCount(); ++i) {
        wxVariant typeVar;
        table->GetValue(
            typeVar, i,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
        const std::string currentType =
            std::string(typeVar.GetString().ToUTF8());
        if (prevTypeSet.find(currentType) == prevTypeSet.end())
          continue;

        if ((size_t)i >= gdtfPaths.size())
          gdtfPaths.resize(table->GetItemCount());

        wxVariant existingModelFile;
        table->GetValue(existingModelFile, i,
                        FixtureTableColumns::ToIndex(
                            FixtureTableColumns::Column::ModelFile));
        wxVariant existingTypeName;
        table->GetValue(
            existingTypeName, i,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));

        const bool rowChanged = gdtfPaths[static_cast<size_t>(i)] != path ||
                                existingModelFile.GetString() != fileName ||
                                existingTypeName.GetString() != typeName;
        if (!rowChanged)
          continue;

        SetGdtfPathForRow(i, path);
        table->SetValue(wxVariant(fileName), i,
                        FixtureTableColumns::ToIndex(
                            FixtureTableColumns::Column::ModelFile));
        table->SetValue(
            wxVariant(typeName), i,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));

        wxString pstr = wxString::Format("%.1f", p);
        wxString wstr = wxString::Format("%.2f", w);
        table->SetValue(
            wxVariant(pstr), i,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Power));
        table->SetValue(
            wxVariant(wstr), i,
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Weight));
        if (dictColor && !dictColor->visualColorHex.empty())
          SetFixtureColorCell(table, i, dictColor->visualColorHex);
        changed = true;
      }

      PropagateTypeValues(selections, FixtureTableColumns::ToIndex(
                                          FixtureTableColumns::Column::Power));
      PropagateTypeValues(selections, FixtureTableColumns::ToIndex(
                                          FixtureTableColumns::Column::Weight));

      wxString dictMode;
      if (!prevTypes.empty()) {
        if (auto entry = GdtfDictionary::Get(prevTypes[0]))
          dictMode = wxString::FromUTF8(entry->mode);
      }
      if (changed)
        ApplyModeForGdtf(path, dictMode);

      // Project table GDTF changes stay project-scoped and do not promote files
      // into the user library.
    }
    if (!changed)
      return;
    RestoreTableSelection(selectedUuids);
    const auto updateType =
        CombineUpdateTypes(UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::ModelFile)),
                           UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::Power)));
    UpdateSceneData(true, updateType, nullptr, col);
    RefreshViewersForFixtureUpdate(updateType);
    return;
  }

  // Mode column shows available modes of the selected GDTF
  if (col == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Mode)) {
    int r = table->ItemToRow(item);
    if (r == wxNOT_FOUND)
      return;

    wxString gdtfPath;
    if ((size_t)r < gdtfPaths.size())
      gdtfPath = gdtfPaths[r];

    std::vector<std::string> modes =
        GetGdtfModes(std::string(gdtfPath.ToUTF8()));
    if (modes.size() <= 1)
      return;

    wxArrayString choices;
    for (const auto &m : modes)
      choices.push_back(wxString::FromUTF8(m));

    wxSingleChoiceDialog dlg(this, _("Select DMX mode"), _("DMX Mode"), choices);
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;

    wxString sel = dlg.GetStringSelection();

    for (const auto &itSel : selections) {
      int sr = table->ItemToRow(itSel);
      if (sr == wxNOT_FOUND)
        continue;
      if ((size_t)sr >= gdtfPaths.size())
        continue;
      if (gdtfPaths[sr] != gdtfPath)
        continue;

      table->SetValue(wxVariant(sel), sr, col);

      int chCount = GetGdtfModeChannelCount(std::string(gdtfPath.ToUTF8()),
                                            std::string(sel.ToUTF8()));
      wxString chStr =
          chCount >= 0 ? wxString::Format("%d", chCount) : wxString();
      table->SetValue(wxVariant(chStr), sr,
                      FixtureTableColumns::ToIndex(
                          FixtureTableColumns::Column::ChannelCount));
    }
    ApplyModeForGdtf(gdtfPath, sel);

    RestoreTableSelection(selectedUuids);
    const auto updateType =
        CombineUpdateTypes(UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::Mode)),
                           UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::ChannelCount)));
    UpdateSceneData(true, updateType, nullptr, col);
    RefreshViewersForFixtureUpdate(updateType);
    return;
  }

  // Layer column uses existing layer list
  if (col == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Layer)) {
    auto layers = guiConfigServices->LegacyConfigManager().GetLayerNames();
    wxArrayString choices;
    for (const auto &n : layers)
      choices.push_back(wxString::FromUTF8(n));
    wxSingleChoiceDialog dlg(this, _("Select layer"), _("Layer"), choices);
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;
    wxString sel = dlg.GetStringSelection();
    if (!editAccess.ValidateLayer(sel))
      return;
    wxString val =
        sel == wxString::FromUTF8(DEFAULT_LAYER_NAME) ? wxString() : sel;
    for (const auto &itSel : selections) {
      int r = table->ItemToRow(itSel);
      if (r != wxNOT_FOUND)
        table->SetValue(wxVariant(val), r, col);
    }
    PropagateTypeValues(selections, col);
    const auto updateType = UpdateTypeForColumn(col);
    UpdateSceneData(true, updateType, nullptr, col);
    return;
  }

  // Channel column edits both universe and channel
  if (col ==
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel)) {
    int r = table->ItemToRow(item);
    if (r == wxNOT_FOUND)
      return;

    wxVariant vUni, vCh;
    table->GetValue(
        vUni, r,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe));
    table->GetValue(
        vCh, r,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel));
    AddressDialog dlg(this, vUni.GetLong(), vCh.GetLong());
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;

    int newUni = dlg.GetUniverse();
    int newCh = dlg.GetChannel();
    if (newUni < 1 || newCh < 1 || newCh > 512)
      return;

    wxDataViewItemArray adrSelections;
    table->GetSelections(adrSelections);
    if (adrSelections.empty())
      adrSelections.push_back(item);

    std::vector<int> selectedRows;
    for (const auto &itSel : adrSelections) {
      int row = table->ItemToRow(itSel);
      if (row != wxNOT_FOUND)
        selectedRows.push_back(row);
    }

    auto orderedRows = FixtureTableEditService::BuildOrderedRows(
        selectedRows,
        BuildRowsFromSelectionOrderUuids(selectionOrderUuids, identityIndex));

    std::vector<int> counts;
    counts.reserve(orderedRows.size());
    for (int row : orderedRows) {
      wxVariant vCount;
      table->GetValue(vCount, row,
                      FixtureTableColumns::ToIndex(
                          FixtureTableColumns::Column::ChannelCount));
      long c = 1;
      if (!vCount.GetString().ToLong(&c))
        c = 1;
      if (c < 1)
        c = 1;
      counts.push_back(static_cast<int>(c));
    }

    // One explicit edit preserves its authored start; batches remain sequential.
    const auto addrs = perastage::patch::PlanTablePatch(counts, newUni, newCh);
    for (size_t i = 0; i < orderedRows.size() && i < addrs.size(); ++i) {
      table->SetValue(
          wxVariant(addrs[i].universe), orderedRows[i],
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe));
      table->SetValue(
          wxVariant(addrs[i].channel), orderedRows[i],
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel));
    }

    RestoreTableSelection(selectedUuids);
    const auto updateType =
        CombineUpdateTypes(UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::Universe)),
                           UpdateTypeForColumn(FixtureTableColumns::ToIndex(
                               FixtureTableColumns::Column::Channel)));
    UpdateSceneData(true, updateType, nullptr, col);
    RefreshViewersForFixtureUpdate(updateType);
    return;
  }

  int baseRow = table->ItemToRow(item);
  if (baseRow == wxNOT_FOUND)
    return;

  wxVariant current;
  table->GetValue(current, baseRow, col);

  if (col ==
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category)) {
    const wxArrayString choices = {
        "Beam",   "Blinder", "Conventional", "FX",    "Hoist",
        "Hybrid", "Laser",   "LED",          "Smoke", "Spot",
        "Strobe", "Unknown", "Video",        "Wash"};
    wxSingleChoiceDialog dlg(this, _("Select category"), _("Category"), choices);
    if (!current.GetString().empty()) {
      int sel = choices.Index(current.GetString());
      if (sel != wxNOT_FOUND)
        dlg.SetSelection(sel);
    }
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;
    const wxString value = dlg.GetStringSelection();
    std::unordered_set<std::string> selectedTypes;
    for (const auto &it : selections) {
      int r = table->ItemToRow(it);
      if (r == wxNOT_FOUND)
        continue;
      wxVariant typeValue;
      table->GetValue(
          typeValue, r,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
      selectedTypes.insert(std::string(typeValue.GetString().ToUTF8()));
    }

    std::vector<unsigned int> affectedRows;
    affectedRows.reserve(table->GetItemCount());
    for (unsigned int row = 0; row < table->GetItemCount(); ++row) {
      wxVariant typeValue;
      table->GetValue(
          typeValue, row,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
      const std::string typeName = std::string(typeValue.GetString().ToUTF8());
      if (selectedTypes.find(typeName) != selectedTypes.end())
        affectedRows.push_back(row);
    }

    {
      wxWindowUpdateLocker locker(table);
      for (const auto row : affectedRows) {
        wxVariant currentValue;
        table->GetValue(currentValue, row, col);
        if (currentValue.GetString() == value)
          continue;

        table->SetValue(wxVariant(value), row, col);
      }
    }

    for (const auto row : affectedRows) {
      if (row < rowUuids.size())
        manualCategoryUuidsPending.insert(rowUuids[row]);
    }

    const auto updateType = UpdateTypeForColumn(col);
    UpdateSceneData(true, updateType, &affectedRows);

    auto &fixtures =
        guiConfigServices->LegacyConfigManager().GetScene().fixtures;
    for (const auto row : affectedRows) {
      if (row >= table->GetItemCount())
        continue;
      store->ClearCellTextColour(
          row,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category));
      if (row >= rowUuids.size())
        continue;
      const auto itFixture = fixtures.find(rowUuids[row]);
      if (itFixture == fixtures.end())
        continue;
      if (itFixture->second.categorySource ==
          GdtfFixtureCategory::kAutoFallbackSource) {
        store->SetCellTextColour(row, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category), *wxRED);
      }
    }
    return;
  }

  const bool isVisualColor =
      col ==
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::VisualColor);
  const bool isColorFilter =
      col == FixtureTableColumns::ToIndex(
                 FixtureTableColumns::Column::MvrColor);
  if (isVisualColor || isColorFilter) {
    wxColourData data;
    data.SetChooseFull(true);
    wxColour initial(current.GetString());
    data.SetColour(initial);
    wxColourDialog cdlg(this, &data);
    if (cdlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;
    wxColour selCol = cdlg.GetColourData().GetColour();
    wxString value = selCol.GetAsString(wxC2S_HTML_SYNTAX);
    wxBitmap bmp(16, 16);
    {
      wxMemoryDC dc(bmp);
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(selCol));
      dc.DrawRectangle(0, 0, 16, 16);
      dc.SelectObject(wxNullBitmap);
    }
    wxDataViewIconText iconText(value, bmp);
    wxVariant var;
    var << iconText;
    for (const auto &it : selections) {
      int r = table->ItemToRow(it);
      if (r != wxNOT_FOUND)
        table->SetValue(var, r, col);
    }
    if (isVisualColor)
      PropagateTypeValues(selections, col);
    RestoreTableSelection(selectedUuids);
    const auto updateType = UpdateTypeForColumn(col);
    UpdateSceneData(true, updateType, nullptr, col);
    RefreshViewersForFixtureUpdate(updateType);
    return;
  }

  if (*namedColumn == FixtureTableColumns::Column::Group)
    return;

  if (*namedColumn == FixtureTableColumns::Column::HangPosition || *namedColumn == FixtureTableColumns::Column::Class) {
    using perastage::organization::OrganizationKind;
    gui::organization::EditTableAssignment(this, guiConfigServices->LegacyConfigManager(),
        *namedColumn == FixtureTableColumns::Column::Class ? OrganizationKind::Class : OrganizationKind::Position,
        perastage::scene_identity::ObjectKind::Fixture, selectedUuids, UuidForItem(item),
        [&] { return identityIndex.Generation() == generation; });
    return;
  }

  auto &config = guiConfigServices->LegacyConfigManager();
  const auto selectionRevision = config.GetSelectionRevision();
  wxTextEntryDialog dlg(this, _("Edit value:"), columnLabels[col],
                        current.GetString());
  if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate() ||
      config.GetSelectionRevision() != selectionRevision)
    return;

  wxString raw = dlg.GetValue();
  bool trailingSpace = raw.EndsWith(" ");
  wxString value = raw;
  if (*namedColumn != FixtureTableColumns::Column::Function) value.Trim(true).Trim(false);

  {
    const auto edit = gui::scene_tables::EditPropertyCell(
        config, *table, identityIndex, selections, perastage::tables::Id::Fixtures,
        col, value, Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system")), "edit fixture", false);
    using gui::scene_tables::CellEdit;
    if (edit.status == CellEdit::Changed) {
      FixtureTableEditService::LogUpdatedFixtures(config.GetScene(), edit.affected);
      RestoreTableSelection(selectedUuids);
      RefreshViewersForFixtureUpdate(UpdateTypeForColumn(col));
    }
    if (edit.status != CellEdit::Specialized)
      return;
  }

  const bool intCol = FixtureTableColumns::IsInteger(*namedColumn);
  const bool numericCol =
      intCol || FixtureTableColumns::IsNumeric(*namedColumn);
  bool relative = false;
  double delta = 0.0;
  if (!intCol && FixtureTableColumns::IsTransform(*namedColumn) &&
      (value.StartsWith("++") || value.StartsWith("--"))) {
    wxString numStr = value.Mid(2);
    if (numStr.ToDouble(&delta) && std::isfinite(delta)) {
      if (value.StartsWith("--"))
        delta = -delta;
      relative = true;
    }
  }

  if (numericCol) {
    if (relative) {
      for (const auto &it : selections) {
        int r = table->ItemToRow(it);
        if (r == wxNOT_FOUND)
          continue;
        wxVariant cv;
        table->GetValue(cv, r, col);
        wxString cur = cv.GetString();
        if (FixtureTableColumns::IsRotation(*namedColumn)) {
          if (!DegreeSymbol().empty())
            cur.Replace(DegreeSymbol(), "");
        }
        double curVal = 0.0;
        if (!cur.ToDouble(&curVal) || !std::isfinite(curVal))
          continue;
        double newVal = curVal + delta;
        wxString out;
        if (FixtureTableColumns::IsRotation(*namedColumn))
          out = wxString::Format("%.1f", newVal) + DegreeSymbol();
        else
          out = wxString::Format("%.3f", newVal);
        table->SetValue(wxVariant(out), r, col);
      }
    } else {
      auto capturedRows = BuildRowsFromSelectionOrderUuids(selectedUuids, identityIndex);
      std::sort(capturedRows.begin(), capturedRows.end());
      const auto orderedRows = FixtureTableEditService::BuildOrderedRows(
          capturedRows, BuildRowsFromSelectionOrderUuids(selectionOrderUuids, identityIndex));
      auto range = FixtureTableParser::SplitRangeParts(value);
      wxArrayString parts = range.parts;
      if (parts.size() == 0 || parts.size() > 2) {
        wxMessageBox(_("Invalid numeric value"), _("Error"), wxOK | wxICON_ERROR);
        return;
      }
      if (range.usedSeparator && parts.size() != 2 &&
          !(parts.size() == 1 && range.trailingSeparator)) {
        wxMessageBox(_("Invalid numeric value"), _("Error"), wxOK | wxICON_ERROR);
        return;
      }

      if (intCol) {
        long v1, v2 = 0;
        if (!parts[0].ToLong(&v1)) {
          wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
          return;
        }
        if (col == FixtureTableColumns::ToIndex(
                       FixtureTableColumns::Column::Channel) &&
            (v1 < 1 || v1 > 512)) {
          wxMessageBox(_("Channel out of range (1-512)"), _("Error"),
                       wxOK | wxICON_ERROR);
          return;
        }
        bool interp = false;
        bool sequential = false;
        if (parts.size() == 2) {
          if (!parts[1].ToLong(&v2)) {
            wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
            return;
          }
          if (col == FixtureTableColumns::ToIndex(
                         FixtureTableColumns::Column::Channel) &&
              (v2 < 1 || v2 > 512)) {
            wxMessageBox(_("Channel out of range (1-512)"), _("Error"),
                         wxOK | wxICON_ERROR);
            return;
          }
          interp = selections.size() > 1;
        } else if ((trailingSpace && !range.usedSeparator) ||
                   (range.usedSeparator && range.trailingSeparator)) {
          sequential = selections.size() > 1;
        }

        for (size_t i = 0; i < orderedRows.size(); ++i) {
          long val = v1;
          if (interp)
            val = static_cast<long>(v1 + (double)(v2 - v1) * i /
                                             (orderedRows.size() - 1));
          else if (sequential)
            val = v1 + static_cast<long>(i);

          table->SetValue(wxVariant(val), orderedRows[i], col);
        }
      } else // floating point stored as string
      {
        double v1, v2 = 0.0;
        if (!parts[0].ToDouble(&v1) || !std::isfinite(v1)) {
          wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
          return;
        }
        bool interp = false;
        bool sequential = false;
        if (parts.size() == 2) {
          if (!parts[1].ToDouble(&v2) || !std::isfinite(v2)) {
            wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
            return;
          }
          interp = orderedRows.size() > 1;
        } else if (range.usedSeparator && range.trailingSeparator) {
          sequential = orderedRows.size() > 1;
        }

        for (size_t i = 0; i < orderedRows.size(); ++i) {
          double val = v1;
          if (interp)
            val = std::lerp(v1, v2, static_cast<double>(i) / (orderedRows.size() - 1));
          else if (sequential)
            val = v1 + static_cast<double>(i);

          wxString out;
          if (FixtureTableColumns::IsRotation(*namedColumn))
            out = wxString::Format("%.1f", val) + DegreeSymbol();
          else
            out = wxString::Format("%.3f", val);

          table->SetValue(wxVariant(out), orderedRows[i], col);
        }
      }
    }
  } else {
    if (col ==
            FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Name) &&
        selections.size() > 1) {
      int spacePos = value.find_last_of(' ');
      long baseNum = 0;
      if (spacePos != wxNOT_FOUND && value.Mid(spacePos + 1).ToLong(&baseNum)) {
        wxString prefix = value.Left(spacePos);

        std::vector<int> selectedRows;
        selectedRows.reserve(selections.size());
        for (const auto &it : selections) {
          int r = table->ItemToRow(it);
          if (r != wxNOT_FOUND)
            selectedRows.push_back(r);
        }

        auto orderedRows = FixtureTableEditService::BuildOrderedRows(
            selectedRows,
            BuildRowsFromSelectionOrderUuids(selectionOrderUuids, identityIndex));

        for (size_t i = 0; i < orderedRows.size(); ++i) {
          wxString newName =
              prefix + " " + wxString::Format("%ld", baseNum + (long)i);
          table->SetValue(wxVariant(newName), orderedRows[i], col);
        }
      } else {
        for (const auto &it : selections) {
          int r = table->ItemToRow(it);
          if (r != wxNOT_FOUND)
            table->SetValue(wxVariant(value), r, col);
        }
      }
    } else {
      for (const auto &it : selections) {
        int r = table->ItemToRow(it);
        if (r != wxNOT_FOUND)
          table->SetValue(wxVariant(value), r, col);
      }
    }
  }
  PropagateTypeValues(selections, col);
  const SceneDataUpdateType updateType = UpdateTypeForColumn(col);
  RestoreTableSelection(selectedUuids);
  if (*namedColumn == EditColumn::Name) {
    std::vector<int> selectedRows;
    selectedRows.reserve(selections.size());
    for (const auto &it : selections) {
      int r = table->ItemToRow(it);
      if (r != wxNOT_FOUND)
        selectedRows.push_back(r);
    }
    ConfigManagerSceneAdapter adapter;
    FixtureTableEditService::ApplyNameChanges(adapter, table, rowUuids, selectedRows);
  } else {
    UpdateSceneData(true, updateType, nullptr, col);
  }
  RefreshViewersForFixtureUpdate(updateType);
}

static FixtureTablePanel *s_instance = nullptr;

// Returns the current fixture table panel singleton instance.
FixtureTablePanel *FixtureTablePanel::Instance() { return s_instance; }

// Sets the fixture table panel singleton instance pointer.
void FixtureTablePanel::SetInstance(FixtureTablePanel *panel) {
  s_instance = panel;
}

// Maps a table column index to its corresponding scene update category.
FixtureTablePanel::SceneDataUpdateType
FixtureTablePanel::UpdateTypeForColumn(int column) {
  return UpdateTypeForColumnImpl(column);
}

// Combines two scene update categories into a safe aggregate update.
FixtureTablePanel::SceneDataUpdateType
FixtureTablePanel::CombineUpdateTypes(SceneDataUpdateType lhs,
                                      SceneDataUpdateType rhs) {
  return CombineUpdateTypesImpl(lhs, rhs);
}

// Reports whether an update scope requires full viewer scene rebuild.
bool FixtureTablePanel::RequiresFullViewerSceneUpdate(
    SceneDataUpdateType updateType) {
  switch (updateType) {
  case SceneDataUpdateType::kPatchOnly:
  case SceneDataUpdateType::kTransformOnly:
  case SceneDataUpdateType::kWeightOrPosition:
  case SceneDataUpdateType::kGeneral:
    return true;
  case SceneDataUpdateType::kVisualLabelOnly:
  case SceneDataUpdateType::kAppearanceOnly:
  case SceneDataUpdateType::kCategoryOnly:
  case SceneDataUpdateType::kMetadataOnly:
  case SceneDataUpdateType::kFixtureIdOnly:
    return false;
  }
  return true;
}

// Checks whether the fixture table panel is the active notebook page.
bool FixtureTablePanel::IsActivePage() const {
  auto *nb = dynamic_cast<wxNotebook *>(GetParent());
  return nb && nb->GetCurrentPage() == this;
}

// Clears all current table row selections.
void FixtureTablePanel::ClearSelection() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
  table->UnselectAll();
  selectionOrderUuids.clear();
  UpdateSelectionHighlight();
}

// Returns UUIDs for all currently selected fixture rows.
std::vector<std::string> FixtureTablePanel::GetSelectedUuids() const {
  wxDataViewItemArray selections;
  table->GetSelections(selections);
  std::vector<std::string> uuids;
  uuids.reserve(selections.size());
  for (const auto &it : selections) {
    const std::string uuid = UuidForItem(it);
    if (!uuid.empty())
      uuids.push_back(uuid);
  }
  return uuids;
}

// Selects rows matching the provided fixture UUID list.
void FixtureTablePanel::SelectByUuid(const std::vector<std::string> &uuids,
                                     bool notifySelectionChanged) {

  std::unique_ptr<wxEventBlocker> selectionBlocker;
  if (!notifySelectionChanged)
    selectionBlocker = std::make_unique<wxEventBlocker>(
        table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  table->UnselectAll();
  selectionOrderUuids.clear();
  std::vector<bool> selectedRows(table->GetItemCount(), false);
  for (const auto &u : uuids) {
    if (const auto modelRow = identityIndex.ModelRowForUuid(u)) {
      const int row = static_cast<int>(*modelRow);
      table->SelectRow(row);
      selectionOrderUuids.push_back(u);
      if (row >= 0 && static_cast<size_t>(row) < selectedRows.size())
        selectedRows[row] = true;
    }
  }
  store->SetSelectedRows(selectedRows);
}

// Deletes selected fixtures from the scene and refreshes related panels.
void FixtureTablePanel::DeleteSelected(bool pushUndoState) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();

  wxDataViewItemArray selections;
  table->GetSelections(selections);
  if (selections.empty())
    return;

  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();



  std::vector<int> rows;
  rows.reserve(selections.size());
  for (const auto &it : selections) {
    int r = table->ItemToRow(it);
    if (r != wxNOT_FOUND)
      rows.push_back(r);
  }
  std::sort(rows.begin(), rows.end(), std::greater<int>());
  rows.erase(std::unique(rows.begin(), rows.end()), rows.end());

  auto &scene = guiConfigServices->LegacyConfigManager().GetScene();
  std::vector<scene_grouping::SceneTransformTarget> removalTargets;
  for (int r : rows) {
    if (r >= 0 && static_cast<size_t>(r) < rowUuids.size())
      removalTargets.push_back({MvrNodeType::Fixture, rowUuids[r]});
  }
  if (removalTargets.empty() || !gui::organization::CheckRemovalEditable(*this, cfg, removalTargets))
    return;
  if (pushUndoState)
    cfg.PushUndoState("delete fixture");
  cfg.SetSelectedFixtures({});
  scene_node_operations::RemoveNodes(scene, removalTargets);
  {
    wxEventBlocker selectionBlocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
    identityIndex.ClearModelRows();
    for (int r : rows) {
      if ((size_t)r < rowUuids.size()) {
        wxDataViewItem rowItem = table->RowToItem(static_cast<unsigned int>(r));
        const wxUIntPtr rowKey = gui::StableItemKey(*table, rowItem);
        rowUuids.erase(rowUuids.begin() + r);
        if ((size_t)r < gdtfPaths.size())
          gdtfPaths.erase(gdtfPaths.begin() + r);
        identityIndex.RemoveKey(rowKey);
        store->DeleteItem(r);
      }
    }
    RebuildRowCachesFromRowKeys();
  }

  RunValidationHighlights(SceneDataUpdateType::kGeneral);

  std::vector<std::string> mergedSelection;
  const auto appendSelection = [&](const std::vector<std::string> &source) {
    mergedSelection.insert(mergedSelection.end(), source.begin(), source.end());
  };
  appendSelection(cfg.GetSelectedFixtures());
  appendSelection(cfg.GetSelectedTrusses());
  appendSelection(cfg.GetSelectedSupports());
  appendSelection(cfg.GetSelectedSceneObjects());

  if (Viewer3DPanel::Instance()) {
    Viewer3DPanel::Instance()->SetSelectedFixtures(mergedSelection);
    Viewer3DPanel::Instance()->UpdateScene();
    Viewer3DPanel::Instance()->Refresh();
  }
  if (Viewer2DPanel::Instance()) {
    Viewer2DPanel::Instance()->SetSelectedUuids(mergedSelection);
    Viewer2DPanel::Instance()->UpdateScene();
  }

  if (SummaryPanel::Instance())
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);

  if (RiggingPanel::Instance())
    RiggingPanel::Instance()->RefreshData();

  selectionOrderUuids.clear();
  RestoreTableSelection({});
}

// Commits inline cell edits and propagates resulting scene updates.
void FixtureTablePanel::OnItemActivated(wxDataViewEvent &event) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContextActionStarted();
  wxDataViewItem item = event.GetItem();
  if (!item.IsOk()) {
    event.Skip();
    return;
  }

  // On macOS, opening a modal editor from a double-click can happen while a
  // drag-selection capture is still active. Releasing capture before opening
  // the dialog avoids a later destruction-time assert/crash.
  if (dragSelecting) {
    dragSelecting = false;
  }

  int r = table->ItemToRow(item);
  if (r == wxNOT_FOUND)
    return;

  if (event.GetEventType() == wxEVT_DATAVIEW_ITEM_CONTEXT_MENU) {
    const auto uuid = UuidForItem(item);
    const auto generation = identityIndex.Generation();
    if (uuid.empty()) return;
    if (!table->IsSelected(item)) SelectByUuid({uuid}, false);
    SyncSelectionFromTable();
    auto &config = guiConfigServices->LegacyConfigManager();
    const auto selection = config.GetSelectedFixtures();
    wxMenu menu;
    const auto edit = menu.Append(wxID_ANY, _("Edit Fixture..."))->GetId();
    int share = wxID_NONE;
    if (gui::CanEditFixtureSelection(config, selection)) {
      menu.Append(ID_Edit_ReplaceFixtures, _("Replace fixtures..."));
      share = menu.Append(wxID_ANY, _("Find replacement in GDTF Share..."))->GetId();
    }
    if (gui::CanEditFixtureLabels(config, selection))
      menu.Append(wxID_ANY, _("Edit Fixture Labels..."));
    const int action = GetPopupMenuSelectionFromUser(menu);
    if (action == wxID_NONE || generation != identityIndex.Generation() ||
        UuidForItem(item) != uuid) return;
    if (action == share) {
      if (auto *main = MainWindow::Instance()) main->FindFixtureProfiles(selection);
      return;
    }
    if (action == ID_Edit_ReplaceFixtures) {
      if (auto *main = MainWindow::Instance(); main && selection == config.GetSelectedFixtures() &&
          gui::CanEditFixtureSelection(config, selection)) {
        wxCommandEvent replace(wxEVT_MENU, action);
        main->GetEventHandler()->ProcessEvent(replace);
      }
      return;
    }
    if (action != edit) {
      if (selection == config.GetSelectedFixtures() && gui::CanEditFixtureLabels(config, selection))
        EditPanelFixtureLabels(this, nullptr, 0);
      return;
    }
    r = table->ItemToRow(item);
    if (r == wxNOT_FOUND) return;
  }

  struct Viewer3DModalGuard {
    explicit Viewer3DModalGuard(Viewer3DPanel *panel) : panel(panel) {
      if (panel)
        panel->SetModalDialogActive(true);
    }
    ~Viewer3DModalGuard() {
      if (panel)
        panel->SetModalDialogActive(false);
    }
    Viewer3DPanel *panel = nullptr;
  } viewer3DModalGuard(Viewer3DPanel::Instance());

  FixtureEditDialog dlg(this, r);
  dlg.ShowModal();
}

// Captures mouse focus for drag-style interactions inside the table.
void FixtureTablePanel::OnLeftDown(wxMouseEvent &evt) { evt.Skip(); }

// Releases mouse capture after table drag-style interactions finish.
void FixtureTablePanel::OnLeftUp(wxMouseEvent &evt) { evt.Skip(); }

// Resets capture state when the system forces mouse capture loss.
void FixtureTablePanel::OnCaptureLost(wxMouseCaptureLostEvent &WXUNUSED(evt)) {
  dragSelecting = false;
  startRow = wxNOT_FOUND;
}

// Shows contextual tooltip text for validation-marked table cells.
void FixtureTablePanel::UpdateHoverTooltip(const wxPoint &position) {
  wxDataViewItem item;
  wxDataViewColumn *column = nullptr;
  table->HitTest(position, item, column);

  wxString tooltip;
  if (item.IsOk() && column) {
    int row = table->ItemToRow(item);
    int modelColumn = ColumnUtils::ModelIndex(*table, column);
    if (modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Class) ||
        modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Group)) {
      tooltip = gui::organization::ReferenceDetails(guiConfigServices->LegacyConfigManager().GetScene(),
          {perastage::scene_identity::ObjectKind::Fixture, UuidForItem(item)},
          modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Class) ? "class.reference" : "group.reference");
    } else if (IsRedCell(store, row, modelColumn)) {
      if (modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category) && row >= 0 &&
          static_cast<size_t>(row) < rowUuids.size()) {
        const auto &fixtures =
            guiConfigServices->LegacyConfigManager().GetScene().fixtures;
        auto it = fixtures.find(rowUuids[static_cast<size_t>(row)]);
        if (it != fixtures.end())
          tooltip = BuildCategoryFallbackTooltip(it->second);
      } else {
        if ((modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe) ||
             modelColumn == FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel)) && row >= 0 &&
            static_cast<size_t>(row) < rowUuids.size()) {
          const auto found = patchWarnings.find(rowUuids[row]);
          if (found != patchWarnings.end()) tooltip = found->second;
        } else tooltip = BuildFixtureTooltipForColumn(modelColumn);
      }
    }
  }

  if (tooltip == activeHoverTooltip)
    return;

  SetTableAndChildTooltips(table, tooltip);
  activeHoverTooltip = tooltip;
}

// Syncs cross-panel selection state when table selection changes.
void FixtureTablePanel::OnSelectionChanged(wxDataViewEvent &evt) {
  if (deferredSelectionGuard && deferredSelectionGuard->HandleSelectionChanged())
    return;

  SyncSelectionFromTable();
  evt.Skip();
}

// Synchronizes selected table rows with the shared scene selection state.
void FixtureTablePanel::SyncSelectionFromTable() {

  const selection::Origin origin = selection::CurrentOrigin();
  if (origin == selection::Origin::Viewer2D ||
      origin == selection::Origin::Viewer3D) {
    UpdateSelectionHighlight();
      return;
  }

  wxDataViewItemArray selections;
  table->GetSelections(selections);
  std::vector<std::string> currentUuids;
  currentUuids.reserve(selections.size());
  for (const auto &item : selections) {
    if (auto uuid = UuidForItem(item); !uuid.empty())
      currentUuids.push_back(std::move(uuid));
  }

  // Preserve the user's chronology for items that are still selected.
  std::unordered_set<std::string> unrecorded(currentUuids.begin(), currentUuids.end());
  std::vector<std::string> orderedUuids;
  orderedUuids.reserve(currentUuids.size());
  for (const auto &uuid : selectionOrderUuids)
    if (unrecorded.erase(uuid))
      orderedUuids.push_back(uuid);
  for (const auto &uuid : currentUuids)
    if (unrecorded.erase(uuid))
      orderedUuids.push_back(uuid);
  selectionOrderUuids = orderedUuids;
  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
  if (orderedUuids != cfg.GetSelectedFixtures()) {
    cfg.PushUndoState("fixture selection");
    cfg.SetSelectedFixtures(orderedUuids);
  }
  std::vector<std::string> mergedSelection;
  const auto appendSelection = [&](const std::vector<std::string> &source) {
    mergedSelection.insert(mergedSelection.end(), source.begin(), source.end());
  };
  appendSelection(cfg.GetSelectedFixtures());
  appendSelection(cfg.GetSelectedTrusses());
  appendSelection(cfg.GetSelectedSupports());
  appendSelection(cfg.GetSelectedSceneObjects());
  selection::ScopedOrigin selectionOrigin(selection::Origin::Table);
  if (Viewer3DPanel::Instance())
    Viewer3DPanel::Instance()->SetSelectedFixtures(mergedSelection);
  if (Viewer2DPanel::Instance())
    Viewer2DPanel::Instance()->SetSelectedUuids(mergedSelection);
  UpdateSelectionHighlight();

}

// Reapplies row highlight styling based on current selection state.
void FixtureTablePanel::UpdateSelectionHighlight() {
  size_t rowCount = table->GetItemCount();
  std::vector<bool> selectedRows(rowCount, false);
  wxDataViewItemArray selections;
  table->GetSelections(selections);
  for (const auto &it : selections) {
    int r = table->ItemToRow(it);
    if (r != wxNOT_FOUND && static_cast<size_t>(r) < rowCount)
      selectedRows[r] = true;
  }
  store->SetSelectedRows(selectedRows);
}

// Normalizes edited position values and tracks whether any row changed.
void FixtureTablePanel::UpdatePositionValues(
    const std::vector<std::string> &uuids) {
  if (!table)
    return;

  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
  auto &scene = cfg.GetScene();
  wxWindowUpdateLocker locker(table);

  for (const auto &uuid : uuids) {
    auto it = scene.fixtures.find(uuid);
    if (it == scene.fixtures.end())
      continue;

    auto posArr = it->second.GetPosition();
    wxString posX = wxString::Format("%.3f", posArr[0] / 1000.0f);
    wxString posY = wxString::Format("%.3f", posArr[1] / 1000.0f);
    wxString posZ = wxString::Format("%.3f", posArr[2] / 1000.0f);

    const auto modelRow = identityIndex.ModelRowForUuid(uuid);
    if (!modelRow) continue;
    const int row = static_cast<int>(*modelRow);
    table->SetValue(
        wxVariant(posX), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionX));
    table->SetValue(
        wxVariant(posY), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionY));
    table->SetValue(
        wxVariant(posZ), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionZ));
  }
}

// Writes normalized position values back into selected table rows.
void FixtureTablePanel::ApplyPositionValueUpdates(
    const std::vector<PositionValueUpdate> &updates) {
  if (!table)
    return;

  wxWindowUpdateLocker locker(table);
  for (const auto &update : updates) {
    const auto modelRow = identityIndex.ModelRowForUuid(update.uuid);
    if (!modelRow) continue;
    const int row = static_cast<int>(*modelRow);
    table->SetValue(
        wxVariant(wxString::FromUTF8(update.posX)), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionX));
    table->SetValue(
        wxVariant(wxString::FromUTF8(update.posY)), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionY));
    table->SetValue(
        wxVariant(wxString::FromUTF8(update.posZ)), row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::PositionZ));
  }
}

// Copies a source row value into the same column for all selected rows.
void FixtureTablePanel::PropagateTypeValues(
    const wxDataViewItemArray &selections, int col) {
  if (!table)
    return;
  wxWindowUpdateLocker locker(table);
  FixtureTableEditService::PropagateTypeValues(table, selections, col);
}

// Persists edited table values back into scene fixtures and refreshes
// dependents.
void FixtureTablePanel::UpdateSceneData(
    bool logChanges, SceneDataUpdateType updateType,
    const std::vector<unsigned int> *targetRows, int editedColumn) {
  wxRecursionGuard guard(writingTableEdits);
  if (guard.IsInside()) return;
  const auto generation = identityIndex.Generation();
  DataViewEditCommit::CommitPendingEdit(table);
  if (identityIndex.Generation() != generation) return;

  ConfigManagerSceneAdapter adapter;
  perastage::organization::PositionKeys changedWeightPositions;

  switch (updateType) {
  case SceneDataUpdateType::kPatchOnly:
    FixtureTableEditService::UpdatePatchForRows(adapter, table, rowUuids,
                                                logChanges);
    break;
  case SceneDataUpdateType::kAppearanceOnly:
    FixtureTableEditService::UpdateAppearanceForRows(adapter, table, rowUuids,
                                                     logChanges);
    break;
  case SceneDataUpdateType::kCategoryOnly:
    if (targetRows) {
      FixtureTableEditService::UpdateCategoryForRows(
          adapter, table, rowUuids, *targetRows, &manualCategoryUuidsPending,
          logChanges);
    } else {
      FixtureTableEditService::UpdateCategoryForRows(
          adapter, table, rowUuids, &manualCategoryUuidsPending, logChanges);
    }
    break;
  default:
    FixtureTableEditService::UpdateFullRowData(
        adapter, table, rowUuids, gdtfPaths, &manualCategoryUuidsPending,
        &changedWeightPositions, logChanges, editedColumn);
    break;
  }
  manualCategoryUuidsPending.clear();

  HoistLoadRecalculationPrompt::PromptAndApply(
      guiConfigServices->LegacyConfigManager(), this, changedWeightPositions);

  if (updateType != SceneDataUpdateType::kVisualLabelOnly &&
      updateType != SceneDataUpdateType::kCategoryOnly)
    RunValidationHighlights(updateType);

  if (RequiresRiggingRefresh(updateType) && RiggingPanel::Instance())
    RiggingPanel::Instance()->RefreshData();

  if (SummaryPanel::Instance() &&
      ShouldRefreshFixtureSummary(updateType))
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
}

// Applies a GDTF mode selection and fills dependent fixture attributes.
void FixtureTablePanel::ApplyModeForGdtf(const wxString &path,
                                         const wxString &preferredMode) {
  if (path.empty())
    return;

  std::vector<std::string> modes = GetGdtfModes(std::string(path.ToUTF8()));
  if (modes.empty())
    return;

  auto toLower = [](const std::string &s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return out;
  };

  for (size_t i = 0; i < gdtfPaths.size() && i < (size_t)table->GetItemCount();
       ++i) {
    if (gdtfPaths[i] != path)
      continue;

    wxVariant v;
    table->GetValue(
        v, i, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Mode));
    wxString currWx = v.GetString();
    std::string curr = std::string(currWx.ToUTF8());

    std::string chosen;
    if (!preferredMode.empty()) {
      std::string pref = std::string(preferredMode.ToUTF8());
      if (std::find(modes.begin(), modes.end(), pref) != modes.end())
        chosen = pref;
    }

    if (chosen.empty()) {
      chosen = curr;
      bool found = std::find(modes.begin(), modes.end(), curr) != modes.end();
      if (!found) {
        for (const std::string &m : modes) {
          std::string low = toLower(m);
          if (low == "default" || low == "standard") {
            chosen = m;
            found = true;
            break;
          }
        }
        if (!found)
          chosen = modes.front();
      }
    }

    if (chosen != curr)
      table->SetValue(
          wxVariant(wxString::FromUTF8(chosen)), i,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Mode));

    int chCount = GetGdtfModeChannelCount(std::string(path.ToUTF8()), chosen);
    wxString chStr =
        chCount >= 0 ? wxString::Format("%d", chCount) : wxString();
    table->SetValue(wxVariant(chStr), i,
                    FixtureTableColumns::ToIndex(
                        FixtureTableColumns::Column::ChannelCount));
  }
}

// Highlights rows that share duplicate fixture IDs.
void FixtureTablePanel::HighlightDuplicateFixtureIds() {
  // Clear existing text colour highlights
  for (unsigned i = 0; i < table->GetItemCount(); ++i) {
    store->ClearRowTextColour(i);
    store->ClearCellTextColour(
        i, FixtureTableColumns::ToIndex(
               FixtureTableColumns::Column::FixtureId)); // Fixture ID column
  }

  std::unordered_map<long, std::vector<unsigned>> idRows;
  for (unsigned i = 0; i < table->GetItemCount(); ++i) {
    wxVariant v;
    table->GetValue(
        v, i,
        FixtureTableColumns::ToIndex(
            FixtureTableColumns::Column::FixtureId)); // Fixture ID column
    long id = v.GetLong();
    idRows[id].push_back(i);
  }

  for (const auto &it : idRows) {
    if (it.second.size() > 1) {
      for (unsigned r : it.second)
        store->SetCellTextColour(r, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::FixtureId), *wxRED);
    }
  }
}

// Runs validation highlight passes that correspond to the update scope.
void FixtureTablePanel::RunValidationHighlights(
    SceneDataUpdateType updateType) {
  switch (updateType) {
  case SceneDataUpdateType::kPatchOnly:
    HighlightPatchConflicts();
    break;
  case SceneDataUpdateType::kCategoryOnly:
    HighlightAutoFallbackCategories();
    break;
  case SceneDataUpdateType::kFixtureIdOnly:
    HighlightDuplicateFixtureIds();
    break;
  case SceneDataUpdateType::kVisualLabelOnly:
    return;
  case SceneDataUpdateType::kAppearanceOnly:
  case SceneDataUpdateType::kTransformOnly:
  case SceneDataUpdateType::kWeightOrPosition:
  case SceneDataUpdateType::kMetadataOnly:
  case SceneDataUpdateType::kGeneral:
    HighlightDuplicateFixtureIds();
    HighlightPatchConflicts();
    HighlightAutoFallbackCategories();
    break;
  }

  table->Refresh();
}

// Highlights fixtures whose categories come from automatic fallback.
void FixtureTablePanel::HighlightAutoFallbackCategories() {
  auto &fixtures = guiConfigServices->LegacyConfigManager().GetScene().fixtures;
  for (unsigned i = 0; i < table->GetItemCount(); ++i) {
    store->ClearCellTextColour(
        i, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category));

    if (i >= rowUuids.size())
      continue;
    auto it = fixtures.find(rowUuids[i]);
    if (it == fixtures.end())
      continue;

    const Fixture &fixture = it->second;
    if (fixture.categorySource == GdtfFixtureCategory::kAutoFallbackSource) {
      store->SetCellTextColour(i, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category), *wxRED);
    }
  }
}

// Restores selection by UUID while retaining fixture selection chronology.
void FixtureTablePanel::RestoreTableSelection(
    const std::vector<std::string> &selectedUuids) {
  selectionOrderUuids = identityIndex.PruneExistingUuids(selectedUuids);
  gui::RestoreTableSelection(*table, identityIndex, selectionOrderUuids);
  UpdateSelectionHighlight();
}

// Rebuilds internal row-to-UUID caches from current row keys.
void FixtureTablePanel::RebuildRowCachesFromRowKeys() {
  if (!table || !store)
    return;

  const unsigned int count = table->GetItemCount();
  rowUuids.assign(count, std::string());
  gdtfPaths.assign(count, wxString());
  for (unsigned int row = 0; row < count; ++row) {
    wxDataViewItem item = table->RowToItem(row);
    const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
    rowUuids[row] = identityIndex.UuidForKey(rowKey);
    identityIndex.SetModelRow(rowKey, row);
    if (const auto *metadata = identityIndex.MetadataForKey(rowKey))
      gdtfPaths[row] = wxString::FromUTF8(metadata->modelPath);
  }
}

// Resolves a fixture UUID from a data-view item selection handle.
std::string FixtureTablePanel::UuidForItem(const wxDataViewItem &item) const {
  if (!store || !item.IsOk())
    return {};
  const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
  return identityIndex.UuidForKey(rowKey);
}

// Updates stored GDTF path text and display label for a table row.
void FixtureTablePanel::SetGdtfPathForRow(unsigned int row,
                                          const wxString &path) {
  if (!table || !store)
    return;
  if (row >= table->GetItemCount())
    return;

  if (row >= gdtfPaths.size())
    gdtfPaths.resize(table->GetItemCount());
  gdtfPaths[row] = path;

  wxDataViewItem item = table->RowToItem(row);
  const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
  identityIndex.SetMetadata(rowKey, {std::string(path.ToUTF8()), {}});
}

// Rebuilds row caches after user-driven column sorting changes row order.
void FixtureTablePanel::OnColumnSorted(wxDataViewEvent &event) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();

  const std::vector<std::string> selectedUuids =
      guiConfigServices->LegacyConfigManager().GetSelectedFixtures();

  RestoreTableSelection(selectedUuids);
  event.Skip();
}
