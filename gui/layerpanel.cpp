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
    list = new wxDataViewListCtrl(this, wxID_ANY);
    constexpr auto schema = perastage::tables::Id::Layers;
    gui::scene_tables::AppendColumns(*list, schema, gui::scene_tables::Labels(schema), configurable);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    if (configurable)
        gui::scene_tables::AddTablePresentationControls(
            *sizer, *list, schema, GetDefaultGuiConfigServices().Preferences());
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

    list->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, &LayerPanel::OnCheck, this);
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
  identityIndex.Clear();
  list->DeleteAllItems();

  auto &scene = (*configManager).GetScene();
  auto hidden = (*configManager).GetHiddenLayers();
  std::string current = (*configManager).GetCurrentLayer();
  int idx = 0;
  int sel = -1;
  int defaultRow = -1;
  const auto defaultUuid = layerdomain::DefaultLayerUuid();

  auto addRow = [&](const layerdomain::LayerEntry &entry) {
    const bool vis = hidden.find(entry.uuid) == hidden.end();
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
    const auto key = nextRowKey++;
    list->AppendItem(cols, key);
    identityIndex.Add(key, entry.uuid);
    identityIndex.SetModelRow(key, idx);
    if (entry.uuid == current)
      sel = idx;
    if (entry.uuid == defaultUuid)
      defaultRow = idx;
    ++idx;
  };

  for (const auto &entry : layerdomain::EnumerateLayers(scene))
    addRow(entry);

  if (sel < 0)
    sel = defaultRow;
  if (sel >= 0) {
    list->SelectRow(sel);
    const std::string uuid = LayerUuidForRow(sel);
    if (!uuid.empty())
      layerdomain::SetCurrentLayer(*configManager, uuid);
  }
  UpdateActions();
}

// Returns the stable layer UUID bound to a visible row.
std::string LayerPanel::LayerUuidForRow(int row) const {
  if (!list || row < 0 || static_cast<unsigned>(row) >= list->GetItemCount())
    return {};
  return identityIndex.UuidForKey(gui::StableItemKey(*list, list->RowToItem(row)));
}

void LayerPanel::RefreshAccessFlags() {
    const auto hidden = configManager->GetHiddenLayers();
    wxEventBlocker blocker(list, wxEVT_DATAVIEW_ITEM_VALUE_CHANGED);
    for (unsigned row = 0; row < list->GetItemCount(); ++row) {
        const auto uuid = LayerUuidForRow(static_cast<int>(row));
        if (!uuid.empty())
            list->SetValue(wxVariant(!hidden.contains(uuid)), row,
                           ColumnIndex(LayerColumn::Visible));
    }
}

// Applies visibility checkbox changes to the hidden-layer set.
void LayerPanel::OnCheck(wxDataViewEvent &evt) {
    if (ColumnUtils::ModelIndex(evt) != ColumnIndex(LayerColumn::Visible))
        return;
    int idx = static_cast<int>(list->ItemToRow(evt.GetItem()));
  if (idx == wxNOT_FOUND || idx < 0 ||
      idx >= static_cast<int>(list->GetItemCount()))
        return;
  const std::string uuid = LayerUuidForRow(idx);
    if (uuid.empty())
        return;
    wxVariant v;
  list->GetValue(v, idx, ColumnIndex(LayerColumn::Visible));
    if (!actions.menu) {
        const auto result = layerdomain::SetLayerVisibility(*configManager, uuid, v.GetBool());
        if (result.status == layerdomain::LayerStatus::Success)
            RefreshVisibleViewers();
        return;
    }
    namespace access = perastage::scene_access;
    const auto result = configManager->SetSceneAccess(
        access::OrganizationReference{access::OrganizationKind::Layer, uuid},
        v.GetBool() ? access::Action::Show : access::Action::Hide);
    if (result != access::ChangeResult::Changed)
        RefreshAccessFlags();
}

// Updates the current layer when the selected row changes.
void LayerPanel::OnSelect(wxDataViewEvent &evt) {
    UpdateActions();
    unsigned int idx = list->ItemToRow(evt.GetItem());
    if (idx == wxNOT_FOUND)
        return;
  const std::string uuid = LayerUuidForRow(static_cast<int>(idx));
    if (!uuid.empty())
        layerdomain::SetCurrentLayer(*configManager, uuid);
}

void LayerPanel::UpdateActions() {
    if (!actions.menu)
        return;
    const auto uuid = LayerUuidForRow(list->GetSelectedRow());
    const bool exists = !uuid.empty() && configManager->GetScene().layers.contains(uuid);
    const bool editable = exists && uuid != layerdomain::DefaultLayerUuid();
    actions.rename->Enable(editable);
    actions.remove->Enable(editable);
    actions.menu->Enable(exists);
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
    if (uuid.empty())
        return;
    const auto generation = identityIndex.Generation();
    wxMenu menu;
    constexpr int summaryId = wxID_HIGHEST + 1;
    constexpr int colorId = wxID_HIGHEST + 2;
    menu.Append(summaryId, _("View Members..."));
    menu.Append(colorId, _("Layer Color"));
    menu.Bind(wxEVT_MENU, [this, uuid, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            gui::organization::ShowLayerMembers(*this, configManager->GetScene(), uuid);
    }, summaryId);
    menu.Bind(wxEVT_MENU, [this, row, generation](wxCommandEvent &) {
        if (identityIndex.Generation() == generation)
            EditLayerColor(row);
    }, colorId);
    if (fromButton) {
        constexpr int showAllId = wxID_HIGHEST + 3;
        constexpr int hideAllId = wxID_HIGHEST + 4;
        menu.AppendSeparator();
        menu.Append(showAllId, _("Show all layers"));
        menu.Append(hideAllId, _("Hide all layers"));
        const auto epoch = configManager->GetSceneEpoch();
        menu.Bind(wxEVT_MENU, [this, epoch, showAllId](wxCommandEvent &event) {
            namespace access = perastage::scene_access;
            if (configManager->GetSceneEpoch() == epoch)
                configManager->SetSceneAccess(access::OrganizationKind::Layer,
                    event.GetId() == showAllId ? access::Action::Show : access::Action::Hide);
        }, showAllId, hideAllId);
        gui::organization::AddSceneVisibilityActions(menu, *configManager);
    }
    PopupMenu(&menu, fromButton ? actions.menu->GetRect().GetBottomLeft() : wxDefaultPosition);
}

void LayerPanel::EditLayerColor(int idx) {
    if (idx == wxNOT_FOUND)
        return;
  const std::string uuid = LayerUuidForRow(static_cast<int>(idx));
    const auto generation = identityIndex.Generation();
    if (uuid.empty())
        return;
    const auto layerIt = (*configManager).GetScene().layers.find(uuid);
    if (layerIt == (*configManager).GetScene().layers.end())
        return;
    const std::string name = layerIt->second.name;
    wxColourData data;
    if (!layerIt->second.color.empty())
        data.SetColour(wxColour(wxtext::FromUtf8(layerIt->second.color)));
    wxColourDialog dlg(this, &data);
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation)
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
    int sel = list->GetSelectedRow();
    if (sel == wxNOT_FOUND)
        return;
    const std::string uuid = LayerUuidForRow(sel);
    auto &scene = (*configManager).GetScene();
    auto layerIt = scene.layers.find(uuid);
    if (uuid.empty() || layerIt == scene.layers.end()) {
        wxMessageBox(_("Layer no longer exists."), _("Delete Layer"), wxOK | wxICON_ERROR, this);
        return;
    }
    const std::string name = layerIt->second.name;
    if (uuid == layerdomain::DefaultLayerUuid())
    {
        wxMessageBox(_("Cannot delete default layer."), _("Delete Layer"), wxOK | wxICON_ERROR, this);
        return;
    }

    bool empty = true;
    auto contains = [&](const auto &container) {
        for (const auto &[u, obj] : container) {
            (void)u;
            if (obj.layerUuid == uuid)
                return true;
        }
        return false;
    };
    empty = !(contains(scene.fixtures) || contains(scene.trusses) ||
              contains(scene.sceneObjects) || contains(scene.supports) ||
              contains(scene.groupObjects));

    if (!empty)
    {
        int res = wxMessageBox(_("Layer is not empty. Delete all elements?"),
                               _("Delete Layer"), wxYES_NO | wxICON_WARNING, this);
        if (res != wxYES)
            return;
    }

    if (scene.layers.find(uuid) == scene.layers.end()) {
        wxMessageBox(_("Layer no longer exists."), _("Delete Layer"), wxOK | wxICON_ERROR, this);
        return;
    }
    auto result = layerdomain::DeleteLayer(*configManager, uuid);
    if (result.status != layerdomain::LayerStatus::Success) {
        wxMessageBox(wxtext::FromUtf8(result.message.empty() ? layerdomain::StatusMessage(result.status) : result.message),
                     _("Delete Layer"), wxOK | wxICON_ERROR, this);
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
    if (uuid.empty() || layerIt == scene.layers.end())
        return;
    const auto generation = identityIndex.Generation();
    const std::string oldName = layerIt->second.name;
    if (uuid == layerdomain::DefaultLayerUuid()) {
        wxMessageBox(_("Cannot rename default layer."), _("Rename Layer"),
                     wxOK | wxICON_ERROR, this);
        return;
    }

    wxTextEntryDialog dlg(this, _("Enter new layer name:"), _("Rename Layer"), wxtext::FromUtf8(oldName));
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation)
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
