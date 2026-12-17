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
#include "layer_identity.h"
#include "trusstablepanel.h"
#include "dataview_deferred_selection_guard.h"
#include "dataview_sort_profiles.h"
#include "table_presentation_controls.h"
#include "scene_table_properties.h"
#include "localized_unit_labels.h"
#include "columnutils.h"
#include "dataview_item_identity.h"
#include "colorfulrenderers.h"
#include "configmanager.h"
#include "selection_origin_token.h"
#include "scene_view_refresh.h"
#include "guiconfigservices.h"
#include "hang_position_dialog.h"
#include "consolepanel.h"
#include "hoist_load_recalculation_prompt.h"
#include "layerpanel.h"
#include "table_transform_edit.h"
#include "scene_grouping.h"
#include "scene_navigator_actions.h"
#include "scene_node_operations.h"
#include "projectutils.h"
#include "riggingpanel.h"
#include "stringutils.h"
#include "summarypanel.h"
#include "table_column_indices.h"
#include "dataview_edit_commit.h"
#include "trussdictionary.h"
#include "trusseditdialog.h"
#include "trussloader.h"
#include "trusstable/truss_table_edit_service.h"
#include "units/unit_label_utils.h"
#include "units/units.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <wx/aui/aui.h>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <memory>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <wx/notebook.h>
#include <wx/choicdlg.h>
#include <wx/wupdlock.h> // freeze/thaw UI during batch edits
#include <wx/version.h>
static TrussTablePanel* s_instance = nullptr;
namespace fs = std::filesystem;

namespace {

using TrussColumn = TrussTableColumns::Column;

// Converts a truss column to its stable model index.
constexpr int ColumnIndex(TrussColumn column) {
    return TableColumnIndices::ToIndex(column);
}

// Checks whether a truss column stores shared truss type dimensions.
bool IsSharedTrussTypeDimensionColumn(TrussColumn column) {
    return column == TrussColumn::Length || column == TrussColumn::Width ||
           column == TrussColumn::Height || column == TrussColumn::Weight;
}

// Builds the table key used to match visible truss type rows.
std::string BuildVisibleTrussTypeKey(wxDataViewListCtrl *table, int row) {
    if (!table || row == wxNOT_FOUND)
        return {};

    wxVariant name;
    wxVariant manufacturer;
    wxVariant model;
    table->GetValue(name, row, ColumnIndex(TrussColumn::Name));
    table->GetValue(manufacturer, row, ColumnIndex(TrussColumn::Manufacturer));
    table->GetValue(model, row, ColumnIndex(TrussColumn::Model));
    return std::string(name.GetString().ToUTF8()) + "" +
           std::string(manufacturer.GetString().ToUTF8()) + "" +
           std::string(model.GetString().ToUTF8());
}

// Propagates edited truss type dimensions in the table before scene syncing.
void PropagateSharedTrussTypeDimensionValues(wxDataViewListCtrl *table,
                                             const wxDataViewItemArray &selections,
                                             TrussColumn column) {
    if (!table || !IsSharedTrussTypeDimensionColumn(column))
        return;

    const int col = ColumnIndex(column);
    std::unordered_map<std::string, wxVariant> valuesByType;
    for (const auto &item : selections) {
        const int row = table->ItemToRow(item);
        if (row == wxNOT_FOUND)
            continue;
        wxVariant value;
        table->GetValue(value, row, col);
        valuesByType[BuildVisibleTrussTypeKey(table, row)] = value;
    }

    const unsigned int rowCount = table->GetItemCount();
    for (unsigned int row = 0; row < rowCount; ++row) {
        auto it = valuesByType.find(BuildVisibleTrussTypeKey(table, row));
        if (it == valuesByType.end())
            continue;
        wxVariant current;
        table->GetValue(current, row, col);
        if (current.GetString() == it->second.GetString())
            continue;
        table->SetValue(it->second, row, col);
    }
}

const wxString &DegreeSymbol() {
  static const wxString kDegreeSymbol = wxString::FromUTF8("\xC2\xB0");
  return kDegreeSymbol;
}

Units::DistanceUnitSystem ResolveDistanceUnitSystem() {
    auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  return Units::ParseDistanceUnitSystem(
      cfg.GetValue("ui_distance_unit_system"));
}

Units::WeightUnitSystem ResolveWeightUnitSystem() {
    auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
    return Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system"));
}

struct RangeParts {
    wxArrayString parts;
    bool usedSeparator = false;
    bool trailingSeparator = false;
};

void AppendTrussUpdateLog(
    const std::vector<std::pair<std::string, std::string>> &updates,
    bool logChanges) {
    if (!logChanges)
        return;

    ConsolePanel* console = ConsolePanel::Instance();
    if (!console || updates.empty())
        return;

    if (updates.size() == 1)
    {
        const auto& [name, uuid] = updates.front();
        console->AppendMessage("Updated truss " + wxString::FromUTF8(name) +
                               " (UUID " + wxString::FromUTF8(uuid) + ")");
        return;
    }

    console->AppendMessage(wxString::Format("Updated %zu trusses", updates.size()));
}

bool IsNumChar(char c)
{
    return std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == '-' ||
           c == '+';
}

RangeParts SplitRangeParts(const wxString& value)
{
    std::string lower = value.Lower().ToStdString();
    std::string normalized;
    normalized.reserve(lower.size() + 4);
    bool usedSeparator = false;
    bool trailingSeparator = false;
    for (size_t i = 0; i < lower.size();)
    {
        if (lower.compare(i, 4, "thru") == 0)
        {
            normalized.push_back(' ');
            usedSeparator = true;
            trailingSeparator = true;
            i += 4;
            continue;
        }
        if (lower[i] == 't')
        {
            char prev = (i > 0) ? lower[i - 1] : '\0';
            char next = (i + 1 < lower.size()) ? lower[i + 1] : '\0';
            bool standalone =
                (i == 0 || std::isspace(static_cast<unsigned char>(prev))) &&
                (i + 1 >= lower.size() ||
                 std::isspace(static_cast<unsigned char>(next)));
            if (standalone || IsNumChar(prev) || IsNumChar(next))
            {
                normalized.push_back(' ');
                usedSeparator = true;
                trailingSeparator = true;
                i += 1;
                continue;
            }
        }
        normalized.push_back(lower[i]);
        if (!std::isspace(static_cast<unsigned char>(lower[i])))
            trailingSeparator = false;
        i += 1;
    }
    wxArrayString rawParts = wxSplit(wxString(normalized), ' ');
    wxArrayString parts;
    for (const auto& part : rawParts)
        if (!part.IsEmpty())
            parts.push_back(part);
    return {parts, usedSeparator, trailingSeparator};
}
} // namespace

// Initializes the truss table controls and optionally populates scene rows.
TrussTablePanel::TrussTablePanel(
    wxWindow* parent, IGuiConfigServices* services,
    gui::InitialPopulationPolicy populationPolicy)
    : wxPanel(parent, wxID_ANY), guiConfigServices(services ? services : &GetDefaultGuiConfigServices())
{
    store = new ColorfulDataViewListStore();
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    table = new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition,
                                   wxDefaultSize, wxDV_MULTIPLE | wxDV_ROW_LINES);
  table->AssociateModel(store);
  store->DecRef();

  table->SetAlternateRowColour(wxColour(40, 40, 40));
  const wxColour selectionBackground(0, 255, 255);
  const wxColour selectionForeground(0, 0, 0);
  store->SetSelectionColours(selectionBackground, selectionForeground);
  table->Bind(wxEVT_LEFT_DOWN, &TrussTablePanel::OnLeftDown, this);
    table->Bind(wxEVT_LEFT_UP, &TrussTablePanel::OnLeftUp, this);
    table->Bind(wxEVT_MOTION, &TrussTablePanel::OnMouseMove, this);
    table->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED,
                &TrussTablePanel::OnSelectionChanged, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED,
              &TrussTablePanel::OnContextMenu, this);

  table->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU,
              &TrussTablePanel::OnItemActivated, this);
  table->Bind(wxEVT_DATAVIEW_COLUMN_SORTED, &TrussTablePanel::OnColumnSorted,
              this);

    Bind(wxEVT_MOUSE_CAPTURE_LOST, &TrussTablePanel::OnCaptureLost, this);

    deferredSelectionGuard = std::make_unique<gui::DataViewDeferredSelectionGuard>(
            this, table,
            [this](const wxDataViewItem &item) { return UuidForItem(item); },
            [this](const std::string &uuid) { return ItemForUuid(uuid); },
            [this]() { SyncSelectionFromTable(); },
            [this]() { UpdateSelectionHighlight(); });

    InitializeTable();
    gui::scene_tables::AddTablePresentationControls(*sizer, *table,
        perastage::tables::Id::Trusses, guiConfigServices->Preferences(), [this] {
          deferredSelectionGuard->Cancel();
          dragSelecting = false;
          mouseCapture.Release("row-selection");
        });
    if (populationPolicy == gui::InitialPopulationPolicy::Immediate)
        ReloadData();

    sizer->Add(table, 1, wxEXPAND | wxALL, 5);
    SetSizer(sizer);
}

// Releases table resources and detaches the truss pane from AUI layout management.
TrussTablePanel::~TrussTablePanel()
{
    if (mouseCapture.IsOwned())
        mouseCapture.Release("destructor");
    if (wxAuiManager *manager = wxAuiManager::GetManager(this))
        manager->DetachPane(this);
    store = nullptr;
}

void TrussTablePanel::InitializeTable() {
  const auto distanceUnit = ResolveDistanceUnitSystem();
  const auto weightUnit = ResolveWeightUnitSystem();
  columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Trusses, distanceUnit, weightUnit);
  gui::scene_tables::AppendColumns(*table, perastage::tables::Id::Trusses, columnLabels, true);
  DataViewSortProfiles::ConfigureTruss(*store);
}

// Refreshes truss table rows from the current project data.
void TrussTablePanel::ReloadData() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
    ConfigManager& cfg = guiConfigServices->LegacyConfigManager();
    const std::vector<std::string> selectedTrusses = cfg.GetSelectedTrusses();
    const auto distanceUnit = ResolveDistanceUnitSystem();
    const auto weightUnit = ResolveWeightUnitSystem();
    columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Trusses, distanceUnit, weightUnit);
  ColumnUtils::SetModelTitles(*table, columnLabels);

    auto selectionBlocker = std::make_unique<wxEventBlocker>(
        table, wxEVT_DATAVIEW_SELECTION_CHANGED);
    identityIndex.Clear();

    store->DeleteAllItems();
    rowUuids.clear();
    modelPaths.clear();
    symbolPaths.clear();

    const perastage::organization::PositionIndex positions(cfg.GetScene());
    const auto& trusses = cfg.GetScene().trusses;

    std::vector<std::pair<std::string, const Truss*>> sorted;
    sorted.reserve(trusses.size());
    for (const auto& [uuid, truss] : trusses)
        sorted.emplace_back(uuid, &truss);

    std::sort(sorted.begin(), sorted.end(), [](const auto &A, const auto &B) {
      const Truss *a = A.second;
      const Truss *b = B.second;
      if (a->layer != b->layer)
        return StringUtils::NaturalLess(a->layer, b->layer);
      if (a->positionName != b->positionName)
        return StringUtils::NaturalLess(a->positionName, b->positionName);
      return StringUtils::NaturalLess(a->name, b->name);
    });

    for (const auto& pair : sorted)
    {
        const std::string& uuid = pair.first;
        const Truss& truss = *pair.second;
        wxVector<wxVariant> row;

        const auto cells = gui::scene_tables::FormatCommonCells(
            perastage::query::ProjectRow(truss), distanceUnit);
        const wxString &name = cells.name;
        wxString layer = truss.layerUuid == layerdomain::DefaultLayerUuid() ? wxString()
                                                            : wxString::FromUTF8(truss.layer);
        std::string displayPath;
        std::string symbolFullPath;
        const std::string &base = cfg.GetScene().basePath;
        const std::string modelReference =
            !truss.gdtfSpec.empty() ? truss.gdtfSpec : truss.modelFile;
        if (!modelReference.empty()) {
            fs::path p = base.empty() ? fs::path(modelReference)
                                     : fs::path(base) / modelReference;
            displayPath = p.string();
        } else if (!truss.symbolFile.empty()) {
            fs::path p = base.empty() ? fs::path(truss.symbolFile)
                                     : fs::path(base) / truss.symbolFile;
            displayPath = p.string();
        }
        if (!truss.symbolFile.empty()) {
            fs::path p = base.empty() ? fs::path(truss.symbolFile)
                                     : fs::path(base) / truss.symbolFile;
            symbolFullPath = p.string();
        }
        wxString modelFull = wxString::FromUTF8(displayPath);
        modelPaths.push_back(modelFull);
        symbolPaths.push_back(wxString::FromUTF8(symbolFullPath));
        wxString model = wxFileName(modelFull).GetFullName();

        const auto &[posX, posY, posZ] = cells.position;

        auto euler = MatrixUtils::MatrixToEuler(truss.transform);
        wxString roll = gui::FormatTableAngle(euler[2]) + DegreeSymbol();
        wxString pitch = gui::FormatTableAngle(euler[1]) + DegreeSymbol();
        wxString yaw = gui::FormatTableAngle(euler[0]) + DegreeSymbol();

        row.push_back(name);
        row.push_back(layer);
        row.push_back(model);
        const auto positionKey = positions.For(truss);
        const wxString posName = positionKey.state == perastage::organization::PositionState::Unassigned
            ? wxString{} : gui::organization::PositionLabel(positions, positionKey);
        row.push_back(posName);
        row.push_back(posX);
        row.push_back(posY);
        row.push_back(posZ);
        row.push_back(roll);
        row.push_back(pitch);
        row.push_back(yaw);
        wxString manuf = wxString::FromUTF8(truss.manufacturer);
        wxString modelName = wxString::FromUTF8(truss.model);
        wxString len = wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
            truss.lengthMm, distanceUnit, Units::ValueFormatContext::Table));
    wxString wid =
        truss.widthMm > 0.0f
                           ? wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
                                 truss.widthMm, distanceUnit,
                                 Units::ValueFormatContext::Table))
                           : wxString();
    wxString hei =
        truss.heightMm > 0.0f
                            ? wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
                                  truss.heightMm, distanceUnit,
                                  Units::ValueFormatContext::Table))
                            : wxString();
        wxString weight = wxString::FromUTF8(Units::FormatWeightFromKilograms(
            truss.weightKg, weightUnit, Units::ValueFormatContext::Table));
        wxString load;
        if (truss.hasManualLoadOverride) {
            load = wxString::FromUTF8(Units::FormatWeightFromKilograms(
                truss.manualLoadKg, weightUnit, Units::ValueFormatContext::Table));
        }
        row.push_back(manuf);
        row.push_back(modelName);
        row.push_back(len);
        row.push_back(wid);
        row.push_back(hei);
        row.push_back(weight);
        row.push_back(load);

        row.push_back(gui::organization::ReferenceLabel(cfg.GetScene(),
            {perastage::organization::OrganizationKind::Class, truss.classing}));
        row.push_back(gui::organization::ReferenceLabel(cfg.GetScene(),
            {perastage::organization::OrganizationKind::Group, truss.parentGroupUuid}));
        row.push_back(wxString::FromUTF8(truss.function));
        const wxUIntPtr rowKey = nextRowKey++;
        store->AppendItem(row, rowKey);
        if (truss.hasManualLoadOverride)
            store->SetCellTextColour(store->GetCount() - 1,
                                     ColumnIndex(TrussColumn::Load), *wxRED);
        rowUuids.push_back(uuid);
        const gui::DataViewResourceMetadata metadata{
            std::string(modelFull.ToUTF8()), symbolFullPath};
        identityIndex.Add(rowKey, uuid, metadata);
        identityIndex.SetModelRow(rowKey, static_cast<unsigned>(rowUuids.size() - 1));
        rowUuids.back() = identityIndex.UuidForKey(rowKey);
    }

    selectionBlocker.reset();
    if (!selectedTrusses.empty())
        SelectByUuid(selectedTrusses, false);
    UpdateSelectionHighlight();

    // Let wxDataViewListCtrl manage column headers and sorting
    if (LayerPanel::Instance())
        LayerPanel::Instance()->ReloadLayers();
    if (SummaryPanel::Instance())
        SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
}

// Handles context-menu editing workflows and avoids expensive refreshes when no
// row values change.
void TrussTablePanel::OnContextMenu(wxDataViewEvent &event) {
  const auto generation = identityIndex.Generation();
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyItemActivated(event.GetItem(), ColumnUtils::ModelIndex(event));
    wxDataViewItem item = event.GetItem();
    int col = ColumnUtils::ModelIndex(event);
  const auto namedColumn = TableColumnIndices::FromIndex<TrussColumn>(col);
  if (UuidForItem(item).empty() || !namedColumn ||
      static_cast<size_t>(col) >= columnLabels.size())
        return;

    // Freeze UI updates while performing bulk table modifications to avoid
    // excessive repaints. This RAII locker calls Freeze() on the table and
    // Thaw() automatically when it is destroyed at the end of the function,
    // improving responsiveness during edits.
    wxWindowUpdateLocker locker(table);

    wxDataViewItemArray selections;
    table->GetSelections(selections);
    if (selections.empty())
        selections.push_back(item);

    std::vector<std::string> selectedUuids;
  for (const auto &it : selections) {
        const std::string uuid = UuidForItem(it);
        if (!uuid.empty())
            selectedUuids.push_back(uuid);
    }

  const gui::scene_tables::EditAccess editAccess(
      *this, guiConfigServices->LegacyConfigManager(),
      perastage::scene_identity::ObjectKind::Truss, selectedUuids);
  if (!editAccess.Validate())
    return;


    int row = table->ItemToRow(item);
    if (row == wxNOT_FOUND)
        return;

    wxVariant current;
    table->GetValue(current, row, col);

    // Layer column uses a dropdown of existing layers
  if (*namedColumn == TrussColumn::Layer) {
        auto layers = guiConfigServices->LegacyConfigManager().GetLayerNames();
        wxArrayString choices;
        for (const auto& n : layers)
            choices.push_back(wxString::FromUTF8(n));
        wxSingleChoiceDialog sdlg(this, _("Select layer"), _("Layer"), choices);
        if (sdlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
            return;
        wxString sel = sdlg.GetStringSelection();
    if (!editAccess.ValidateLayer(sel))
      return;
    wxString val =
        sel == wxString::FromUTF8(DEFAULT_LAYER_NAME) ? wxString() : sel;
    for (const auto &itSel : selections) {
            int r = table->ItemToRow(itSel);
            if (r != wxNOT_FOUND)
                table->SetValue(wxVariant(val), r, col);
        }
        RestoreTableSelection(selectedUuids);
        UpdateSceneData(true, col);
    if (Viewer3DPanel::Instance()) {
            Viewer3DPanel::Instance()->UpdateScene();
            Viewer3DPanel::Instance()->Refresh();
    }
    if (Viewer2DPanel::Instance()) {
            Viewer2DPanel::Instance()->UpdateScene();
        }
        return;
    }

    // Model File column opens file dialog
  if (*namedColumn == TrussColumn::ModelFile) {
        wxString trussDir =
            wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("trusses"));
        wxFileDialog fdlg(this, _("Select Truss Model"), trussDir, wxEmptyString,
                      "Truss files "
                      "(*.gdtf;*.gtruss;*.3ds;*.glb)|*.gdtf;*.gtruss;*.3ds;*."
                      "glb|All files|*.*",
                          wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() == wxID_OK && identityIndex.Generation() == generation && editAccess.Validate()) {
            bool changed = false;
            wxString selPath = fdlg.GetPath();
            std::string archivePath(selPath.ToUTF8());
            std::string geomPath = archivePath;
            Truss parsed;
            bool parsedOk = false;
            wxString manuf, modelNameWx, lenStr, widStr, heiStr, weightStr;
            std::string modelKey;

            // Remember the existing model name so the dictionary maps
            // rider-provided names to the selected model file.  This is
            // read before any table values are overwritten by parsed data.
            {
                wxVariant mv;
        table->GetValue(mv, row, ColumnIndex(TrussColumn::Model));
                modelNameWx = mv.GetString();
                modelKey = std::string(modelNameWx.ToUTF8());
            }

      if (LoadTrussDefinition(archivePath, parsed)) {
                if (!parsed.symbolFile.empty())
                    geomPath = parsed.symbolFile;
                manuf = wxString::FromUTF8(parsed.manufacturer);
                modelNameWx = wxString::FromUTF8(parsed.model);
                const auto distanceUnit = ResolveDistanceUnitSystem();
                const auto weightUnit = ResolveWeightUnitSystem();
                lenStr = wxString::Format("%.2f", Units::DistanceMillimetersToDisplay(parsed.lengthMm, distanceUnit));
                widStr = parsed.widthMm > 0.0f
                              ? wxString::Format("%.2f", Units::DistanceMillimetersToDisplay(parsed.widthMm, distanceUnit))
                              : wxString();
                heiStr = parsed.heightMm > 0.0f
                               ? wxString::Format("%.2f", Units::DistanceMillimetersToDisplay(parsed.heightMm, distanceUnit))
                               : wxString();
                weightStr = wxString::Format("%.2f", Units::WeightKilogramsToDisplay(parsed.weightKg, weightUnit));
                parsedOk = true;
            }
            wxString fileName =
                wxFileName(wxString::FromUTF8(archivePath)).GetFullName();
            if (modelPaths.size() < table->GetItemCount())
                modelPaths.resize(table->GetItemCount());
            if (symbolPaths.size() < table->GetItemCount())
                symbolPaths.resize(table->GetItemCount());
      for (const auto &itSel : selections) {
                int r = table->ItemToRow(itSel);
                if (r == wxNOT_FOUND)
                    continue;
                const wxString archivePathWx = wxString::FromUTF8(archivePath);
                const wxString geomPathWx = wxString::FromUTF8(geomPath);
                const bool pathChanged =
                    static_cast<size_t>(r) >= modelPaths.size() ||
                    static_cast<size_t>(r) >= symbolPaths.size() ||
                    modelPaths[static_cast<size_t>(r)] != archivePathWx ||
                    symbolPaths[static_cast<size_t>(r)] != geomPathWx;

        SetModelPathsForRow(static_cast<unsigned int>(r), archivePathWx,
                            geomPathWx);
                wxVariant existingModelFile;
        table->GetValue(existingModelFile, r,
                        ColumnIndex(TrussColumn::ModelFile));
        if (existingModelFile.GetString() != fileName) {
          table->SetValue(wxVariant(fileName), r,
                          ColumnIndex(TrussColumn::ModelFile));
                    changed = true;
                }
                changed = changed || pathChanged;
        if (parsedOk) {
          table->SetValue(wxVariant(manuf), r,
                          ColumnIndex(TrussColumn::Manufacturer));
          table->SetValue(wxVariant(modelNameWx), r,
                          ColumnIndex(TrussColumn::Model));
          table->SetValue(wxVariant(lenStr), r,
                          ColumnIndex(TrussColumn::Length));
          table->SetValue(wxVariant(widStr), r,
                          ColumnIndex(TrussColumn::Width));
          table->SetValue(wxVariant(heiStr), r,
                          ColumnIndex(TrussColumn::Height));
          table->SetValue(wxVariant(weightStr), r,
                          ColumnIndex(TrussColumn::Weight));
                }
            }
            if (!changed)
                return;
            TrussDictionary::Update(modelKey, archivePath);
            RestoreTableSelection(selectedUuids);
            UpdateSceneData(true, col);
      if (Viewer3DPanel::Instance()) {
                Viewer3DPanel::Instance()->UpdateScene();
                Viewer3DPanel::Instance()->Refresh();
      }
      if (Viewer2DPanel::Instance()) {
                Viewer2DPanel::Instance()->UpdateScene();
            }
        }
        return;
    }

  if (*namedColumn == TrussColumn::Group)
    return;

  if (*namedColumn == TrussColumn::HangPosition || *namedColumn == TrussColumn::Class) {
    using perastage::organization::OrganizationKind;
    gui::organization::EditTableAssignment(this, guiConfigServices->LegacyConfigManager(),
        *namedColumn == TrussColumn::Class ? OrganizationKind::Class : OrganizationKind::Position,
        perastage::scene_identity::ObjectKind::Truss, selectedUuids, UuidForItem(item),
        [&] { return identityIndex.Generation() == generation; });
    return;
  }

  wxTextEntryDialog dlg(this, _("Edit value:"), columnLabels[col],
                        current.GetString());
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
        return;

    wxString value = dlg.GetValue();
    if (*namedColumn != TrussColumn::Function) value.Trim(true).Trim(false);

  {
    auto &config = guiConfigServices->LegacyConfigManager();
    const auto edit = gui::scene_tables::EditPropertyCell(
        config, *table, identityIndex, selections, perastage::tables::Id::Trusses,
        col, value, ResolveDistanceUnitSystem(), "edit truss");
    using gui::scene_tables::CellEdit;
    if (edit.status == CellEdit::Changed) {
      std::vector<std::pair<std::string, std::string>> updates;
      updates.reserve(edit.affected.size());
      const auto &trusses = config.GetScene().trusses;
      for (const auto &target : edit.affected) {
        if (const auto found = trusses.find(target.uuid); found != trusses.end())
          updates.emplace_back(found->second.name, found->second.uuid);
      }
      AppendTrussUpdateLog(updates, true);
      RestoreTableSelection(selectedUuids);
      if (SummaryPanel::Instance())
        SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
      if (RiggingPanel::Instance())
        RiggingPanel::Instance()->RefreshData();
      gui::sceneviewrefresh::RefreshSceneViewsAfterTableEdit(
          this, gui::sceneviewrefresh::SceneUpdateScope::Full);
    }
    if (edit.status != CellEdit::Specialized)
      return;
  }

  const bool numericCol = TableColumnIndices::IsTransform(*namedColumn);
    bool relative = false;
    double delta = 0.0;
  if (numericCol && (value.StartsWith("++") || value.StartsWith("--"))) {
        wxString numStr = value.Mid(2);
    if (numStr.ToDouble(&delta)) {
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
        if (TableColumnIndices::IsRotation(*namedColumn)) {
                    if (!DegreeSymbol().empty())
                        cur.Replace(DegreeSymbol(), "");
                }
                double curVal = 0.0;
                if (!cur.ToDouble(&curVal) || !std::isfinite(curVal))
                  continue;
                double newVal = curVal + delta;
                wxString out;
        if (TableColumnIndices::IsRotation(*namedColumn))
                    out = wxString::Format("%.1f", newVal) + DegreeSymbol();
                else
                    out = wxString::Format("%.3f", newVal);
                table->SetValue(wxVariant(out), r, col);
            }
    } else {
            RangeParts range = SplitRangeParts(value);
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

            double v1, v2 = 0.0;
      if (!parts[0].ToDouble(&v1)) {
                wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
                return;
            }
            bool interp = false;
            bool sequential = false;
      if (parts.size() == 2) {
        if (!parts[1].ToDouble(&v2)) {
                    wxMessageBox(_("Invalid value"), _("Error"), wxOK | wxICON_ERROR);
                    return;
                }
                interp = selections.size() > 1;
      } else if (range.usedSeparator && range.trailingSeparator) {
                sequential = selections.size() > 1;
            }

      for (size_t i = 0; i < selections.size(); ++i) {
                double val = v1;
                if (interp)
                    val = v1 + (v2 - v1) * i / (selections.size() - 1);
                else if (sequential)
                    val = v1 + static_cast<double>(i);

                wxString out;
        if (TableColumnIndices::IsRotation(*namedColumn))
                    out = wxString::Format("%.1f", val) + DegreeSymbol();
                else
                    out = wxString::Format("%.3f", val);

                int r = table->ItemToRow(selections[i]);
                if (r != wxNOT_FOUND)
                    table->SetValue(wxVariant(out), r, col);
            }
        }
  } else {
    for (const auto &it : selections) {
            int r = table->ItemToRow(it);
            if (r != wxNOT_FOUND)
                table->SetValue(wxVariant(value), r, col);
        }
    }

    PropagateSharedTrussTypeDimensionValues(table, selections, *namedColumn);

    RestoreTableSelection(selectedUuids);

    UpdateSceneData(true, col);
    if (Viewer3DPanel::Instance())
    {
        Viewer3DPanel::Instance()->UpdateScene();
        Viewer3DPanel::Instance()->Refresh();
    }
    if (Viewer2DPanel::Instance())
    {
        Viewer2DPanel::Instance()->UpdateScene();
    }
}

// Begins drag selection with explicitly owned mouse capture.
void TrussTablePanel::OnLeftDown(wxMouseEvent& evt)
{
    wxDataViewItem item;
    wxDataViewColumn* col;
    table->HitTest(evt.GetPosition(), item, col);
    const int row = item.IsOk() ? table->ItemToRow(item) : wxNOT_FOUND;
    if (row != wxNOT_FOUND && !dragSelecting)
    {
        rowDrag.Begin(row, identityIndex.Generation());
        dragSelecting = mouseCapture.TryAcquire("row-selection");
    }
    evt.Skip();
}

// Completes drag selection and balances its owned capture.
void TrussTablePanel::OnLeftUp(wxMouseEvent &evt) {
  if (dragSelecting) {
        dragSelecting = false;
        mouseCapture.Release("row-selection");
    }
    evt.Skip();
}

// Invalidates capture ownership before cancelling drag selection.
void TrussTablePanel::OnCaptureLost(wxMouseCaptureLostEvent &WXUNUSED(evt)) {
    mouseCapture.AbandonOnLoss("row-selection");
    dragSelecting = false;
}

void TrussTablePanel::OnMouseMove(wxMouseEvent &evt) {
  if (!dragSelecting || !evt.Dragging()) {
        wxDataViewItem item;
        wxDataViewColumn *column = nullptr;
        table->HitTest(evt.GetPosition(), item, column);
        wxString details;
        if (item.IsOk() && column) {
          const int modelColumn = ColumnUtils::ModelIndex(*table, column);
          if (modelColumn == ColumnIndex(TrussColumn::Class) ||
              modelColumn == ColumnIndex(TrussColumn::Group)) {
            details = gui::organization::ReferenceDetails(guiConfigServices->LegacyConfigManager().GetScene(),
                {perastage::scene_identity::ObjectKind::Truss, UuidForItem(item)},
                modelColumn == ColumnIndex(TrussColumn::Class) ? "class.reference" : "group.reference");
          }
        }
        if (table->GetToolTipText() != details)
          table->SetToolTip(details);
        evt.Skip();
        return;
    }
    wxDataViewItem item;
    wxDataViewColumn* col;
    table->HitTest(evt.GetPosition(), item, col);
    const int row = item.IsOk() ? table->ItemToRow(item) : wxNOT_FOUND;
    wxDataViewItemArray items;
    if (row != wxNOT_FOUND &&
        rowDrag.GetSelection(*table, row, identityIndex.Generation(), items)) {
        if (deferredSelectionGuard)
            deferredSelectionGuard->NotifyDragStarted();
        {
            wxEventBlocker blocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
            table->SetSelections(items);
        }
        SyncSelectionFromTable();
    }
    evt.Skip();
}

// Handles table selection events and defers transient single-click collapses.
void TrussTablePanel::OnSelectionChanged(wxDataViewEvent &evt) {
  if (deferredSelectionGuard && deferredSelectionGuard->HandleSelectionChanged())
    return;

  SyncSelectionFromTable();
  evt.Skip();
}

// Synchronizes selected table rows with the shared scene selection state.
void TrussTablePanel::SyncSelectionFromTable() {

    const selection::Origin origin = selection::CurrentOrigin();
    if (origin == selection::Origin::Viewer2D ||
        origin == selection::Origin::Viewer3D) {
        UpdateSelectionHighlight();
              return;
    }

    wxDataViewItemArray selections;
    table->GetSelections(selections);
    std::vector<std::string> uuids;
    uuids.reserve(selections.size());
  for (const auto &it : selections) {
        const std::string uuid = UuidForItem(it);
        if (!uuid.empty())
            uuids.push_back(uuid);
    }
    ConfigManager& cfg = guiConfigServices->LegacyConfigManager();
    if (uuids != cfg.GetSelectedTrusses()) {
        cfg.PushUndoState("truss selection");
        cfg.SetSelectedTrusses(uuids);
    }
    std::vector<std::string> mergedSelection;
    const auto appendSelection = [&](const std::vector<std::string>& source) {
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

void TrussTablePanel::UpdateSelectionHighlight() {
    size_t rowCount = table->GetItemCount();
    std::vector<bool> selectedRows(rowCount, false);
    wxDataViewItemArray selections;
    table->GetSelections(selections);
  std::vector<wxUIntPtr> selectedKeys;
  for (const auto &it : selections) {
        const wxUIntPtr rowKey = gui::StableItemKey(*table, it);
        if (rowKey != 0)
            selectedKeys.push_back(rowKey);
    }
    (void)selectedRows;
    store->SetSelectedItemKeys(selectedKeys);
}

void TrussTablePanel::UpdatePositionValues(
    const std::vector<std::string>& uuids) {
    if (!table)
        return;

    ConfigManager& cfg = guiConfigServices->LegacyConfigManager();
    auto& scene = cfg.GetScene();
    wxWindowUpdateLocker locker(table);

    const auto distanceUnit = ResolveDistanceUnitSystem();
    for (const auto& uuid : uuids) {
        auto it = scene.trusses.find(uuid);
        if (it == scene.trusses.end())
            continue;

        auto posArr = it->second.transform.o;
        const auto posX = wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
            posArr[0], distanceUnit, Units::ValueFormatContext::Table));
        const auto posY = wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
            posArr[1], distanceUnit, Units::ValueFormatContext::Table));
        const auto posZ = wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
            posArr[2], distanceUnit, Units::ValueFormatContext::Table));

        int row = RowForUuid(uuid);
        if (row == wxNOT_FOUND)
            continue;
    table->SetValue(wxVariant(posX), row, ColumnIndex(TrussColumn::PositionX));
    table->SetValue(wxVariant(posY), row, ColumnIndex(TrussColumn::PositionY));
    table->SetValue(wxVariant(posZ), row, ColumnIndex(TrussColumn::PositionZ));
    }
}

void TrussTablePanel::ApplyPositionValueUpdates(
    const std::vector<PositionValueUpdate>& updates) {
    if (!table)
        return;

    wxWindowUpdateLocker locker(table);
    for (const auto& update : updates) {
        int row = RowForUuid(update.uuid);
        if (row == wxNOT_FOUND)
            continue;
        table->SetValue(wxVariant(wxString::FromUTF8(update.posX)), row,
                        ColumnIndex(TrussColumn::PositionX));
        table->SetValue(wxVariant(wxString::FromUTF8(update.posY)), row,
                        ColumnIndex(TrussColumn::PositionY));
        table->SetValue(wxVariant(wxString::FromUTF8(update.posZ)), row,
                        ColumnIndex(TrussColumn::PositionZ));
    }
}

// Opens the truss edit dialog for the activated table row.
void TrussTablePanel::OnItemActivated(wxDataViewEvent &event) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContextActionStarted();
  const wxDataViewItem item =
      event.GetItem().IsOk() ? event.GetItem() : table->GetSelection();
  if (!item.IsOk())
    return;
  const int row = table->ItemToRow(item);
  if (row < 0 || static_cast<size_t>(row) >= rowUuids.size())
    return;

  TrussEditDialog dialog(this, row);
  dialog.ShowModal();
}

// Applies edited truss table values back into the scene data model.
void TrussTablePanel::UpdateSceneData(bool logChanges, int editedColumn)
{
  wxRecursionGuard guard(writingTableEdits);
  if (guard.IsInside()) return;
  const auto generation = identityIndex.Generation();
    // Ensure in-place cell editors commit pending values before reading table rows.
    if (table)
        DataViewEditCommit::CommitPendingEdit(table);
  if (identityIndex.Generation() != generation) return;

    ConfigManager& cfg = guiConfigServices->LegacyConfigManager();


    class SceneAdapter final : public TrussTableEditService::ISceneAdapter {
    public:
        explicit SceneAdapter(ConfigManager& config) : config(config) {}

        // Pushes the panel operation into the existing project undo history.
        void PushUndoState(const std::string& description) override {
            config.PushUndoState(description);
        }

        // Returns the scene owned by the panel's configuration service.
        MvrScene& GetScene() override { return config.GetScene(); }

        // Returns the active distance units supplied by the GUI boundary.
        Units::DistanceUnitSystem GetDistanceUnitSystem() const override {
            return ResolveDistanceUnitSystem();
        }

        // Returns the active weight units supplied by the GUI boundary.
        Units::WeightUnitSystem GetWeightUnitSystem() const override {
            return ResolveWeightUnitSystem();
        }

    private:
        ConfigManager& config;
    } adapter(cfg);

    const auto result = TrussTableEditService::UpdateSceneData(
        adapter, table, rowUuids, modelPaths, symbolPaths, editedColumn);
    AppendTrussUpdateLog(result.updatedTrusses, logChanges);
    if (!result.anyChanged)
        return;

    HoistLoadRecalculationPrompt::PromptAndApply(
        cfg, this, result.changedWeightPositions);

    if (SummaryPanel::Instance())
        SummaryPanel::Instance()->RefreshForActiveSceneTable(this);

    if (RiggingPanel::Instance())
        RiggingPanel::Instance()->RefreshData();

    gui::sceneviewrefresh::RefreshSceneViewsAfterTableEdit(
        this, gui::sceneviewrefresh::SceneUpdateScope::Full);
}

TrussTablePanel* TrussTablePanel::Instance()
{
    return s_instance;
}

void TrussTablePanel::SetInstance(TrussTablePanel* panel)
{
    s_instance = panel;
}

bool TrussTablePanel::IsActivePage() const
{
    auto* nb = dynamic_cast<wxNotebook*>(GetParent());
    return nb && nb->GetCurrentPage() == this;
}

// Applies a primary hover highlight to one truss row.
void TrussTablePanel::HighlightTruss(const std::string& uuid)
{
    HighlightTruss(uuid, {});
}

// Applies primary and related group-hover highlights to truss rows.
void TrussTablePanel::HighlightTruss(
    const std::string& uuid, const std::vector<std::string>& relatedUuids)
{
    if (uuid == highlightedUuid && relatedUuids == highlightedRelatedUuids)
        return;

    std::vector<wxUIntPtr> primaryKeys;
    std::vector<wxUIntPtr> secondaryKeys;
    const auto currentKey = identityIndex.KeyForUuid(uuid);
    if (currentKey)
        primaryKeys.push_back(static_cast<wxUIntPtr>(*currentKey));
    for (const auto& relatedUuid : relatedUuids) {
        const auto relatedKey = identityIndex.KeyForUuid(relatedUuid);
        if (relatedKey && relatedKey != currentKey)
            secondaryKeys.push_back(static_cast<wxUIntPtr>(*relatedKey));
    }
    store->SetHighlightItemKeys(primaryKeys, secondaryKeys, wxColour(170, 220, 0),
                            wxColour(110, 210, 150), wxColour(0, 0, 0));

    highlightedUuid = uuid;
    highlightedRelatedUuids = relatedUuids;
    table->Refresh();
}

void TrussTablePanel::ClearSelection() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
    table->UnselectAll();
    UpdateSelectionHighlight();
}

std::vector<std::string> TrussTablePanel::GetSelectedUuids() const {
    wxDataViewItemArray selections;
    table->GetSelections(selections);
    std::vector<std::string> uuids;
    uuids.reserve(selections.size());
    for (const auto& it : selections) {
        const std::string uuid = UuidForItem(it);
        if (!uuid.empty())
            uuids.push_back(uuid);
    }
    return uuids;
}

void TrussTablePanel::SelectByUuid(const std::vector<std::string>& uuids,
                                   bool notifySelectionChanged) {

    std::unique_ptr<wxEventBlocker> selectionBlocker;
    if (!notifySelectionChanged) {
        selectionBlocker = std::make_unique<wxEventBlocker>(
            table, wxEVT_DATAVIEW_SELECTION_CHANGED);
    }
    table->UnselectAll();
    std::vector<bool> selectedRows(table->GetItemCount(), false);
    for (const auto& u : uuids) {
        const wxDataViewItem item = ItemForUuid(u);
        if (item.IsOk())
            table->Select(item);
    }
    (void)selectedRows;
    UpdateSelectionHighlight();
}

void TrussTablePanel::DeleteSelected(bool pushUndoState) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();

    wxDataViewItemArray selections;
    table->GetSelections(selections);
    if (selections.empty())
        return;

    ConfigManager& cfg = guiConfigServices->LegacyConfigManager();


    std::vector<int> rows;
    rows.reserve(selections.size());
    for (const auto& it : selections) {
        int r = table->ItemToRow(it);
        if (r != wxNOT_FOUND)
            rows.push_back(r);
    }
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());


    auto& scene = guiConfigServices->LegacyConfigManager().GetScene();
    std::vector<scene_grouping::SceneTransformTarget> removalTargets;
    for (int r : rows) {
        if (r < 0 || static_cast<size_t>(r) >= rowUuids.size())
            continue;
        const std::string uuid = UuidForItem(table->RowToItem(
            static_cast<unsigned int>(r)));
        if (!uuid.empty())
            removalTargets.push_back({MvrNodeType::Truss, uuid});
    }
    if (removalTargets.empty() || !gui::organization::CheckRemovalEditable(*this, cfg, removalTargets))
      return;
    if (pushUndoState)
        cfg.PushUndoState("delete truss");
    cfg.SetSelectedTrusses({});
    scene_node_operations::RemoveNodes(scene, removalTargets);
    {
      wxEventBlocker selectionBlocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
      identityIndex.ClearModelRows();
      for (int r : rows) {
          if ((size_t)r < rowUuids.size()) {
              wxDataViewItem rowItem = table->RowToItem(static_cast<unsigned int>(r));
              const wxUIntPtr rowKey = gui::StableItemKey(*table, rowItem);
              identityIndex.RemoveKey(rowKey);
              store->DeleteItem(r);
          }
      }
      RebuildRowCachesFromRowKeys();
    }


    std::vector<std::string> mergedSelection;
    const auto appendSelection = [&](const std::vector<std::string>& source) {
        mergedSelection.insert(mergedSelection.end(), source.begin(), source.end());
    };
    appendSelection(cfg.GetSelectedFixtures());
    appendSelection(cfg.GetSelectedTrusses());
    appendSelection(cfg.GetSelectedSupports());
    appendSelection(cfg.GetSelectedSceneObjects());

    gui::sceneviewrefresh::RefreshSceneViewsAfterTableEdit(
        this, gui::sceneviewrefresh::SceneUpdateScope::Full);

    if (SummaryPanel::Instance())
        SummaryPanel::Instance()->RefreshForActiveSceneTable(this);

    if (RiggingPanel::Instance())
        RiggingPanel::Instance()->RefreshData();

    RestoreTableSelection({});
}

void TrussTablePanel::RestoreTableSelection(
    const std::vector<std::string> &selectedUuids) {
    gui::RestoreTableSelection(*table, identityIndex, selectedUuids);
    UpdateSelectionHighlight();
}

void TrussTablePanel::RebuildRowCachesFromRowKeys() {
    if (!table || !store)
        return;
    const unsigned int count = table->GetItemCount();
    rowUuids.assign(count, std::string());
    modelPaths.assign(count, wxString());
    symbolPaths.assign(count, wxString());
    for (unsigned int row = 0; row < count; ++row) {
        wxDataViewItem item = table->RowToItem(row);
        const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
        rowUuids[row] = identityIndex.UuidForKey(rowKey);
        identityIndex.SetModelRow(rowKey, row);
        if (const auto *metadata = identityIndex.MetadataForKey(rowKey)) {
            modelPaths[row] = wxString::FromUTF8(metadata->modelPath);
            symbolPaths[row] = wxString::FromUTF8(metadata->symbolPath);
        }
    }
}

std::string TrussTablePanel::UuidForItem(const wxDataViewItem& item) const {
    if (!store || !item.IsOk())
        return {};
    const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
    return identityIndex.UuidForKey(rowKey);
}

// Resolves a scene UUID to the current table item without using row order as identity.
wxDataViewItem TrussTablePanel::ItemForUuid(const std::string& uuid) const {
    return gui::ItemForUuid(*table, identityIndex, uuid);
}

// Resolves a scene UUID to the current presentation row for one table operation.
int TrussTablePanel::RowForUuid(const std::string& uuid) const {
    const auto row = identityIndex.ModelRowForUuid(uuid);
    return row ? static_cast<int>(*row) : wxNOT_FOUND;
}

void TrussTablePanel::SetModelPathsForRow(unsigned int row,
                                          const wxString& modelPath,
                                          const wxString& symbolPath) {
    if (!table || !store || row >= table->GetItemCount())
        return;
    if (row >= modelPaths.size())
        modelPaths.resize(table->GetItemCount());
    if (row >= symbolPaths.size())
        symbolPaths.resize(table->GetItemCount());
    modelPaths[row] = modelPath;
    symbolPaths[row] = symbolPath;
    wxDataViewItem item = table->RowToItem(row);
    const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
    identityIndex.SetMetadata(rowKey, {std::string(modelPath.ToUTF8()),
                                       std::string(symbolPath.ToUTF8())});
}

// Reapplies UUID-based selection after user-driven column sorting changes row order.
void TrussTablePanel::OnColumnSorted(wxDataViewEvent &event) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();

    const std::vector<std::string> selectedUuids =
        guiConfigServices->LegacyConfigManager().GetSelectedTrusses();

    RestoreTableSelection(selectedUuids);
    event.Skip();
}
