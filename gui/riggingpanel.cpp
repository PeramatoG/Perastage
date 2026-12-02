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
#include "riggingpanel.h"
#include "localized_unit_labels.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "colorstore.h"
#include "columnutils.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "hoist_load_recalculation_prompt.h"
#include "hoist_weight_distribution.h"
#include "mainwindow.h"
#include "rigging_extra_weight_settings.h"
#include "hang_position_dialog.h"
#include <wx/choicdlg.h>
#include <wx/msgdlg.h>
#include "rigging_weight_validation.h"
#include "table_column_indices.h"
#include "units/unit_label_utils.h"
#include "units/units.h"

namespace {
using namespace perastage::organization;

using RiggingColumn = RiggingTableColumns::Column;

// Converts a rigging column to its stable model index.
constexpr int ColumnIndex(RiggingColumn column) {
  return TableColumnIndices::ToIndex(column);
}

float RoundUpToNextFiveKg(float valueKg) {
  constexpr float kFiveKgStep = 5.0f;
  constexpr float kSafetyMarginFactor = 0.05f;

  const float totalWithSafetyMargin = valueKg + (valueKg * kSafetyMarginFactor);
  return std::ceil(totalWithSafetyMargin / kFiveKgStep) * kFiveKgStep;
}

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

Units::WeightUnitSystem ResolveWeightUnitSystem() {
  auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  return Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system"));
}

wxString BuildRiggingTooltipForColumn(int modelColumn) {
  const auto column = TableColumnIndices::FromIndex<RiggingColumn>(modelColumn);
  if (!column)
    return wxString();
  switch (*column) {
  case RiggingColumn::FixtureWeight:
    return "Fixture weight includes zero or missing values in this position.";
  case RiggingColumn::TrussWeight:
    return "Truss weight includes zero or missing values in this position.";
  case RiggingColumn::SupportWeight:
    return _("Support weight includes zero or missing values in this position.");
  case RiggingColumn::ExtraWeight:
    return "Extra weight was auto-calculated and must be validated by the "
           "user.";
  case RiggingColumn::TotalWeight:
  case RiggingColumn::RoundedTotalWeight:
    return "Total weight includes values that need attention (missing weights "
           "or pending validation).";
  case RiggingColumn::Position:
  case RiggingColumn::Fixtures:
  case RiggingColumn::Trusses:
  case RiggingColumn::Supports:
  case RiggingColumn::Count:
    return wxString();
  }
  return wxString();
}

void SetTableAndChildTooltips(wxDataViewListCtrl *table,
                              const wxString &tooltip) {
  if (!table)
    return;

  table->SetToolTip(tooltip);
  wxWindowList &children = table->GetChildren();
  for (wxWindowList::compatibility_iterator it = children.GetFirst(); it;
       it = it->GetNext()) {
    if (wxWindow *child = it->GetData())
      child->SetToolTip(tooltip);
  }
}

wxPoint NormalizeMousePositionForTable(wxDataViewListCtrl *table,
                                       const wxMouseEvent &event) {
  wxPoint position = event.GetPosition();
  wxWindow *sourceWindow = dynamic_cast<wxWindow *>(event.GetEventObject());
  if (!table || !sourceWindow || sourceWindow == table)
    return position;

  return table->ScreenToClient(sourceWindow->ClientToScreen(position));
}

template <typename Owner>
void BindTableHoverEvents(wxDataViewListCtrl *table, Owner *owner,
                          void (Owner::*onMouseMove)(wxMouseEvent &),
                          void (Owner::*onMouseLeave)(wxMouseEvent &)) {
  if (!table || !owner)
    return;

  auto bindEvents = [&](wxWindow *window) {
    if (!window)
      return;
    window->Unbind(wxEVT_MOTION, onMouseMove, owner);
    window->Unbind(wxEVT_LEAVE_WINDOW, onMouseLeave, owner);
    window->Bind(wxEVT_MOTION, onMouseMove, owner);
    window->Bind(wxEVT_LEAVE_WINDOW, onMouseLeave, owner);
  };

  bindEvents(table);
  wxWindowList &children = table->GetChildren();
  for (wxWindowList::compatibility_iterator it = children.GetFirst(); it;
       it = it->GetNext()) {
    bindEvents(it->GetData());
  }
}
} // namespace

static RiggingPanel *s_instance = nullptr;

RiggingPanel::RiggingPanel(wxWindow *parent) : wxPanel(parent, wxID_ANY) {
  store = new ColorfulDataViewListStore();
  table =
      new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                 wxDV_ROW_LINES | wxDV_VERT_RULES);
  table->AssociateModel(store);
  store->DecRef();
  BindTableHoverEvents(table, this, &RiggingPanel::OnMouseMove,
                       &RiggingPanel::OnMouseLeave);
  table->CallAfter([this]() {
    BindTableHoverEvents(table, this, &RiggingPanel::OnMouseMove,
                         &RiggingPanel::OnMouseLeave);
  });
  table->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED,
              &RiggingPanel::OnItemValueChanged, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &RiggingPanel::OnItemActivated,
              this);
  table->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU,
              &RiggingPanel::OnItemContextMenu, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_EDITING_STARTED,
              &RiggingPanel::OnItemEditingStarted, this);
  table->Bind(wxEVT_DATAVIEW_ITEM_EDITING_DONE,
              &RiggingPanel::OnItemEditingDone, this);
  const auto weightUnit = ResolveWeightUnitSystem();
  const wxString weightSuffix =
      wxString::FromUTF8(Units::WeightUnitSuffix(weightUnit));
  table->AppendTextColumn(_("Position"), wxDATAVIEW_CELL_INERT,
                          wxCOL_WIDTH_AUTOSIZE, wxALIGN_LEFT,
                          wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(_("Fixtures"), wxDATAVIEW_CELL_INERT,
                          wxCOL_WIDTH_AUTOSIZE, wxALIGN_RIGHT,
                          wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(_("Trusses"), wxDATAVIEW_CELL_INERT,
                          wxCOL_WIDTH_AUTOSIZE, wxALIGN_RIGHT,
                          wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(_("Supports"), wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Fixture Weight"), weightSuffix),
                          wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Truss Weight"), weightSuffix),
                          wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Supports Weight"), weightSuffix),
                          wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Extra Weight"), weightSuffix),
                          wxDATAVIEW_CELL_EDITABLE, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Total Weight"), weightSuffix),
                          wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);
  table->AppendTextColumn(ui::LocalizedLabelWithUnit(_("Rounded Total Weight +5%"), weightSuffix),
                          wxDATAVIEW_CELL_INERT, wxCOL_WIDTH_AUTOSIZE,
                          wxALIGN_RIGHT, wxDATAVIEW_COL_RESIZABLE);

  ColumnUtils::EnforceMinColumnWidth(table);

  auto *sizer = new wxBoxSizer(wxVERTICAL);
  sizer->Add(table, 1, wxEXPAND | wxALL, 5);
  positionWarning_ = new wxStaticText(this, wxID_ANY,
      _("Some hang positions have unresolved references or extra weight. Affected totals are unavailable."));
  resolveExtraWeight_ = new wxButton(this, wxID_ANY, _("Resolve Extra Weight…"));
  resolveExtraWeight_->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { ResolveExtraWeight(); });
  sizer->Add(positionWarning_, 0, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(5));
  sizer->Add(resolveExtraWeight_, 0, wxALL, FromDIP(5));
  positionWarning_->Hide();
  resolveExtraWeight_->Hide();
  SetSizer(sizer);
}

RiggingPanel *RiggingPanel::Instance() { return s_instance; }

void RiggingPanel::SetInstance(RiggingPanel *panel) { s_instance = panel; }

namespace {
void AutoSizeColumns(wxDataViewListCtrl *table) {
  if (!table)
    return;

  const unsigned int columnCount = table->GetColumnCount();
  for (unsigned int i = 0; i < columnCount; ++i)
    table->GetColumn(i)->SetWidth(wxCOL_WIDTH_AUTOSIZE);
}
} // namespace

void RiggingPanel::RefreshData() {
  if (!table || !store)
    return;

  struct Totals {
    int fixtures = 0;
    int trusses = 0;
    int supports = 0;
    float fixtureWeight = 0.0f;
    float trussWeight = 0.0f;
    float supportWeight = 0.0f;
    float extraWeight = 0.0f;
    bool hasAutoUnvalidatedExtraWeight = false;
    bool hasZeroWeightFixture = false;
    bool hasZeroWeightTruss = false;
    bool hasZeroWeightSupport = false;
  };

  std::map<PositionKey, Totals> rows;
  const auto weightUnit = ResolveWeightUnitSystem();
  const wxString weightSuffix =
      wxString::FromUTF8(Units::WeightUnitSuffix(weightUnit));
  const auto setWeightTitle = [&](RiggingColumn field, const wxString &label) {
    if (auto *column = ColumnUtils::FindModelColumn(*table, ColumnIndex(field)))
      column->SetTitle(ui::LocalizedLabelWithUnit(label, weightSuffix));
  };
  setWeightTitle(RiggingColumn::FixtureWeight, _("Fixture Weight"));
  setWeightTitle(RiggingColumn::TrussWeight, _("Truss Weight"));
  setWeightTitle(RiggingColumn::SupportWeight, _("Supports Weight"));
  setWeightTitle(RiggingColumn::ExtraWeight, _("Extra Weight"));
  setWeightTitle(RiggingColumn::TotalWeight, _("Total Weight"));
  setWeightTitle(RiggingColumn::RoundedTotalWeight, _("Rounded Total Weight +5%"));
  auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto &scene = cfg.GetScene();
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
          cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const PositionIndex positions(scene);
  const auto resolved = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto incomplete = HoistWeightDistribution::UnresolvedLoadPositions(scene);
  positionWarning_->Show(!incomplete.empty() || !resolved.unresolved.empty());
  resolveExtraWeight_->Show(!resolved.unresolved.empty());
  Layout();
  for (const auto &[uuid, fixture] : scene.fixtures) {
    auto &entry = rows[positions.For(fixture)];
    entry.fixtures++;
    if (!gui::rigging::AccumulateValidPhysicalWeightKg(
            fixture.weightKg, entry.fixtureWeight))
      entry.hasZeroWeightFixture = true;
  }

  for (const auto &[uuid, truss] : scene.trusses) {
    auto &entry = rows[positions.For(truss)];
    entry.trusses++;
    if (!gui::rigging::AccumulateValidPhysicalWeightKg(truss.weightKg,
                                                       entry.trussWeight))
      entry.hasZeroWeightTruss = true;
  }

  for (const auto &[uuid, support] : scene.supports) {
    auto &entry = rows[positions.For(support)];
    entry.supports++;
    if (!gui::rigging::AccumulateValidPhysicalWeightKg(support.weightKg,
                                                       entry.supportWeight))
      entry.hasZeroWeightSupport = true;
  }

  for (const auto &[position, storageKey] : resolved.storageKeys) {
    const auto &entry = extraWeights.at(storageKey);
    auto &totals = rows[position];
    totals.extraWeight = entry.valueKg;
    totals.hasAutoUnvalidatedExtraWeight = entry.requiresValidation;
  }

  // Clear the custom store through one path so rows and colour attributes stay
  // synchronized.
  store->DeleteAllItems();
  rowPositions.clear();
  rowPositions.reserve(rows.size());
  for (const auto &[position, totals] : rows) {
    float totalWeight = totals.fixtureWeight + totals.trussWeight +
                        totals.supportWeight + totals.extraWeight;
    float roundedFivePercentIncrease = RoundUpToNextFiveKg(totalWeight);
    wxVector<wxVariant> row;
    row.push_back(gui::organization::PositionLabel(positions, position));
    row.push_back(wxString::Format("%d", totals.fixtures));
    row.push_back(wxString::Format("%d", totals.trusses));
    row.push_back(wxString::Format("%d", totals.supports));
    row.push_back(wxString::FromUTF8(Units::FormatWeightFromKilograms(
        totals.fixtureWeight, weightUnit, Units::ValueFormatContext::Table)));
    row.push_back(wxString::FromUTF8(Units::FormatWeightFromKilograms(
        totals.trussWeight, weightUnit, Units::ValueFormatContext::Table)));
    row.push_back(wxString::FromUTF8(Units::FormatWeightFromKilograms(
        totals.supportWeight, weightUnit, Units::ValueFormatContext::Table)));
    row.push_back(wxString::FromUTF8(Units::FormatWeightFromKilograms(
        totals.extraWeight, weightUnit, Units::ValueFormatContext::Table)));
    row.push_back(wxString::FromUTF8(Units::FormatWeightFromKilograms(
        totalWeight, weightUnit, Units::ValueFormatContext::Table)));
    row.push_back(wxString::FromUTF8(
        Units::FormatWeightFromKilograms(roundedFivePercentIncrease, weightUnit,
        Units::ValueFormatContext::Table)));
    unsigned int rowIndex = store->GetItemCount();
    store->AppendItem(row);
    rowPositions.push_back(position);

    const bool fixtureWeightZero = totals.hasZeroWeightFixture;
    const bool trussWeightZero = totals.hasZeroWeightTruss;
    const bool supportWeightZero = totals.hasZeroWeightSupport;

    if (fixtureWeightZero)
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::FixtureWeight), *wxRED);
    if (trussWeightZero)
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::TrussWeight), *wxRED);
    if (supportWeightZero)
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::SupportWeight), *wxRED);

    if (totals.hasAutoUnvalidatedExtraWeight)
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::ExtraWeight), *wxRED);

    if (fixtureWeightZero || trussWeightZero || supportWeightZero) {
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::TotalWeight), *wxRED);
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::RoundedTotalWeight), *wxRED);
    }
    if (totals.hasAutoUnvalidatedExtraWeight) {
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::TotalWeight), *wxRED);
      store->SetCellTextColour(
          rowIndex, ColumnIndex(RiggingColumn::RoundedTotalWeight), *wxRED);
    }
  }

  AutoSizeColumns(table);

  // Force a repaint so colour changes are visible immediately after the
  // refresh is triggered (e.g. after loading/importing data or editing
  // weights in the tables).
  table->Refresh();
}

void RiggingPanel::OnItemActivated(wxDataViewEvent &event) {
  if (!table) {
    event.Skip();
    return;
  }

  if (ColumnUtils::ModelIndex(event) != ColumnIndex(RiggingColumn::ExtraWeight)) {
    event.Skip();
    return;
  }

  if (auto *column = ColumnUtils::FindModelColumn(*table, ColumnIndex(RiggingColumn::ExtraWeight));
      column && event.GetItem().IsOk())
    table->EditItem(event.GetItem(), column);
  event.Skip();
}

void RiggingPanel::OnItemContextMenu(wxDataViewEvent &event) {
  if (!table) {
    event.Skip();
    return;
  }

  const wxDataViewItem item = event.GetItem();
  const int column = ColumnUtils::ModelIndex(event);
  if (!item.IsOk() || column != ColumnIndex(RiggingColumn::ExtraWeight)) {
    event.Skip();
    return;
  }

  if (auto *target = ColumnUtils::FindModelColumn(*table, column))
    table->EditItem(item, target);
  event.Skip();
}

void RiggingPanel::OnItemEditingStarted(wxDataViewEvent &event) {
  if (ColumnUtils::ModelIndex(event) == ColumnIndex(RiggingColumn::ExtraWeight) &&
      !shortcutsTemporarilyDisabled) {
    if (MainWindow::Instance()) {
      MainWindow::Instance()->EnableShortcuts(false);
      shortcutsTemporarilyDisabled = true;
    }
  }
  event.Skip();
}

void RiggingPanel::OnItemEditingDone(wxDataViewEvent &event) {
  if (ColumnUtils::ModelIndex(event) == ColumnIndex(RiggingColumn::ExtraWeight) &&
      shortcutsTemporarilyDisabled) {
    if (MainWindow::Instance())
      MainWindow::Instance()->EnableShortcuts(true);
    shortcutsTemporarilyDisabled = false;
  }
  event.Skip();
}

void RiggingPanel::OnItemValueChanged(wxDataViewEvent &event) {
  if (!table)
    return;

  const int editedColumn = ColumnUtils::ModelIndex(event);
  if (editedColumn != ColumnIndex(RiggingColumn::ExtraWeight))
    return;

  const int row = static_cast<int>(table->ItemToRow(event.GetItem()));
  if (row < 0 || static_cast<size_t>(row) >= rowPositions.size())
    return;

  const auto weightUnit = ResolveWeightUnitSystem();
  const wxString rawValue = table->GetTextValue(
      static_cast<unsigned int>(row), ColumnIndex(RiggingColumn::ExtraWeight));
  const auto parsedKg =
      Units::ParseWeightToKilograms(std::string(rawValue.ToUTF8()), weightUnit);
  if (!parsedKg.has_value()) {
    RefreshData();
    return;
  }

  auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto position = rowPositions[static_cast<size_t>(row)];
  const auto resolved = RiggingExtraWeightSettings::ResolveEntries(cfg.GetScene(), extraWeights);
  if (!SafeForAutomaticLoads(position) || resolved.blocked.contains(position)) {
    RefreshData();
    return;
  }
  const float valueKg = static_cast<float>(*parsedKg);
  const auto old = resolved.kilograms.find(position);
  const auto storageKey = resolved.storageKeys.find(position);
  const bool needsValidation = storageKey != resolved.storageKeys.end() &&
      extraWeights.at(storageKey->second).requiresValidation;
  if (!needsValidation && Units::NearlyEqualWeightKilograms(
        valueKg, old == resolved.kilograms.end() ? 0.0f : old->second, 0.0001)) {
    RefreshData();
    return;
  }
  const auto entry = Units::NearlyEqualWeightKilograms(valueKg, 0.0, 0.0001)
      ? std::nullopt : std::optional(RiggingExtraWeightSettings::Entry{valueKg, false});
  RiggingExtraWeightSettings::SetEntry(extraWeights, resolved, position, entry);
  cfg.PushUndoState("edit rigging extra weight");
  cfg.SetValue(RiggingExtraWeightSettings::ConfigKey(),
               RiggingExtraWeightSettings::SerializeEntries(extraWeights));
  HoistLoadRecalculationPrompt::PromptAndApply(cfg, this,
      HoistLoadRecalculationPrompt::PositionKeys{position});

  RefreshData();
}

void RiggingPanel::ResolveExtraWeight() {
  auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto epoch = cfg.GetSceneEpoch();
  const auto revision = cfg.GetRenderRevision();
  const auto current = [&] { return cfg.GetSceneEpoch() == epoch && cfg.GetRenderRevision() == revision; };
  const auto &scene = cfg.GetScene();
  auto entries = RiggingExtraWeightSettings::ParseEntries(cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto resolved = RiggingExtraWeightSettings::ResolveEntries(scene, entries);
  if (resolved.unresolved.empty())
    return;
  wxArrayString choices;
  for (const auto &name : resolved.unresolved) {
    const auto &entry = entries.at(name);
    choices.Add(wxString::Format(_("%s (%s)"), wxString::FromUTF8(name),
        wxString::FromUTF8(Units::FormatWeightFromKilograms(
          entry.valueKg, ResolveWeightUnitSystem(), Units::ValueFormatContext::Table))));
  }
  wxSingleChoiceDialog original(this, _("Choose the extra weight to resolve"),
                                 _("Resolve Extra Weight"), choices);
  if (original.ShowModal() != wxID_OK || !current() || original.GetSelection() == wxNOT_FOUND)
    return;
  const auto &id = resolved.unresolved[original.GetSelection()];
  auto entry = entries.at(id);
  entries.erase(id);
  const auto withoutOriginal = RiggingExtraWeightSettings::ResolveEntries(scene, entries);

  const PositionIndex positions(scene);
  std::vector<PositionKey> keys{{}};
  for (const auto &[uuid, name] : scene.positions)
    keys.push_back({PositionState::Resolved, uuid});
  std::sort(keys.begin() + 1, keys.end(), [&](const auto &lhs, const auto &rhs) {
    return positions.Label(lhs) < positions.Label(rhs);
  });
  choices.Clear();
  for (const auto &key : keys)
    choices.Add(gui::organization::PositionLabel(positions, key));
  choices.Add(_("Delete this extra weight record…"));
  wxSingleChoiceDialog destination(this, _("Choose the hang position for this extra weight"),
                                    _("Resolve Extra Weight"), choices);
  if (destination.ShowModal() != wxID_OK || !current() || destination.GetSelection() == wxNOT_FOUND)
    return;
  const auto index = static_cast<std::size_t>(destination.GetSelection());
  if (index == keys.size()) {
    if (wxMessageBox(_("Delete this extra weight record?"), _("Resolve Extra Weight"),
                     wxYES_NO | wxNO_DEFAULT, this) != wxYES || !current())
      return;
  } else {
    const auto &key = keys[index];
    if (withoutOriginal.kilograms.contains(key) || withoutOriginal.blocked.contains(key)) {
      wxMessageBox(_("The destination already has an extra weight record."), _("Resolve Extra Weight"),
                   wxOK | wxICON_INFORMATION, this);
      return;
    }
    RiggingExtraWeightSettings::SetEntry(entries, withoutOriginal, key, entry);
  }
  cfg.PushUndoState("resolve rigging extra weight");
  cfg.SetValue(RiggingExtraWeightSettings::ConfigKey(), RiggingExtraWeightSettings::SerializeEntries(entries));
  if (index < keys.size())
    HoistLoadRecalculationPrompt::PromptAndApply(cfg, this,
        HoistLoadRecalculationPrompt::PositionKeys{keys[index]});
  RefreshData();
}

void RiggingPanel::OnMouseMove(wxMouseEvent &event) {
  UpdateHoverTooltip(NormalizeMousePositionForTable(table, event));
  event.Skip();
}

void RiggingPanel::OnMouseLeave(wxMouseEvent &event) {
  if (!activeHoverTooltip.IsEmpty()) {
    SetTableAndChildTooltips(table, wxString());
    activeHoverTooltip.clear();
  }
  event.Skip();
}

void RiggingPanel::UpdateHoverTooltip(const wxPoint &position) {
  wxDataViewItem item;
  wxDataViewColumn *column = nullptr;
  table->HitTest(position, item, column);

  wxString tooltip;
  if (item.IsOk() && column) {
    int row = table->ItemToRow(item);
    int modelColumn = column->GetModelColumn();
    if (IsRedCell(store, row, modelColumn))
      tooltip = BuildRiggingTooltipForColumn(modelColumn);
  }

  if (tooltip == activeHoverTooltip)
    return;

  SetTableAndChildTooltips(table, tooltip);
  activeHoverTooltip = tooltip;
}
