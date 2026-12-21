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
#include "columnutils.h"
#include "dataview_item_identity.h"
#include "layer_identity.h"
#include "layerpanel.h"
#include "mainwindow.h"
#include "creation_layer.h"
#include "dimensions/DimensionDocument.h"
#include "access_toggle_renderer.h"
#include "colorstore.h"
#include "scene_navigator_actions.h"
#include "scene_table_columns.h"
#include "table_native_presentation.h"
#include "table_presentation_controls.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "supporttablepanel.h"
#include "layer_service.h"
#include "wx_text_utils.h"
#include <wx/bmpbuttn.h>
#include <wx/menu.h>
#include "fixturetablepanel.h"
#include "sceneobjecttablepanel.h"
#include "table_column_indices.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <set>
#include <algorithm>
#include <functional>
#include <wx/dcmemory.h>

LayerPanel* LayerPanel::s_instance = nullptr;

namespace {
using LayerColumn = LayerTableColumns::Column;
namespace access = perastage::scene_access;

// Converts a layer column to its stable model index.
constexpr int ColumnIndex(LayerColumn column) {
    return TableColumnIndices::ToIndex(column);
}

// Refreshes open viewer panels after layer visibility or color changes.
void RefreshVisibleViewers() {
    std::function<void(wxWindow*)> visit;
    visit = [&](wxWindow* window) {
        if (!window)
            return;

        if (auto* viewer3d = dynamic_cast<Viewer3DPanel*>(window)) {
            if (viewer3d->IsShownOnScreen()) {
                viewer3d->UpdateScene();
                viewer3d->Refresh();
            }
        }

        if (auto* viewer2d = dynamic_cast<Viewer2DPanel*>(window)) {
            if (viewer2d->IsShownOnScreen()) {
                // Hidden-layer visibility is read from ConfigManager during
                // draw calls, so forcing repaint is enough to apply toggles
                // immediately even when heavy reload work is paused.
                viewer2d->UpdateScene(false);
                viewer2d->Refresh();
            }
        }

        for (auto* child : window->GetChildren())
            visit(child);
    };

    for (auto* top : wxTopLevelWindows)
        visit(top);
}
} // namespace

// Builds the layer list panel and wires layer management events.
LayerPanel::LayerPanel(wxWindow* parent, bool showButtons, ConfigManager* config,
                       gui::InitialPopulationPolicy populationPolicy, bool configurable)
    : wxPanel(parent, wxID_ANY), configManager(config ? config : &GetDefaultGuiConfigServices().LegacyConfigManager())
{
    list = new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_MULTIPLE | wxDV_ROW_LINES);
    store = new ColorfulDataViewListStore();
    list->AssociateModel(store);
    store->DecRef();
    constexpr auto schema = perastage::tables::Id::Layers;
    gui::scene_tables::AppendColumns(*list, schema, gui::scene_tables::Labels(schema), configurable);
    if (!configurable)
        ColumnUtils::FindModelColumn(*list, ColumnIndex(LayerColumn::Editable))->SetHidden(true);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    if (configurable)
        gui::scene_tables::AddTablePresentationControls(
            *sizer, *list, schema, GetDefaultGuiConfigServices().Preferences());
    if (configurable) {
        auto *line = new wxBoxSizer(wxHORIZONTAL);
        line->Add(new wxStaticText(this, wxID_ANY, _("Active layer")), 0,
                  wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
        activeLayer = new wxChoice(this, wxID_ANY);
        activeLayer->SetName(_("Active layer"));
        activeLayer->SetFont(activeLayer->GetFont().Bold());
        activeLayer->SetMinSize(FromDIP(wxSize(50, -1)));
        line->Add(activeLayer, 1);
        sizer->Add(line, 0, wxEXPAND | wxALL, FromDIP(4));
        activeLayer->Bind(wxEVT_CHOICE, [this](wxCommandEvent &event) {
            const auto index = static_cast<std::size_t>(event.GetSelection());
            if (index < activeIds.size() && !IsLayerLocked(activeIds[index]))
                layerdomain::SetCurrentLayer(*configManager, activeIds[index]);
            SyncActiveLayer();
        });
    }
    sizer->Add(list, 1, wxEXPAND | wxALL, 5);

    wxButton* addBtn = nullptr;
    wxButton* delBtn = nullptr;
    if (showButtons && configurable) {
        actions = gui::organization::AddActionBar(*this, *sizer, _("Add Layer"), _("Delete Layer"),
            [this] { wxCommandEvent event; OnAddLayer(event); },
            [this] { RenameLayer(list->GetSelectedRow()); },
            [this] { wxCommandEvent event; OnDeleteLayer(event); },
            [this] { ShowActions(list->GetSelectedRow(), true); });
    } else if (showButtons) {
        wxBoxSizer* btnSizer = new wxBoxSizer(wxHORIZONTAL);
        addBtn = new wxButton(this, wxID_ADD, _("Add"));
        delBtn = new wxButton(this, wxID_DELETE, _("Delete"));
        btnSizer->Add(addBtn, 0, wxALL, 5);
        btnSizer->Add(delBtn, 0, wxALL, 5);
        sizer->Add(btnSizer, 0, wxALIGN_LEFT);
    }

    SetSizer(sizer);
    if (!configurable) {
        auto fit = [this] { gui::scene_tables::FitLayerColumns(*list, {}); };
        fit();
        CallAfter(fit);
        list->Bind(wxEVT_SIZE, [fit](wxSizeEvent &event) {
            fit();
            event.Skip();
        });
        Bind(wxEVT_SHOW, [fit](wxShowEvent &event) {
            if (event.IsShown())
                fit();
            event.Skip();
        });
    }

    list->Bind(gui::EVT_ACCESS_TOGGLE, &LayerPanel::OnAccessToggle, this);
    list->Bind(wxEVT_MOTION, &LayerPanel::OnAccessHover, this);
    list->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, &LayerPanel::OnSelect, this);
    list->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU, &LayerPanel::OnContext, this);
    list->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &LayerPanel::OnRenameLayer, this);
    if (addBtn)
        addBtn->Bind(wxEVT_BUTTON, &LayerPanel::OnAddLayer, this);
    if (delBtn)
        delBtn->Bind(wxEVT_BUTTON, &LayerPanel::OnDeleteLayer, this);

    UpdateActions();
    if (populationPolicy == gui::InitialPopulationPolicy::Immediate)
        ReloadLayers();
}

// Returns the globally registered layer panel instance.
LayerPanel *LayerPanel::Instance() { return s_instance; }

// Stores the globally registered layer panel instance.
void LayerPanel::SetInstance(LayerPanel *p) { s_instance = p; }

// Rebuilds the visible layer rows from the current scene and visibility state.
void LayerPanel::ReloadLayers() {
  if (!list)
    return;
  wxEventBlocker selectionBlocker(list, wxEVT_DATAVIEW_SELECTION_CHANGED);
  const auto selected = SelectedLayers();
  if (activeLayer) activeLayer->Clear();
  activeIds.clear();
  identityIndex.Clear();
  store->DeleteAllItems();

  auto &scene = (*configManager).GetScene();
  const auto flags = configManager->GetSceneAccessFlags();
  layerdomain::CreationLayer(*configManager);
  int idx = 0;
  auto addRow = [&](const layerdomain::LayerEntry &entry) {
    const access::OrganizationReference scope{access::OrganizationKind::Layer, entry.uuid};
    const bool vis = !flags.hidden.contains(scope);
    wxVector<wxVariant> cols;
    cols.push_back(wxVariant(vis));
    cols.push_back(wxVariant(wxtext::FromUtf8(entry.name)));
    wxBitmap bmp(16, 16);
    wxColour c;
    if (!entry.color.empty())
      c.Set(wxtext::FromUtf8(entry.color));
    else
      c.Set(128, 128, 128);
    wxMemoryDC dc(bmp);
    dc.SetBrush(wxBrush(c));
    dc.SetPen(*wxBLACK_PEN);
    dc.DrawRectangle(0, 0, 16, 16);
    dc.SelectObject(wxNullBitmap);
    wxDataViewIconText icon("", bmp);
    cols.push_back(wxVariant(icon));
    cols.push_back(wxVariant(!flags.locked.contains(scope)));
    const auto key = nextRowKey++;
    store->AppendItem(cols, key);
    identityIndex.Add(key, entry.uuid);
    identityIndex.SetModelRow(key, idx);
    if (activeLayer) {
      activeLayer->Append(wxtext::FromUtf8(entry.name));
      activeIds.push_back(entry.uuid);
    }
    ++idx;
  };

  for (const auto &entry : layerdomain::EnumerateLayers(scene))
    addRow(entry);

  wxDataViewItemArray restored;
  for (int row = 0; row < idx; ++row)
    if (std::binary_search(selected.begin(), selected.end(), LayerUuidForRow(row)))
      restored.push_back(list->RowToItem(row));
  list->SetSelections(restored);
  RefreshAccessFlags();
}

// Returns the stable layer UUID bound to a visible row.
std::string LayerPanel::LayerUuidForRow(int row) const {
  if (!list || row < 0 || static_cast<unsigned>(row) >= list->GetItemCount())
    return {};
  return identityIndex.UuidForKey(gui::StableItemKey(*list, list->RowToItem(row)));
}

void LayerPanel::SyncActiveLayer() {
    if (!activeLayer) return;
    const auto it = std::ranges::find(activeIds, configManager->GetCurrentLayer());
    activeLayer->SetSelection(it == activeIds.end() ? wxNOT_FOUND : int(it - activeIds.begin()));
}

void LayerPanel::RefreshAccessFlags() {
    SyncActiveLayer();
    const auto flags = configManager->GetSceneAccessFlags();
    const auto muted = gui::MutedAccessColour(list->GetForegroundColour(),
                                             list->GetBackgroundColour());
    wxEventBlocker blocker(list, wxEVT_DATAVIEW_ITEM_VALUE_CHANGED);
    for (unsigned row = 0; row < list->GetItemCount(); ++row) {
        const auto uuid = LayerUuidForRow(static_cast<int>(row));
        if (uuid.empty())
            continue;
        const access::OrganizationReference scope{access::OrganizationKind::Layer, uuid};
        const bool visible = !flags.hidden.contains(scope);
        const bool editable = !flags.locked.contains(scope);
        const auto update = [&](LayerColumn field, bool value) {
            const auto column = ColumnIndex(field);
            if (list->GetToggleValue(row, column) != value)
                list->SetValue(wxVariant(value), row, column);
        };
        update(LayerColumn::Visible, visible);
        update(LayerColumn::Editable, editable);
        const auto name = ColumnIndex(LayerColumn::Layer);
        wxDataViewItemAttr attr;
        store->GetAttrByRow(row, name, attr);
        if ((!visible || !editable) && (!attr.HasColour() || attr.GetColour() != muted))
            store->SetCellTextColour(row, name, muted);
        else if (visible && editable && attr.HasColour())
            store->ClearCellTextColour(row, name);
    }
    UpdateActions();
}

bool LayerPanel::IsLayerLocked(const std::string &uuid) const {
    return configManager->GetSceneAccessFlags().locked.contains(
        {access::OrganizationKind::Layer, uuid});
}

void LayerPanel::SetLayerEditable(const std::string &uuid, bool editable) {
    const auto result = configManager->SetSceneAccess(
        access::OrganizationReference{access::OrganizationKind::Layer, uuid},
        editable ? access::Action::Unlock : access::Action::Lock);
    if (result != access::ChangeResult::Changed)
        RefreshAccessFlags();
}

void LayerPanel::SetLayerVisible(const std::string &uuid, bool visible) {
    if (!actions.menu) {
        const auto result = layerdomain::SetLayerVisibility(*configManager, uuid, visible);
        if (result.status == layerdomain::LayerStatus::Success)
            RefreshVisibleViewers();
        RefreshAccessFlags();
        return;
    }
    const auto result = configManager->SetSceneAccess(
        access::OrganizationReference{access::OrganizationKind::Layer, uuid},
        visible ? access::Action::Show : access::Action::Hide);
    if (result != access::ChangeResult::Changed)
        RefreshAccessFlags();
}

// Applies visibility or editability changes using the stable row identity.
void LayerPanel::OnAccessToggle(wxDataViewEvent &evt) {
    const auto modelColumn = ColumnUtils::ModelIndex(evt);
    if (modelColumn != ColumnIndex(LayerColumn::Visible) &&
        modelColumn != ColumnIndex(LayerColumn::Editable))
        return;
    int idx = static_cast<int>(list->ItemToRow(evt.GetItem()));
  if (idx == wxNOT_FOUND || idx < 0 ||
      idx >= static_cast<int>(list->GetItemCount()))
        return;
  const std::string uuid = LayerUuidForRow(idx);
    if (uuid.empty())
        return;
    const bool enable = !list->GetToggleValue(idx, modelColumn);
    if (modelColumn == ColumnIndex(LayerColumn::Editable))
        SetLayerEditable(uuid, enable);
    else
        SetLayerVisible(uuid, enable);
}

void LayerPanel::OnAccessHover(wxMouseEvent &event) {
    wxDataViewItem item;
    wxDataViewColumn *column = nullptr;
    list->HitTest(event.GetPosition(), item, column);
    wxString hint;
    if (item.IsOk() && column) {
        const auto field = static_cast<int>(column->GetModelColumn());
        const auto row = list->ItemToRow(item);
        if (row >= 0 && field == ColumnIndex(LayerColumn::Visible))
            hint = list->GetToggleValue(row, field) ? _("Hide layer") : _("Show layer");
        else if (row >= 0 && field == ColumnIndex(LayerColumn::Editable))
            hint = list->GetToggleValue(row, field) ? _("Lock layer") : _("Unlock layer");
    }
    if (list->GetToolTipText() != hint)
        list->SetToolTip(hint);
    event.Skip();
}

// Updates the current layer when the selected row changes.
std::vector<std::string> LayerPanel::SelectedLayers() const {
    wxDataViewItemArray items;
    list->GetSelections(items);
    std::vector<std::string> ids;
    for (const auto &item : items)
        ids.push_back(identityIndex.UuidForKey(gui::StableItemKey(*list, item)));
    std::ranges::sort(ids);
    return ids;
}

void LayerPanel::OnSelect(wxDataViewEvent &) {
    UpdateActions();
    const auto ids = SelectedLayers();
    if (ids.size() == 1 && !ids.front().empty() && !IsLayerLocked(ids.front()))
        layerdomain::SetCurrentLayer(*configManager, ids.front());
    SyncActiveLayer();
}

void LayerPanel::UpdateActions() {
    if (!actions.menu)
        return;
    const auto ids = SelectedLayers();
    const bool editable = !ids.empty() && std::ranges::all_of(ids, [&](const auto &uuid) {
        return configManager->GetScene().layers.contains(uuid) &&
               uuid != layerdomain::DefaultLayerUuid() && !IsLayerLocked(uuid);
    });
    actions.rename->Enable(editable && ids.size() == 1);
    actions.remove->Enable(editable);
    actions.menu->Enable();
}

void LayerPanel::OnContext(wxDataViewEvent &evt) {
    const auto row = list->ItemToRow(evt.GetItem());
    if (actions.menu)
        ShowActions(row);
    else
        EditLayerColor(row);
}

void LayerPanel::ShowActions(int row, bool fromButton) {
    const auto uuid = LayerUuidForRow(row);
    wxMenu menu;
    if (uuid.empty()) {
        gui::organization::AddSceneAccessActions(menu, *configManager,
            perastage::scene_access::OrganizationKind::Layer);
        PopupMenu(&menu, fromButton ? actions.menu->GetRect().GetBottomLeft() : wxDefaultPosition);
        return;
    }
    const auto generation = identityIndex.Generation();
    constexpr int summaryId = wxID_HIGHEST + 1;
    constexpr int colorId = wxID_HIGHEST + 2;
    menu.Append(summaryId, _("View Members..."));
    menu.Append(colorId, _("Layer Color"));
    const bool locked = IsLayerLocked(uuid);
    menu.Enable(colorId, !locked);
    const bool visible = list->GetToggleValue(row, ColumnIndex(LayerColumn::Visible));
    const auto visibleId = menu.Append(wxID_ANY, visible ? _("Hide layer") : _("Show layer"))->GetId();
    menu.Bind(wxEVT_MENU, [this, uuid, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            SetLayerVisible(uuid, !configManager->IsLayerVisible(uuid));
    }, visibleId);
    const auto editableId = menu.Append(wxID_ANY, locked ? _("Unlock layer") : _("Lock layer"))->GetId();
    menu.Bind(wxEVT_MENU, [this, uuid, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            SetLayerEditable(uuid, IsLayerLocked(uuid));
    }, editableId);
    menu.Bind(wxEVT_MENU, [this, uuid, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            gui::organization::ShowLayerMembers(*this, configManager->GetScene(), uuid);
    }, summaryId);
    menu.Bind(wxEVT_MENU, [this, row, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            EditLayerColor(row);
    }, colorId);
    gui::organization::AddSceneAccessActions(
        menu, *configManager, perastage::scene_access::OrganizationKind::Layer);
    PopupMenu(&menu, fromButton ? actions.menu->GetRect().GetBottomLeft() : wxDefaultPosition);
}

void LayerPanel::EditLayerColor(int idx) {
    if (idx == wxNOT_FOUND)
        return;
  const std::string uuid = LayerUuidForRow(static_cast<int>(idx));
    const auto generation = identityIndex.Generation();
    if (uuid.empty() || IsLayerLocked(uuid))
        return;
    const auto layerIt = (*configManager).GetScene().layers.find(uuid);
    if (layerIt == (*configManager).GetScene().layers.end())
        return;
    const std::string name = layerIt->second.name;
    wxColourData data;
    if (!layerIt->second.color.empty())
        data.SetColour(wxColour(wxtext::FromUtf8(layerIt->second.color)));
    wxColourDialog dlg(this, &data);
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || IsLayerLocked(uuid))
        return;
    wxColour col = dlg.GetColourData().GetColour();
  std::string hex = wxtext::ToUtf8(
      wxString::Format("#%02X%02X%02X", col.Red(), col.Green(), col.Blue()));
    auto result = layerdomain::SetLayerColor(*configManager, uuid, hex);
    if (result.status != layerdomain::LayerStatus::Success &&
        result.status != layerdomain::LayerStatus::NoChange) {
        wxMessageBox(wxtext::FromUtf8(result.message.empty() ? layerdomain::StatusMessage(result.status) : result.message),
                     _("Layer Color"), wxOK | wxICON_ERROR, this);
        return;
    }
    wxBitmap bmp(16,16);
    wxMemoryDC dc(bmp);
    dc.SetBrush(wxBrush(col));
    dc.SetPen(*wxBLACK_PEN);
    dc.DrawRectangle(0,0,16,16);
    dc.SelectObject(wxNullBitmap);
    wxDataViewIconText icon("", bmp);
    wxVariant vv(icon);
  list->SetValue(vv, idx, ColumnIndex(LayerColumn::Color));
    if (Viewer3DPanel::Instance()) {
        Viewer3DPanel::Instance()->SetLayerColor(name, hex);
        Viewer3DPanel::Instance()->Refresh();
    }
    if (Viewer2DPanel::Instance()) {
        Viewer2DPanel::Instance()->SetLayerColor(name, hex);
        Viewer2DPanel::Instance()->Refresh();
    }
}

// Adds a new named layer to the scene.
void LayerPanel::OnAddLayer(wxCommandEvent &) {
    wxTextEntryDialog dlg(this, _("Enter new layer name:"), _("Add Layer"));
    if (dlg.ShowModal() != wxID_OK)
        return;
    auto result = layerdomain::CreateLayer(*configManager, wxtext::ToUtf8(dlg.GetValue()));
    if (result.status != layerdomain::LayerStatus::Success &&
        result.status != layerdomain::LayerStatus::NoChange) {
        wxMessageBox(wxtext::FromUtf8(result.message.empty() ? layerdomain::StatusMessage(result.status) : result.message),
                     _("Add Layer"), wxOK | wxICON_ERROR, this);
        return;
    }
    ReloadLayers();
}

// Deletes the selected non-default layer and any contained elements when confirmed.
void LayerPanel::OnDeleteLayer(wxCommandEvent&)
{
    if (!list)
        return;
    const auto selected = SelectedLayers();
    if (selected.empty()) return;
    const std::unordered_set<std::string> layers(selected.begin(), selected.end());
    auto &scene = configManager->GetScene();
    wxString names;
    for (const auto &id : selected) {
        if (!scene.layers.contains(id) || id == layerdomain::DefaultLayerUuid() || IsLayerLocked(id))
            return;
        if (!names.empty()) names += ", ";
        names += wxtext::FromUtf8(layerdomain::PresentationName(scene, id));
    }
    const auto epoch = configManager->GetSceneEpoch();
    const auto revision = configManager->GetRenderRevision();
    const auto dimensionMetadata = configManager->GetValue(dimensions::kProjectKey);
    const auto annotations = dimensions::Read(dimensionMetadata);
    using namespace perastage::scene_identity;
    const auto belongsToLayer = [&](const auto &object) {
        return layers.contains(layerdomain::ResolveLayerReference(
                   scene, object.layerUuid.empty() ? object.layer : object.layerUuid));
    };
    std::unordered_set<std::string> fixtures, groups, objects, supports, trusses;
    std::vector<ObjectReference> targets;
    const auto collect = [&](const auto &container, ObjectKind kind, auto &ids) {
        for (const auto &[id, object] : container) {
            if (belongsToLayer(object)) {
                ids.insert(id);
                targets.push_back({kind, id});
            }
        }
    };
    collect(scene.fixtures, ObjectKind::Fixture, fixtures);
    collect(scene.groupObjects, ObjectKind::Group, groups);
    collect(scene.sceneObjects, ObjectKind::SceneObject, objects);
    collect(scene.supports, ObjectKind::Support, supports);
    collect(scene.trusses, ObjectKind::Truss, trusses);
    const auto count = targets.size() + std::ranges::count_if(annotations.records,
        [&](const auto &d) { return layers.contains(d.layerUuid); });
    if ((count || selected.size() > 1) &&
        wxMessageBox(wxString::Format(_("Delete %zu layers and %zu elements?\n%s"),
                     selected.size(), count, names), _("Delete Layer"),
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
        return;
    if (configManager->GetSceneEpoch() != epoch || configManager->GetRenderRevision() != revision ||
        configManager->GetValue(dimensions::kProjectKey) != dimensionMetadata ||
        selected != SelectedLayers() || std::ranges::any_of(selected, [&](const auto &id) {
            return !scene.layers.contains(id) || IsLayerLocked(id);
        })) return;
    const auto collectSurvivingChildren = [&](const auto &container, ObjectKind kind) {
        for (const auto &[id, object] : container)
            if (groups.contains(object.parentGroupUuid))
                targets.push_back({kind, id});
    };
    collectSurvivingChildren(scene.fixtures, ObjectKind::Fixture);
    collectSurvivingChildren(scene.groupObjects, ObjectKind::Group);
    collectSurvivingChildren(scene.sceneObjects, ObjectKind::SceneObject);
    collectSurvivingChildren(scene.supports, ObjectKind::Support);
    collectSurvivingChildren(scene.trusses, ObjectKind::Truss);
    const auto isRemovedChild = [&](const auto &child) {
        switch (child.type) {
        case MvrNodeType::Fixture: return fixtures.contains(child.uuid);
        case MvrNodeType::GroupObject: return groups.contains(child.uuid);
        case MvrNodeType::SceneObject: return objects.contains(child.uuid);
        case MvrNodeType::Support: return supports.contains(child.uuid);
        case MvrNodeType::Truss: return trusses.contains(child.uuid);
        default: return false;
        }
    };
    for (const auto &[id, group] : scene.groupObjects)
        if (std::ranges::any_of(group.children, isRemovedChild))
            targets.push_back({ObjectKind::Group, id});
    for (const auto &[id, support] : scene.supports)
        if (fixtures.contains(support.motorFixtureUuid))
            targets.push_back({ObjectKind::Support, id});
    for (const auto &[id, fixture] : scene.fixtures)
        if (objects.contains(fixture.focus))
            targets.push_back({ObjectKind::Fixture, id});
    if (!gui::organization::CheckTargetsEditable(*this, *configManager, targets, false))
        return;
    auto result = layerdomain::DeleteLayers(*configManager, selected);
    if (result.status != layerdomain::LayerStatus::Success) {
        wxMessageBox(wxtext::FromUtf8(result.message.empty() ? layerdomain::StatusMessage(result.status) : result.message),
                     _("Delete Layer"), wxOK | wxICON_ERROR, this);
        return;
    }

    ReloadLayers();
    if (auto *main = MainWindow::Instance()) {
        main->RefreshAfterPublishedSceneUpdate(true);
        return;
    }
    if (FixtureTablePanel::Instance())
        FixtureTablePanel::Instance()->ReloadData();
    if (TrussTablePanel::Instance())
        TrussTablePanel::Instance()->ReloadData();
    if (SceneObjectTablePanel::Instance())
        SceneObjectTablePanel::Instance()->ReloadData();
    if (SupportTablePanel::Instance())
        SupportTablePanel::Instance()->ReloadData();
    RefreshVisibleViewers();
}

// Renames the activated layer when the layer-name column is activated.
void LayerPanel::OnRenameLayer(wxDataViewEvent &evt) {
    if (!list)
        return;
    if (ColumnUtils::ModelIndex(evt) != ColumnIndex(LayerColumn::Layer)) {
        evt.Skip();
        return;
    }
    RenameLayer(list->ItemToRow(evt.GetItem()));
}

void LayerPanel::RenameLayer(int row) {
    const std::string uuid = LayerUuidForRow(row);
    auto &scene = (*configManager).GetScene();
    auto layerIt = scene.layers.find(uuid);
    if (uuid.empty() || layerIt == scene.layers.end() || IsLayerLocked(uuid))
        return;
    const auto generation = identityIndex.Generation();
    const std::string oldName = layerIt->second.name;
    if (uuid == layerdomain::DefaultLayerUuid()) {
        wxMessageBox(_("Cannot rename default layer."), _("Rename Layer"),
                     wxOK | wxICON_ERROR, this);
        return;
    }

    wxTextEntryDialog dlg(this, _("Enter new layer name:"), _("Rename Layer"), wxtext::FromUtf8(oldName));
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || IsLayerLocked(uuid))
        return;
    auto result = layerdomain::RenameLayer(*configManager, uuid, wxtext::ToUtf8(dlg.GetValue()));
    if (result.status == layerdomain::LayerStatus::NoChange)
        return;
    if (result.status != layerdomain::LayerStatus::Success) {
        wxMessageBox(wxtext::FromUtf8(result.message.empty() ? layerdomain::StatusMessage(result.status) : result.message),
                     _("Rename Layer"), wxOK | wxICON_ERROR, this);
        return;
    }

    ReloadLayers();
    if (FixtureTablePanel::Instance())
        FixtureTablePanel::Instance()->ReloadData();
    if (TrussTablePanel::Instance())
        TrussTablePanel::Instance()->ReloadData();
    if (SceneObjectTablePanel::Instance())
        SceneObjectTablePanel::Instance()->ReloadData();
    if (SupportTablePanel::Instance())
        SupportTablePanel::Instance()->ReloadData();
    RefreshVisibleViewers();
}
