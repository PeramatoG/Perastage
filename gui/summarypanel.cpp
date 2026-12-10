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
#include "access_toggle_renderer.h"
#include "columnutils.h"
#include "summarypanel.h"
#include "fixture_visual_color.h"
#include "colorstore.h"
#include "configmanager.h"
#include "fixturetablepanel.h"
#include "gdtfdictionary.h"
#include "guiconfigservices.h"
#include "scene_navigator_actions.h"
#include "table_column_indices.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include "fixturetablepanel.h"
#include "trusstablepanel.h"
#include "supporttablepanel.h"
#include "scene_entity_table.h"
#include "sceneobjecttablepanel.h"

#include <algorithm>
#include <map>
#include <set>
#include <unordered_set>
#include <wx/aui/framemanager.h>
#include <wx/colordlg.h>
#include <wx/dcmemory.h>

static SummaryPanel* s_instance = nullptr;

namespace {
using FixtureSummaryColumn = FixtureSummaryTableColumns::Column;
using ObjectSummaryColumn = ObjectSummaryTableColumns::Column;

// Converts a fixture summary column to its stable model index.
constexpr int FixtureColumnIndex(FixtureSummaryColumn column) {
    return TableColumnIndices::ToIndex(column);
}

// Converts an object summary column to its stable model index.
constexpr int ObjectColumnIndex(ObjectSummaryColumn column) {
    return TableColumnIndices::ToIndex(column);
}

bool IsRefreshTargetAlive(wxWindow* window) {
    return window && !window->IsBeingDeleted();
}
} // namespace

SummaryPanel::SummaryPanel(wxWindow* parent, ConfigManager* visibilityConfig,
                           ConfigManager* colorConfig)
    : wxPanel(parent, wxID_ANY),
      visibilityConfigManager(
          visibilityConfig
                                  ? visibilityConfig
                                  : &GetDefaultGuiConfigServices().LegacyConfigManager()),
      colorConfigManager(
          colorConfig
                             ? colorConfig
                             : (visibilityConfigManager
                                    ? visibilityConfigManager
                     : &GetDefaultGuiConfigServices().LegacyConfigManager())) {
    store = new ColorfulDataViewListStore();
  table = new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, wxDV_ROW_LINES);
    table->AssociateModel(store);
    store->DecRef();

    EnsureColumnsForMode(SummaryMode::Generic);

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(table, 1, wxEXPAND | wxALL, 5);
    SetSizer(sizer);
    BindTableEvents();
    ApplyInitialColumnWidths();
    CallAfter([this]() { ApplyInitialColumnWidths(); });
    Bind(wxEVT_SHOW, [this](wxShowEvent& evt) {
        if (evt.IsShown())
            ApplyInitialColumnWidths();
        evt.Skip();
    });
}

SummaryPanel *SummaryPanel::Instance() { return s_instance; }

void SummaryPanel::SetInstance(SummaryPanel *panel) { s_instance = panel; }

void SummaryPanel::SetVisibleRefreshTargets(Viewer2DPanel* viewer2D,
                                            Viewer3DPanel* viewer3D) {
    visibleRefreshViewer2D = viewer2D;
    visibleRefreshViewer3D = viewer3D;
}


void SummaryPanel::UpdatePaneCaption(const wxString& suffix) {
    wxAuiManager* manager = wxAuiManager::GetManager(this);
    if (!manager)
        return;

    wxAuiPaneInfo& pane = manager->GetPane(this);
    if (!pane.IsOk())
        return;

    const wxString caption = suffix.empty()
                                 ? wxString(_("Summary"))
                                 : wxString::Format("Summary - %s", suffix);
    if (pane.caption == caption)
        return;

    pane.Caption(caption);
    // A frozen composition is committed by MainWindow after all panel reloads.
    if (!IsFrozen())
        manager->Update();
}

void SummaryPanel::ShowSummary(
    const std::vector<std::pair<std::string, int>> &items,
    const wxString &emptyLabel) {
  if (!table || !store)
    return;
    EnsureColumnsForMode(SummaryMode::Generic);
    store->DeleteAllItems();
    for (const auto& [name, count] : items) {
        wxVector<wxVariant> row;
        row.push_back(wxString::Format("%d", count));
        row.push_back(name.empty() ? emptyLabel : wxString::FromUTF8(name));
        store->AppendItem(row);
    }
}

// Only the active scene-table page owns the main Summary pane.
void SummaryPanel::RefreshForActiveSceneTable(const wxWindow *changedTable) {
  const auto active = [changedTable](const auto *tablePanel) {
    return tablePanel && (!changedTable || changedTable == tablePanel) &&
           tablePanel->IsActivePage();
  };
  if (active(FixtureTablePanel::Instance()))
    ShowFixtureSummary();
  else if (active(TrussTablePanel::Instance()))
    ShowTrussSummary();
  else if (active(SupportTablePanel::Instance()))
    ShowSupportSummary();
  else if (active(SceneObjectTablePanel::Instance()))
    ShowSceneObjectSummary();
  else if (!changedTable) {
    using perastage::tables::Id;
    for (const auto id : {Id::FocusPoints, Id::VideoDevices}) {
      const auto &schema = perastage::tables::GetSchema(id);
      const auto *panel = dynamic_cast<gui::SceneEntityTable *>(wxWindow::FindWindowByName(schema.key));
      if (!active(panel)) continue;
      const auto &scene = visibilityConfigManager->GetScene();
      std::map<std::string, int> counts;
      for (const auto &[uuid, object] : scene.sceneObjects) {
        if (id == Id::FocusPoints && object.kind == SceneObjectKind::FocusPoint)
          ++counts[object.name];
        if (id == Id::VideoDevices && IsVideoDevice(object.kind))
          ++counts[(object.kind == SceneObjectKind::VideoScreen ? _("Video Screen") : _("Projector")).utf8_string()];
      }
      if (id == Id::VideoDevices)
        for (const auto &source : scene.sourceStructures)
          if (source)
            for (const auto &node : source->nodes)
              if (!node.modeled && node.valid && (node.kind == "VideoScreen" || node.kind == "Projector"))
                ++counts[_("Retained (read only)").utf8_string()];
      UpdatePaneCaption(wxGetTranslation(wxString::FromUTF8(schema.label)));
      ShowSummary({counts.begin(), counts.end()});
      break;
    }
  }
}

void SummaryPanel::ShowFixtureSummary() {
    UpdatePaneCaption(_("Fixtures"));
  if (!table || !store)
    return;
    std::map<std::string, FixtureSummaryRow> grouped;
    std::map<std::string, std::vector<FixtureVisualColorResult>> colorsByType;
    const auto& fixtures = (*visibilityConfigManager).GetScene().fixtures;
    for (const auto& [uuid, fix] : fixtures) {
        (void)uuid;
        auto& row = grouped[fix.typeName];
        row.typeName = fix.typeName;
        row.count += 1;
        colorsByType[fix.typeName].push_back(ResolveFixturePresentationColor(fix));
    }

    const auto hiddenFixtureTypes =
        (*visibilityConfigManager).GetHiddenFixtureTypes();
    std::vector<FixtureSummaryRow> rows;
    rows.reserve(grouped.size());
    for (auto& [typeName, row] : grouped) {
        const FixtureVisualColorAggregate color =
            AggregateFixtureVisualColors(colorsByType[typeName]);
        if (!color.mixed && color.colorHex)
            row.colorHex = *color.colorHex;
        row.visible = hiddenFixtureTypes.find(typeName) == hiddenFixtureTypes.end();
        rows.push_back(row);
    }
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        return a.typeName < b.typeName;
    });
    ShowFixtureSummaryRows(rows);
}

void SummaryPanel::ShowTrussSummary() {
    UpdatePaneCaption(_("Trusses"));
    std::map<std::string,int> counts;
    const auto& trusses = (*visibilityConfigManager).GetScene().trusses;
    for (const auto& [uuid, truss] : trusses)
        counts[truss.model]++;
    std::vector<std::pair<std::string,int>> items(counts.begin(), counts.end());
    ShowSummary(items);
}

void SummaryPanel::ShowSupportSummary() {
    UpdatePaneCaption(_("Supports"));
    if (!table || !store)
        return;
    std::map<std::string, int> counts;
    const auto &supports = visibilityConfigManager->GetScene().supports;
    for (const auto &[uuid, support] : supports)
        ++counts[support.function];
    const std::vector<std::pair<std::string, int>> items(counts.begin(),
                                                        counts.end());
    ShowSummary(items, _("Unspecified support function"));
}

void SummaryPanel::ShowSceneObjectSummary() {
    UpdatePaneCaption(_("Objects"));
    std::map<std::string,int> counts;
    const auto& objs = (*visibilityConfigManager).GetScene().sceneObjects;
    for (const auto& [uuid, obj] : objs)
        if (obj.kind == SceneObjectKind::SceneObject) counts[obj.name]++;
    std::vector<std::pair<std::string,int>> items(counts.begin(), counts.end());
    ShowSummary(items);
}

void SummaryPanel::ShowFixtureSummaryRows(
    const std::vector<FixtureSummaryRow>& rows) {
    EnsureColumnsForMode(SummaryMode::Fixture);
    store->DeleteAllItems();
    for (const auto& rowData : rows) {
        wxVector<wxVariant> row;
        row.push_back(wxVariant(rowData.visible));
        row.push_back(wxString::Format("%d", rowData.count));
        row.push_back(wxString::FromUTF8(rowData.typeName));

        wxBitmap bmp(16, 16);
        wxMemoryDC dc(bmp);
        wxColour color;
        if (!rowData.colorHex.empty() &&
            color.Set(wxString::FromUTF8(rowData.colorHex)))
            dc.SetBrush(wxBrush(color));
        else
            dc.SetBrush(wxBrush(wxColour(128, 128, 128)));
        dc.SetPen(*wxBLACK_PEN);
        dc.DrawRectangle(0, 0, 16, 16);
        dc.SelectObject(wxNullBitmap);
        wxDataViewIconText icon("", bmp);
        row.push_back(wxVariant(icon));
        store->AppendItem(row);
    }
    RefreshFixtureVisibilityStyles();
}

void SummaryPanel::EnsureColumnsForMode(SummaryMode requestedMode) {
    if (!table)
        return;
    if (mode == requestedMode && table->GetColumnCount() > 0)
        return;

    bool recreatedControl = false;
    constexpr unsigned firstControlPosition = 0;
    while (table->GetColumnCount() > 0) {
        wxDataViewColumn *firstColumn = table->GetColumn(firstControlPosition);
        if (!table->DeleteColumn(firstColumn)) {
            RecreateTableControl();
            recreatedControl = true;
            break;
        }
    }
    if (recreatedControl && table->GetColumnCount() > 0)
        return;

    if (requestedMode == SummaryMode::Fixture) {
        table->AppendColumn(new wxDataViewColumn(
            _("Visible"), new gui::AccessToggleRenderer(false, _("Visible"), _("Hidden")),
            FixtureColumnIndex(FixtureSummaryColumn::Visible), table->FromDIP(70),
            wxALIGN_CENTER, wxDATAVIEW_COL_RESIZABLE));
        table->AppendTextColumn(_("Count"), wxDATAVIEW_CELL_INERT, 60, wxALIGN_LEFT,
                                wxDATAVIEW_COL_RESIZABLE);
        table->AppendTextColumn(_("Type"), wxDATAVIEW_CELL_INERT, 150, wxALIGN_LEFT,
                                wxDATAVIEW_COL_RESIZABLE);
        auto* colorRenderer = new wxDataViewIconTextRenderer();
        table->AppendColumn(new wxDataViewColumn(
        _("Color"), colorRenderer, FixtureColumnIndex(FixtureSummaryColumn::Color),
        80, wxALIGN_LEFT, wxDATAVIEW_COL_RESIZABLE));
    } else {
        table->AppendTextColumn(_("Count"), wxDATAVIEW_CELL_INERT, 60, wxALIGN_LEFT,
                                wxDATAVIEW_COL_RESIZABLE);
        table->AppendTextColumn(_("Type"), wxDATAVIEW_CELL_INERT, 150, wxALIGN_LEFT,
                                wxDATAVIEW_COL_RESIZABLE);
    }
    mode = requestedMode;
    ApplyInitialColumnWidths();
}

void SummaryPanel::BindTableEvents() {
    if (!table)
        return;

    table->Bind(wxEVT_SIZE, [this](wxSizeEvent& evt) {
        ApplyInitialColumnWidths();
        evt.Skip();
    });
    table->Bind(gui::EVT_ACCESS_TOGGLE, &SummaryPanel::OnVisibilityToggle, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &SummaryPanel::OnItemActivated,
              this);
    table->Bind(wxEVT_MOTION, &SummaryPanel::OnMouseMove, this);
    table->Bind(wxEVT_LEAVE_WINDOW, &SummaryPanel::OnMouseLeave, this);
}

void SummaryPanel::ApplyInitialColumnWidths() {
    if (!table)
        return;
    if (table->GetColumnCount() == 0)
        return;

    const int tableWidth = std::max(0, table->GetClientSize().GetWidth());
    if (mode == SummaryMode::Fixture) {
    auto *visibleColumn =
        ColumnUtils::FindModelColumn(*table, FixtureColumnIndex(FixtureSummaryColumn::Visible));
    auto *countColumn =
        ColumnUtils::FindModelColumn(*table, FixtureColumnIndex(FixtureSummaryColumn::CountValue));
    auto *typeColumn =
        ColumnUtils::FindModelColumn(*table, FixtureColumnIndex(FixtureSummaryColumn::Type));
    auto *colorColumn =
        ColumnUtils::FindModelColumn(*table, FixtureColumnIndex(FixtureSummaryColumn::Color));
        if (!visibleColumn || !countColumn || !typeColumn || !colorColumn)
            return;

        wxClientDC dc(table);
        dc.SetFont(table->GetFont());
        int visibleLabelWidth = 0;
        int countLabelWidth = 0;
        int colorLabelWidth = 0;
        dc.GetTextExtent(_("Visible"), &visibleLabelWidth, nullptr);
        dc.GetTextExtent(_("Count"), &countLabelWidth, nullptr);
        dc.GetTextExtent(_("Color"), &colorLabelWidth, nullptr);

        const int visibleWidth = visibleLabelWidth + 30;
        const int countWidth = countLabelWidth + 20;
        const int colorWidth = std::max(60, colorLabelWidth + 24);
    const int typeWidth =
        std::max(120, tableWidth - visibleWidth - countWidth - colorWidth - 8);

        visibleColumn->SetMinWidth(visibleWidth);
        visibleColumn->SetWidth(visibleWidth);
        countColumn->SetMinWidth(countWidth);
        countColumn->SetWidth(countWidth);
        typeColumn->SetMinWidth(120);
        typeColumn->SetWidth(typeWidth);
        colorColumn->SetMinWidth(colorWidth);
        colorColumn->SetWidth(colorWidth);
        return;
    }

  auto *countColumn =
      ColumnUtils::FindModelColumn(*table, ObjectColumnIndex(ObjectSummaryColumn::CountValue));
  auto *typeColumn =
      ColumnUtils::FindModelColumn(*table, ObjectColumnIndex(ObjectSummaryColumn::Type));
    if (!countColumn || !typeColumn)
        return;

    wxClientDC dc(table);
    dc.SetFont(table->GetFont());
    int countLabelWidth = 0;
    dc.GetTextExtent(_("Count"), &countLabelWidth, nullptr);
    const int countWidth = countLabelWidth + 20;
    const int typeWidth = std::max(120, tableWidth - countWidth - 8);
    countColumn->SetMinWidth(countWidth);
    countColumn->SetWidth(countWidth);
    typeColumn->SetMinWidth(120);
    typeColumn->SetWidth(typeWidth);
}

void SummaryPanel::RecreateTableControl() {
    if (!table || !store)
        return;

    // Keep the model alive while the old control is destroyed and a new one
    // takes ownership. This avoids a dangling model pointer on macOS.
    store->IncRef();

    wxSizer* sizer = GetSizer();
    if (sizer)
        sizer->Detach(table);
    table->Destroy();

  table = new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, wxDV_ROW_LINES);
    table->AssociateModel(store);
    store->DecRef();
    BindTableEvents();

    if (sizer) {
        sizer->Add(table, 1, wxEXPAND | wxALL, 5);
        Layout();
    }
}

void SummaryPanel::RefreshFixtureVisibilityStyles() {
    if (!table || !store || mode != SummaryMode::Fixture)
        return;

    const auto hiddenFixtureTypes =
        (*visibilityConfigManager).GetHiddenFixtureTypes();
    for (unsigned int row = 0; row < table->GetItemCount(); ++row) {
        store->ClearRowTextColour(row);
        const auto typeName = table->GetTextValue(
            static_cast<int>(row), FixtureColumnIndex(FixtureSummaryColumn::Type));
        const bool visible = !hiddenFixtureTypes.contains(typeName.ToStdString());
        const auto column = FixtureColumnIndex(FixtureSummaryColumn::Visible);
        wxVariant current;
        table->GetValue(current, row, column);
        if (current.GetBool() != visible)
            table->SetValue(wxVariant(visible), row, column);
        if (!visible)
            store->SetRowTextColour(row, gui::MutedAccessColour(
                table->GetForegroundColour(), table->GetBackgroundColour()));
    }
    table->Refresh();
}

void SummaryPanel::RefreshVisibleViewers() const {
  Viewer2DPanel *viewer2D = visibleRefreshViewer2D ? visibleRefreshViewer2D
                                  : Viewer2DPanel::Instance();
  Viewer3DPanel *viewer3D = visibleRefreshViewer3D ? visibleRefreshViewer3D
                                  : Viewer3DPanel::Instance();
    if (IsRefreshTargetAlive(viewer2D)) {
        viewer2D->UpdateScene(true);
        viewer2D->Refresh();
    }
    if (IsRefreshTargetAlive(viewer3D)) {
        viewer3D->UpdateScene();
        viewer3D->Refresh();
    }
}

void SummaryPanel::OnVisibilityToggle(wxDataViewEvent &event) {
    if (!table || mode != SummaryMode::Fixture ||
        ColumnUtils::ModelIndex(event) != FixtureColumnIndex(FixtureSummaryColumn::Visible))
        return;
    const int row = table->ItemToRow(event.GetItem());
    if (row == wxNOT_FOUND)
        return;

    const auto typeName = table->GetTextValue(
        row, FixtureColumnIndex(FixtureSummaryColumn::Type)).ToStdString();
    auto hiddenFixtureTypes = visibilityConfigManager->GetHiddenFixtureTypes();
    if (!hiddenFixtureTypes.erase(typeName))
        hiddenFixtureTypes.insert(typeName);
    visibilityConfigManager->SetHiddenFixtureTypes(hiddenFixtureTypes);
    CallAfter([this] {
        if (table)
            table->UnselectAll();
        RefreshFixtureVisibilityStyles();
        RefreshVisibleViewers();
    });
}

void SummaryPanel::OnItemActivated(wxDataViewEvent& event) {
    if (!table || mode != SummaryMode::Fixture)
        return;
    const int row = table->ItemToRow(event.GetItem());
    if (row == wxNOT_FOUND ||
        ColumnUtils::ModelIndex(event) != FixtureColumnIndex(FixtureSummaryColumn::Color))
        return;

    const std::string typeName =
      table->GetTextValue(row, FixtureColumnIndex(FixtureSummaryColumn::Type))
            .ToStdString();
    auto &colorCfg = *colorConfigManager;
    const auto epoch = colorCfg.GetSceneEpoch();
    const auto revision = colorCfg.GetRenderRevision();
    auto &fixtures = colorCfg.GetScene().fixtures;

    wxColourData data;
    for (const auto& [uuid, fixture] : fixtures) {
        (void)uuid;
    if (fixture.typeName == typeName && !fixture.visualColorHex.empty()) {
      data.SetColour(wxColour(wxString::FromUTF8(fixture.visualColorHex)));
            break;
        }
    }

    wxColourDialog dlg(this, &data);
    if (dlg.ShowModal() != wxID_OK || colorCfg.GetSceneEpoch() != epoch ||
        colorCfg.GetRenderRevision() != revision)
        return;

    const wxColour color = dlg.GetColourData().GetColour();
  const std::string hex = wxString::Format("#%02X%02X%02X", color.Red(),
                                           color.Green(), color.Blue())
                              .ToStdString();
    using namespace perastage::scene_identity;
    std::vector<ObjectReference> targets;
    for (const auto &[uuid, fixture] : fixtures)
        if (fixture.typeName == typeName && fixture.visualColorHex != hex)
            targets.push_back({ObjectKind::Fixture, uuid});
    if (targets.empty() || !gui::organization::CheckTargetsEditable(*this, colorCfg, targets, false))
        return;
    colorCfg.PushUndoState("change fixture type color in project from summary");
    std::set<std::string> updatedDictionaryKeys;
    for (const auto &target : targets) {
        auto &fixture = fixtures.at(target.uuid);
        fixture.visualColorHex = hex;
        const std::string dictionaryKey =
            fixture.gdtfSpec + '\x1f' + fixture.gdtfMode;
        if (updatedDictionaryKeys.insert(dictionaryKey).second) {
            GdtfDictionary::UpdateVisualColorForFile(
                fixture.typeName, fixture.gdtfSpec, fixture.gdtfMode, hex);
        }
    }

    if (FixtureTablePanel::Instance())
        FixtureTablePanel::Instance()->ReloadData();

    wxBitmap bmp(16, 16);
    wxMemoryDC dc(bmp);
    dc.SetBrush(wxBrush(color));
    dc.SetPen(*wxBLACK_PEN);
    dc.DrawRectangle(0, 0, 16, 16);
    dc.SelectObject(wxNullBitmap);
    if (table && mode == SummaryMode::Fixture) {
        for (unsigned index = 0; index < table->GetItemCount(); ++index) {
            if (table->GetTextValue(index, FixtureColumnIndex(FixtureSummaryColumn::Type)).ToStdString() != typeName)
                continue;
            table->SetValue(wxVariant(wxDataViewIconText("", bmp)), index,
                            FixtureColumnIndex(FixtureSummaryColumn::Color));
            break;
        }
    }
    RefreshVisibleViewers();
}

void SummaryPanel::OnMouseMove(wxMouseEvent& event) {
    if (!table || mode != SummaryMode::Fixture) {
        event.Skip();
        return;
    }

    wxDataViewItem item;
    wxDataViewColumn* column = nullptr;
    table->HitTest(event.GetPosition(), item, column);

    wxString tooltip;
    if (item.IsOk()) {
        const int row = table->ItemToRow(item);
        if (row != wxNOT_FOUND) {
            wxVariant value;
      table->GetValue(value, row,
                      FixtureColumnIndex(FixtureSummaryColumn::Visible));
            if (!value.GetBool())
                tooltip = "Fixture type hidden: not rendered in 2D/3D viewers.";
        }
    }

    if (tooltip != activeHoverTooltip) {
        table->SetToolTip(tooltip);
        activeHoverTooltip = tooltip;
    }
    event.Skip();
}

void SummaryPanel::OnMouseLeave(wxMouseEvent& event) {
    if (activeHoverTooltip.empty()) {
        event.Skip();
        return;
    }
    activeHoverTooltip.clear();
    if (table)
        table->SetToolTip(wxString());
    event.Skip();
}
