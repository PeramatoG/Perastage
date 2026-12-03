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
#include "supporttablepanel.h"
#include "dataview_deferred_selection_guard.h"
#include "dataview_sort_profiles.h"
#include "table_presentation_controls.h"
#include "scene_table_properties.h"
#include "localized_unit_labels.h"
#include "colorfulrenderers.h"
#include "columnutils.h"
#include "dataview_item_identity.h"
#include "configmanager.h"
#include "dataview_edit_commit.h"
#include "dummyprofilelibrary.h"
#include "editable_focus_utils.h"
#include "guiconfigservices.h"
#include "hang_position_dialog.h"
#include "hoist_load_recalculation_prompt.h"
#include "supporttable/support_table_edit_service.h"
#include "hoist_weight_distribution.h"
#include "layerpanel.h"
#include "table_transform_edit.h"
#include "scene_grouping.h"
#include "scene_navigator_actions.h"
#include "scene_node_operations.h"
#include "scene_view_refresh.h"
#include "riggingpanel.h"
#include "rigging_extra_weight_settings.h"
#include "selection_origin_token.h"
#include "stringutils.h"
#include "summarypanel.h"
#include "support.h"
#include "table_column_indices.h"
#include "units/unit_label_utils.h"
#include "units/units.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <optional>
#include <wx/aui/aui.h>
#include <wx/choicdlg.h>
#include <wx/notebook.h>
#include <wx/version.h>
#include <wx/wupdlock.h> // freeze/thaw UI during batch edits
static SupportTablePanel *s_instance = nullptr;
namespace {

using SupportColumn = SupportTableColumns::Column;

// Converts a support column to its stable model index.
constexpr int ColumnIndex(SupportColumn column) {
  return TableColumnIndices::ToIndex(column);
}

// Checks whether a support column contains numeric data.
bool IsNumericColumn(SupportColumn column) {
  return TableColumnIndices::IsTransform(column) ||
         column == SupportColumn::ChainLength || column == SupportColumn::Capacity ||
         column == SupportColumn::Weight || column == SupportColumn::Load;
}

const wxString &DegreeSymbol() {
  static const wxString kDegreeSymbol = wxString::FromUTF8("\xC2\xB0");
  return kDegreeSymbol;
}

using namespace perastage::organization;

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

// Reports whether a hoist load is an explicit user-entered value.
bool HasManualLoad(const Support &support) {
  return support.loadSource == "Manual";
}

// Builds load input feedback for all supports in one scene pass.
ByPosition<bool> MissingLoadInputs(const MvrScene &scene, const PositionIndex &positions) {
  ByPosition<bool> missing;
  for (const auto &[uuid, fixture] : scene.fixtures)
    if (fixture.weightKg <= 0.0f)
      missing[positions.For(fixture)] = true;
  for (const auto &[uuid, truss] : scene.trusses)
    if (truss.weightKg <= 0.0f)
      missing[positions.For(truss)] = true;
  for (const auto &[uuid, support] : scene.supports)
    if (ResolveEffectiveSupportData(support).weightKg <= 0.0f)
      missing[positions.For(support)] = true;
  return missing;
}

// Recalculates selected automatic hoist loads from current rigging totals.
bool RecalculateAutomaticLoads(
    ConfigManager &cfg, const std::vector<std::string> &supportUuids) {
  MvrScene &scene = cfg.GetScene();
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto resolvedExtra = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto roundedTotals =
      HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(
          scene,
          resolvedExtra.kilograms, resolvedExtra.blocked);
  const PositionIndex positions(scene);
  PositionKeys affected;
  for (const auto &uuid : supportUuids) {
    const auto key = positions.For(scene.supports.at(uuid));
    if (const auto total = roundedTotals.find(key); total != roundedTotals.end() && total->second > 0.0f)
      affected.insert(key);
  }
  using namespace perastage::scene_identity;
  std::vector<ObjectReference> targets;
  for (const auto &[uuid, support] : scene.supports)
    if (!HasManualLoad(support) && affected.contains(positions.For(support)))
      targets.push_back({ObjectKind::Support, uuid});
  if (cfg.GetSceneAccessIndex().Validate(targets, false, false))
    return false;
  HoistWeightDistribution::ApplyForImportedSupports(scene, supportUuids,
                                                     roundedTotals);
  return true;
}

// Calculates automatic load values without changing the active scene.
std::unordered_map<std::string, float> CalculateAutomaticLoads(
    const ConfigManager &cfg, const std::vector<std::string> &supportUuids) {
  MvrScene scene = cfg.GetScene();
  for (const std::string &uuid : supportUuids) {
    auto supportIt = scene.supports.find(uuid);
    if (supportIt != scene.supports.end())
      supportIt->second.loadSource = "Auto";
  }
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  const auto resolvedExtra = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto roundedTotals =
      HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(
          scene,
          resolvedExtra.kilograms, resolvedExtra.blocked);
  HoistWeightDistribution::ApplyForImportedSupports(scene, supportUuids,
                                                     roundedTotals);

  const PositionIndex positions(scene);
  std::unordered_map<std::string, float> result;
  for (const std::string &uuid : supportUuids) {
    auto supportIt = scene.supports.find(uuid);
    if (supportIt != scene.supports.end() &&
        roundedTotals.contains(positions.For(supportIt->second)))
      result[uuid] = supportIt->second.loadKg;
  }
  return result;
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

class LoadEditDialog final : public wxDialog {
public:
  // Builds a load editor that can insert the calculated automatic value.
  LoadEditDialog(wxWindow *parent, const wxString &title,
                 const wxString &currentValue,
                 const wxString &automaticValue, bool automaticAvailable)
      : wxDialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize,
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
        automaticValue(automaticValue) {
    auto *rootSizer = new wxBoxSizer(wxVERTICAL);
    valueCtrl = new wxTextCtrl(this, wxID_ANY, currentValue);
    rootSizer->Add(valueCtrl, 0, wxEXPAND | wxALL, 10);

    auto *buttonSizer = new wxBoxSizer(wxHORIZONTAL);
    auto *recalculateButton =
        new wxButton(this, wxID_ANY, _("Use automatic value"));
    recalculateButton->Enable(automaticAvailable);
    if (!automaticAvailable)
      recalculateButton->SetToolTip(_("Automatic load is unavailable for this hang position."));
    buttonSizer->Add(recalculateButton, 0, wxRIGHT, 8);
    buttonSizer->AddStretchSpacer();
    auto *okButton = new wxButton(this, wxID_OK);
    buttonSizer->Add(okButton, 0, wxRIGHT, 8);
    buttonSizer->Add(new wxButton(this, wxID_CANCEL), 0);
    rootSizer->Add(buttonSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    recalculateButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      valueCtrl->SetValue(this->automaticValue);
      valueCtrl->SetFocus();
      valueCtrl->SelectAll();
    });
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      EndModal(wxID_OK);
    }, wxID_OK);

    SetSizerAndFit(rootSizer);
    okButton->SetDefault();
    valueCtrl->SetFocus();
    valueCtrl->SelectAll();
  }

  // Returns the edited load text.
  wxString GetValue() const { return valueCtrl->GetValue(); }

private:
  wxTextCtrl *valueCtrl = nullptr;
  wxString automaticValue;
};

bool IsNumChar(char c) {
  return std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == '-' ||
         c == '+';
}

// Resolves preset defaults for displaying effective support values.
std::optional<HoistPresetDefaults> FindPresetDefaults(const Support &support) {
  std::optional<DummyHoistProfile> profile;
  if (!support.dummyProfileId.empty())
    profile = DummyProfileLibrary::FindById(support.dummyProfileId);
  if (!profile.has_value() && !support.dummyPreset.empty())
    profile = DummyProfileLibrary::FindByDisplayName(support.dummyPreset);
  if (!profile.has_value())
    return std::nullopt;

  HoistPresetDefaults defaults;
  defaults.motorName = profile->motorName;
  defaults.motorManufacturer = profile->motorManufacturer;
  defaults.motorModel = profile->motorModel;
  defaults.capacityKg = profile->capacityKg;
  defaults.weightKg = profile->weightKg;
  defaults.hoistFunction = profile->hoistFunction;
  return defaults;
}

// Resolves linked fixture defaults for displaying effective support values.
std::optional<HoistFixtureDefaults>
FindFixtureDefaults(const MvrScene &scene, const Support &support) {
  if (support.motorFixtureUuid.empty())
    return std::nullopt;
  const auto it = scene.fixtures.find(support.motorFixtureUuid);
  if (it == scene.fixtures.end())
    return std::nullopt;
  return BuildHoistFixtureDefaults(it->second);
}

wxArrayString BuildDummyPresetChoices() {
  wxArrayString choices;
  choices.push_back("");
  const auto profiles = DummyProfileLibrary::LoadProfiles();
  for (const auto &profile : profiles)
    choices.push_back(wxString::FromUTF8(profile.displayName));
  return choices;
}

std::string ResolveDummyProfileDisplayName(const Support &support) {
  if (!support.dummyProfileId.empty()) {
    const auto profile = DummyProfileLibrary::FindById(support.dummyProfileId);
    if (profile.has_value())
      return profile->displayName;
  }
  return support.dummyPreset;
}

RangeParts SplitRangeParts(const wxString &value) {
  std::string lower = value.Lower().ToStdString();
  std::string normalized;
  normalized.reserve(lower.size() + 4);
  bool usedSeparator = false;
  bool trailingSeparator = false;
  for (size_t i = 0; i < lower.size();) {
    if (lower.compare(i, 4, "thru") == 0) {
      normalized.push_back(' ');
      usedSeparator = true;
      trailingSeparator = true;
      i += 4;
      continue;
    }
    if (lower[i] == 't') {
      char prev = (i > 0) ? lower[i - 1] : '\0';
      char next = (i + 1 < lower.size()) ? lower[i + 1] : '\0';
      bool standalone =
          (i == 0 || std::isspace(static_cast<unsigned char>(prev))) &&
          (i + 1 >= lower.size() ||
           std::isspace(static_cast<unsigned char>(next)));
      if (standalone || IsNumChar(prev) || IsNumChar(next)) {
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
  for (const auto &part : rawParts)
    if (!part.IsEmpty())
      parts.push_back(part);
  return {parts, usedSeparator, trailingSeparator};
}
} // namespace

// Initializes the support table controls and optionally populates scene rows.
SupportTablePanel::SupportTablePanel(
    wxWindow *parent, IGuiConfigServices *services,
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
  const wxColour selectionBackground(0, 255, 255);
  const wxColour selectionForeground(0, 0, 0);
  store->SetSelectionColours(selectionBackground, selectionForeground);
  table->Bind(wxEVT_LEFT_DOWN, &SupportTablePanel::OnLeftDown, this);
  table->Bind(wxEVT_LEFT_UP, &SupportTablePanel::OnLeftUp, this);
  BindTableHoverEvents(table, this, &SupportTablePanel::OnMouseMove,
                       &SupportTablePanel::OnMouseLeave);
  table->CallAfter([this]() {
    BindTableHoverEvents(table, this, &SupportTablePanel::OnMouseMove,
                         &SupportTablePanel::OnMouseLeave);
  });
  table->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED,
              &SupportTablePanel::OnSelectionChanged, this);

  table->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &SupportTablePanel::OnContextMenu,
              this);
  table->Bind(wxEVT_DATAVIEW_COLUMN_SORTED, &SupportTablePanel::OnColumnSorted,
              this);

  Bind(wxEVT_MOUSE_CAPTURE_LOST, &SupportTablePanel::OnCaptureLost, this);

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
      perastage::tables::Id::Supports, guiConfigServices->Preferences(), [this] {
        deferredSelectionGuard->Cancel();
        dragSelecting = false;
        mouseCapture.Release("row-selection");
      });
  if (populationPolicy == gui::InitialPopulationPolicy::Immediate)
    ReloadData();

  sizer->Add(table, 1, wxEXPAND | wxALL, 5);
  SetSizer(sizer);
}

// Releases table resources and detaches the support pane from AUI layout
// management.
SupportTablePanel::~SupportTablePanel() {
  if (mouseCapture.IsOwned())
    mouseCapture.Release("destructor");
  if (wxAuiManager *manager = wxAuiManager::GetManager(this))
    manager->DetachPane(this);
  if (s_instance == this)
    s_instance = nullptr;
  store = nullptr;
}

void SupportTablePanel::InitializeTable() {
  const auto distanceUnit = ResolveDistanceUnitSystem();
  const auto weightUnit = ResolveWeightUnitSystem();
  columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Supports, distanceUnit, weightUnit);
  gui::scene_tables::AppendColumns(*table, perastage::tables::Id::Supports, columnLabels, true);
  DataViewSortProfiles::ConfigureSupport(*store);
}

void SupportTablePanel::ReloadData() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
  const auto distanceUnit = ResolveDistanceUnitSystem();
  const auto weightUnit = ResolveWeightUnitSystem();
  columnLabels = gui::scene_tables::Labels(perastage::tables::Id::Supports, distanceUnit, weightUnit);
  ColumnUtils::SetModelTitles(*table, columnLabels);

  wxEventBlocker selectionBlocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  identityIndex.Clear();

  store->DeleteAllItems();
  rowUuids.clear();
  rowLoadStates.clear();
  unavailableAutomaticLoads.clear();
  loadStateByKey.clear();

  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
  MvrScene &scene = cfg.GetScene();
  auto &supports = scene.supports;
  std::vector<std::string> missingAutomaticLoadUuids;
  for (const auto &[uuid, support] : supports) {
    if (!HasManualLoad(support) && support.loadKg <= 0.0f)
      missingAutomaticLoadUuids.push_back(uuid);
  }
  if (!missingAutomaticLoadUuids.empty() &&
      !RecalculateAutomaticLoads(cfg, missingAutomaticLoadUuids))
    unavailableAutomaticLoads.insert(missingAutomaticLoadUuids.begin(), missingAutomaticLoadUuids.end());
  const auto extraWeights = RiggingExtraWeightSettings::ParseEntries(
      cfg.GetValue(
          RiggingExtraWeightSettings::ConfigKey()));
  const PositionIndex positions(scene);
  const auto resolvedExtra = RiggingExtraWeightSettings::ResolveEntries(scene, extraWeights);
  const auto incomplete = HoistWeightDistribution::UnresolvedLoadPositions(scene);
  const auto missingInputs = MissingLoadInputs(scene, positions);


  std::vector<std::pair<std::string, Support *>> sorted;
  sorted.reserve(supports.size());
  for (auto &[uuid, support] : supports)
    sorted.emplace_back(uuid, &support);

  std::sort(sorted.begin(), sorted.end(), [](const auto &A, const auto &B) {
    const Support *a = A.second;
    const Support *b = B.second;
    if (a->layer != b->layer)
      return StringUtils::NaturalLess(a->layer, b->layer);
    if (a->positionName != b->positionName)
      return StringUtils::NaturalLess(a->positionName, b->positionName);
    return StringUtils::NaturalLess(a->name, b->name);
  });

  int supportId = 1;
  for (const auto &pair : sorted) {
    const std::string &uuid = pair.first;
    Support support = *pair.second;
    wxVector<wxVariant> row;

    row.push_back(wxVariant(supportId));
    const auto cells = gui::scene_tables::FormatCommonCells(
        perastage::query::ProjectRow(support), distanceUnit);
    const wxString &name = cells.name;
    wxString type = wxString::FromUTF8(support.function);
    support.hoistDataSource = NormalizeHoistDataSource(support.hoistDataSource);
    support.motorNameSource = ResolveHoistFieldDataSource(
        support.motorNameSource, support.hoistDataSource);
    support.motorManufacturerSource = ResolveHoistFieldDataSource(
        support.motorManufacturerSource, support.hoistDataSource);
    support.motorModelSource = ResolveHoistFieldDataSource(
        support.motorModelSource, support.hoistDataSource);
    support.capacitySource = ResolveHoistFieldDataSource(
        support.capacitySource, support.hoistDataSource);
    support.weightSource = ResolveHoistFieldDataSource(support.weightSource,
                                                       support.hoistDataSource);
    support.hoistFunctionSource = ResolveHoistFieldDataSource(
        support.hoistFunctionSource, support.hoistDataSource);
    const auto effective =
        ResolveEffectiveSupportData(support, FindPresetDefaults(support),
                                    FindFixtureDefaults(scene, support));
    support.hoistFunction = NormalizeHoistFunction(support.hoistFunction);
    wxString hoistFunction = wxString::FromUTF8(effective.hoistFunction);
    wxString motorName = wxString::FromUTF8(effective.motorName);
    wxString dummyPreset =
        wxString::FromUTF8(ResolveDummyProfileDisplayName(support));
    wxString layer = support.layerUuid == layerdomain::DefaultLayerUuid()
                         ? wxString()
                         : wxString::FromUTF8(support.layer);
    const auto positionKey = positions.For(support);
    const wxString posName = positionKey.state == perastage::organization::PositionState::Unassigned
        ? wxString{} : gui::organization::PositionLabel(positions, positionKey);

    const auto &[posX, posY, posZ] = cells.position;

    auto euler = MatrixUtils::MatrixToEuler(support.transform);
    wxString roll = gui::FormatTableAngle(euler[2]) + DegreeSymbol();
    wxString pitch = gui::FormatTableAngle(euler[1]) + DegreeSymbol();
    wxString yaw = gui::FormatTableAngle(euler[0]) + DegreeSymbol();

    wxString chainLen = wxString::Format("%.2f", support.chainLength);
    wxString capacity = wxString::FromUTF8(Units::FormatWeightFromKilograms(
        effective.capacityKg, weightUnit, Units::ValueFormatContext::Table));
    wxString weight = wxString::FromUTF8(Units::FormatWeightFromKilograms(
        effective.weightKg, weightUnit, Units::ValueFormatContext::Table));
    wxString load = wxString::FromUTF8(Units::FormatWeightFromKilograms(
        support.loadKg, weightUnit, Units::ValueFormatContext::Table));
    if (unavailableAutomaticLoads.contains(uuid))
      load = _("Unavailable");
    const auto loadState =
        HoistLoadLimitUtils::Evaluate(support.loadKg, effective.capacityKg);

    row.push_back(name);
    row.push_back(type);
    row.push_back(hoistFunction);
    row.push_back(motorName);
    row.push_back(dummyPreset);
    row.push_back(layer);
    row.push_back(posName);
    row.push_back(posX);
    row.push_back(posY);
    row.push_back(posZ);
    row.push_back(roll);
    row.push_back(pitch);
    row.push_back(yaw);
    row.push_back(chainLen);
    row.push_back(capacity);
    row.push_back(weight);
    row.push_back(load);

    row.push_back(gui::organization::ReferenceLabel(scene,
        {perastage::organization::OrganizationKind::Class, support.classing}));
    row.push_back(gui::organization::ReferenceLabel(scene,
        {perastage::organization::OrganizationKind::Group, support.parentGroupUuid}));
    const wxUIntPtr rowKey = nextRowKey++;
    store->AppendItem(row, rowKey);
    const unsigned int rowIndex = static_cast<unsigned int>(rowUuids.size());
    const bool manualLoad = HasManualLoad(support);
    const auto position = positions.For(support);
    const auto stored = resolvedExtra.storageKeys.find(position);
    const bool unvalidatedExtraWeight = stored != resolvedExtra.storageKeys.end() &&
        extraWeights.at(stored->second).requiresValidation;
    const bool unresolved = incomplete.contains(position) || resolvedExtra.blocked.contains(position) ||
                            unavailableAutomaticLoads.contains(uuid);
    if (!manualLoad && unresolved)
      unavailableAutomaticLoads.insert(uuid);
    const bool missingLoadInputs = !manualLoad &&
        (missingInputs.contains(position) || unresolved || unvalidatedExtraWeight);
    if (HoistLoadLimitUtils::IsCritical(loadState) || manualLoad ||
        missingLoadInputs)
      store->SetCellTextColour(rowIndex, ColumnIndex(SupportColumn::Load),
                               *wxRED);
    else
      store->ClearCellTextColour(rowIndex, ColumnIndex(SupportColumn::Load));
    rowUuids.push_back(uuid);
    rowLoadStates.push_back(loadState);
    identityIndex.Add(rowKey, uuid, {});
    identityIndex.SetModelRow(rowKey, static_cast<unsigned>(rowUuids.size() - 1));
    rowUuids.back() = identityIndex.UuidForKey(rowKey);
    loadStateByKey[rowKey] = loadState;
    ++supportId;
  }

  RestoreTableSelection(cfg.GetSelectedSupports());
  if (LayerPanel::Instance())
    LayerPanel::Instance()->ReloadLayers();
  if (SummaryPanel::Instance())
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
  if (RiggingPanel::Instance())
    RiggingPanel::Instance()->RefreshData();
}

void SupportTablePanel::OnContextMenu(wxDataViewEvent &event) {
  const auto generation = identityIndex.Generation();
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyItemActivated(event.GetItem(), ColumnUtils::ModelIndex(event));
  wxDataViewItem item = event.GetItem();
  int col = ColumnUtils::ModelIndex(event);
  const auto namedColumn = TableColumnIndices::FromIndex<SupportColumn>(col);
  if (UuidForItem(item).empty() || !namedColumn ||
      static_cast<size_t>(col) >= columnLabels.size())
    return;

  // Freeze UI updates while performing bulk table modifications. Without
  // freezing, wxDataViewListCtrl repaints after each SetValue call and resort
  // operation, which can cause noticeable lag when editing many rows at once.
  // wxWindowUpdateLocker automatically calls Freeze() on the given window and
  // Thaw() when it goes out of scope, ensuring that the table redraw only once
  // after all modifications are complete.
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
      perastage::scene_identity::ObjectKind::Support, selectedUuids);
  if (!editAccess.Validate())
    return;


  int row = table->ItemToRow(item);
  if (row == wxNOT_FOUND)
    return;

  wxVariant current;
  table->GetValue(current, row, col);
  std::unordered_map<std::string, float> editedAutomaticLoads;
  if (*namedColumn == SupportColumn::Function) {
    wxArrayString choices;
    for (const auto &option : GetHoistFunctionOptions())
      choices.push_back(wxString::FromUTF8(option));
    choices.push_back(_("Other..."));

    wxSingleChoiceDialog sdlg(this, _("Select function"), _("Function"), choices);
    // With the following code:
    int selIdx = choices.Index(current.GetString());
    if (selIdx != wxNOT_FOUND)
        sdlg.SetSelection(selIdx);
    else
        sdlg.SetSelection(static_cast<int>(choices.size() - 1));
    if (sdlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;
    wxString sel = sdlg.GetStringSelection();
    if (sel == "Other...") {
      wxTextEntryDialog otherDlg(this, _("Enter function"), _("Function"),
                                 current.GetString());
      if (otherDlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
        return;
      sel = otherDlg.GetValue().Trim(true).Trim(false);
      if (sel.empty())
        return;
    }
    for (const auto &itSel : selections) {
      int r = table->ItemToRow(itSel);
      if (r != wxNOT_FOUND)
        table->SetValue(wxVariant(sel), r, col);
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

  if (*namedColumn == SupportColumn::DummyPreset) {
    ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
    const auto &supports = cfg.GetScene().supports;

    wxArrayString choices = BuildDummyPresetChoices();
    wxSingleChoiceDialog sdlg(this, _("Select dummy preset"), _("Dummy Preset"),
                              choices);
    if (sdlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;

    wxString sel = sdlg.GetStringSelection();
    bool updatedAnyRow = false;
    for (const auto &itSel : selections) {
      int r = table->ItemToRow(itSel);
      if (r == wxNOT_FOUND || static_cast<size_t>(r) >= rowUuids.size())
        continue;

      auto supportIt = supports.find(rowUuids[static_cast<size_t>(r)]);
      if (supportIt == supports.end())
        continue;
      if (!supportIt->second.motorFixtureUuid.empty())
        continue;

      table->SetValue(wxVariant(sel), r, col);
      updatedAnyRow = true;
    }

    if (!updatedAnyRow) {
      wxMessageBox(_("Dummy preset can only be assigned when there is no linked motor fixture."),
                   _("Dummy Preset"), wxOK | wxICON_INFORMATION, this);
      return;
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

  if (*namedColumn == SupportColumn::Layer) {
    auto layers = guiConfigServices->LegacyConfigManager().GetLayerNames();
    wxArrayString choices;
    for (const auto &n : layers)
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

  if (*namedColumn == SupportColumn::Group)
    return;

  if (*namedColumn == SupportColumn::Load) {
    const auto automaticLoads =
        CalculateAutomaticLoads(guiConfigServices->LegacyConfigManager(),
                                selectedUuids);
    wxString automaticValue = current.GetString();
    const std::string editedUuid = UuidForItem(item);
    auto automaticIt = automaticLoads.find(editedUuid);
    if (automaticIt != automaticLoads.end()) {
      automaticValue = wxString::FromUTF8(Units::FormatWeightFromKilograms(
          automaticIt->second, ResolveWeightUnitSystem(),
          Units::ValueFormatContext::Table));
    }
    LoadEditDialog loadDialog(this, columnLabels[col], current.GetString(),
                              automaticValue, automaticIt != automaticLoads.end());
    if (loadDialog.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;

    current = wxVariant(loadDialog.GetValue());
    editedAutomaticLoads = automaticLoads;
  }

  wxString value;
  if (*namedColumn == SupportColumn::Load) {
    value = current.GetString().Trim(true).Trim(false);
  } else if (*namedColumn == SupportColumn::HangPosition || *namedColumn == SupportColumn::Class) {
    using perastage::organization::OrganizationKind;
    gui::organization::EditTableAssignment(this, guiConfigServices->LegacyConfigManager(),
        *namedColumn == SupportColumn::Class ? OrganizationKind::Class : OrganizationKind::Position,
        perastage::scene_identity::ObjectKind::Support, selectedUuids, UuidForItem(item),
        [&] { return identityIndex.Generation() == generation; });
    return;
  } else {
    wxTextEntryDialog dlg(this, _("Edit value:"), columnLabels[col],
                          current.GetString());
    if (dlg.ShowModal() != wxID_OK || identityIndex.Generation() != generation || !editAccess.Validate())
      return;
    value = dlg.GetValue().Trim(true).Trim(false);
  }

  {
    auto &config = guiConfigServices->LegacyConfigManager();
    const auto edit = gui::scene_tables::EditPropertyCell(
        config, *table, identityIndex, selections, perastage::tables::Id::Supports,
        col, value, ResolveDistanceUnitSystem(), "edit support");
    using gui::scene_tables::CellEdit;
    if (edit.status == CellEdit::Changed) {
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

  const bool numericCol = IsNumericColumn(*namedColumn);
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
          out = wxString::Format(
              TableColumnIndices::IsPosition(*namedColumn) ? "%.3f" : "%.2f",
              newVal);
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
          out = wxString::Format(
              TableColumnIndices::IsPosition(*namedColumn) ? "%.3f" : "%.2f",
              val);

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

  RestoreTableSelection(selectedUuids);
  pendingAutomaticLoadByUuid.insert(editedAutomaticLoads.begin(),
                                    editedAutomaticLoads.end());

  UpdateSceneData(true, col);
  if (Viewer3DPanel::Instance()) {
    Viewer3DPanel::Instance()->UpdateScene();
    Viewer3DPanel::Instance()->Refresh();
  }
  if (Viewer2DPanel::Instance()) {
    Viewer2DPanel::Instance()->UpdateScene();
  }
}

// Begins drag selection with explicitly owned mouse capture.
void SupportTablePanel::OnLeftDown(wxMouseEvent &evt) {
  wxDataViewItem item;
  wxDataViewColumn *col;
  table->HitTest(evt.GetPosition(), item, col);
  const int row = item.IsOk() ? table->ItemToRow(item) : wxNOT_FOUND;
  if (row != wxNOT_FOUND && !dragSelecting) {
    rowDrag.Begin(row, identityIndex.Generation());
    dragSelecting = mouseCapture.TryAcquire("row-selection");
  }
  evt.Skip();
}

// Completes drag selection and balances its owned capture.
void SupportTablePanel::OnLeftUp(wxMouseEvent &evt) {
  if (dragSelecting) {
    dragSelecting = false;
    mouseCapture.Release("row-selection");
  }
  evt.Skip();
}

// Invalidates capture ownership before cancelling drag selection.
void SupportTablePanel::OnCaptureLost(wxMouseCaptureLostEvent &WXUNUSED(evt)) {
  mouseCapture.AbandonOnLoss("row-selection");
  dragSelecting = false;
}

void SupportTablePanel::OnMouseMove(wxMouseEvent &evt) {
  UpdateHoverTooltip(NormalizeMousePositionForTable(table, evt));

  if (!dragSelecting || !evt.Dragging()) {
    evt.Skip();
    return;
  }
  wxDataViewItem item;
  wxDataViewColumn *col;
  table->HitTest(NormalizeMousePositionForTable(table, evt), item, col);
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

void SupportTablePanel::OnMouseLeave(wxMouseEvent &evt) {
  if (!activeHoverTooltip.IsEmpty()) {
    SetTableAndChildTooltips(table, wxString());
    activeHoverTooltip.clear();
  }
  evt.Skip();
}

void SupportTablePanel::UpdateHoverTooltip(const wxPoint &position) {
  if (gui::IsEditableWidgetFocused(wxWindow::FindFocus()))
    return;

  wxDataViewItem item;
  wxDataViewColumn *column = nullptr;
  table->HitTest(position, item, column);

  wxString tooltip;
  if (item.IsOk() && column) {
    const int row = table->ItemToRow(item);
    const int modelColumn = ColumnUtils::ModelIndex(*table, column);
    if (modelColumn == ColumnIndex(SupportColumn::Class) ||
        modelColumn == ColumnIndex(SupportColumn::Group)) {
      tooltip = gui::organization::ReferenceDetails(guiConfigServices->LegacyConfigManager().GetScene(),
          {perastage::scene_identity::ObjectKind::Support, UuidForItem(item)},
          modelColumn == ColumnIndex(SupportColumn::Class) ? "class.reference" : "group.reference");
    } else if (modelColumn == ColumnIndex(SupportColumn::Load) &&
        IsRedCell(store, row, modelColumn) && row >= 0 &&
        static_cast<size_t>(row) < rowLoadStates.size()) {
      const std::string uuid = rowUuids[static_cast<size_t>(row)];
      const auto &scene = guiConfigServices->LegacyConfigManager().GetScene();
      auto supportIt = scene.supports.find(uuid);
      if (supportIt != scene.supports.end() &&
          HasManualLoad(supportIt->second)) {
        tooltip = "Load was entered manually.";
      } else if (unavailableAutomaticLoads.contains(uuid)) {
        tooltip = _("Automatic load is unavailable for this hang position.");
      } else {
        tooltip = wxString::FromUTF8(HoistLoadLimitUtils::TooltipForState(
            rowLoadStates[static_cast<size_t>(row)]));
        if (tooltip.empty())
          tooltip = "Automatic load uses weight data that requires review.";
      }
    }
  }

  if (tooltip == activeHoverTooltip)
    return;

  SetTableAndChildTooltips(table, tooltip);
  activeHoverTooltip = tooltip;
}

// Handles table selection events and defers transient single-click collapses.
void SupportTablePanel::OnSelectionChanged(wxDataViewEvent &evt) {
  if (deferredSelectionGuard && deferredSelectionGuard->HandleSelectionChanged())
    return;

  SyncSelectionFromTable();
  evt.Skip();
}

// Synchronizes selected table rows with the shared scene selection state.
void SupportTablePanel::SyncSelectionFromTable() {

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
  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
  if (uuids != cfg.GetSelectedSupports()) {
    cfg.PushUndoState("support selection");
    cfg.SetSelectedSupports(uuids);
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

void SupportTablePanel::UpdateSelectionHighlight() {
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

void SupportTablePanel::ApplyPositionValueUpdates(
    const std::vector<PositionValueUpdate> &updates) {
  if (!table)
    return;

  wxWindowUpdateLocker locker(table);
  for (const auto &update : updates) {
    const auto modelRow = identityIndex.ModelRowForUuid(update.uuid);
    if (!modelRow) continue;
    const int row = static_cast<int>(*modelRow);
    table->SetValue(wxVariant(wxString::FromUTF8(update.posX)), row,
                    ColumnIndex(SupportColumn::PositionX));
    table->SetValue(wxVariant(wxString::FromUTF8(update.posY)), row,
                    ColumnIndex(SupportColumn::PositionY));
    table->SetValue(wxVariant(wxString::FromUTF8(update.posZ)), row,
                    ColumnIndex(SupportColumn::PositionZ));
  }
}

// Persists edited support table values back into scene supports.
void SupportTablePanel::UpdateSceneData(bool logChanges, int editedColumn) {
  wxRecursionGuard guard(writingTableEdits);
  if (guard.IsInside()) return;
  const auto generation = identityIndex.Generation();
  if (table)
    DataViewEditCommit::CommitPendingEdit(table);
  if (identityIndex.Generation() != generation) return;

  (void)logChanges;
  ConfigManager &cfg = guiConfigServices->LegacyConfigManager();
  class SceneAdapter final : public SupportTableEditService::ISceneAdapter {
  public:
    // Binds the edit service to the panel's active configuration.
    explicit SceneAdapter(ConfigManager &config) : config(config) {}

    // Pushes the single undo snapshot requested by an edit operation.
    void PushUndoState(const std::string &description) override {
      config.PushUndoState(description);
    }

    // Returns the active scene owned by the configuration manager.
    MvrScene &GetScene() override { return config.GetScene(); }

    // Returns the distance units selected by the user.
    Units::DistanceUnitSystem GetDistanceUnitSystem() const override {
      return Units::ParseDistanceUnitSystem(
          config.GetValue("ui_distance_unit_system"));
    }

    // Returns the weight units selected by the user.
    Units::WeightUnitSystem GetWeightUnitSystem() const override {
      return Units::ParseWeightUnitSystem(
          config.GetValue("ui_weight_unit_system"));
    }

    // Resolves a stable dummy profile identifier through the library owner.
    std::optional<DummyHoistProfile>
    FindDummyProfileById(const std::string &profileId) const override {
      return DummyProfileLibrary::FindById(profileId);
    }

    // Resolves a displayed dummy profile name through the library owner.
    std::optional<DummyHoistProfile> FindDummyProfileByDisplayName(
        const std::string &displayName) const override {
      return DummyProfileLibrary::FindByDisplayName(displayName);
    }

  private:
    ConfigManager &config;
  } adapter(cfg);

  const auto result = SupportTableEditService::UpdateSceneData(
      adapter, {table, rowUuids, pendingAutomaticLoadByUuid, editedColumn});
  pendingAutomaticLoadByUuid.clear();
  if (!result.anyChanged)
    return;

  const bool loadsRecalculated = HoistLoadRecalculationPrompt::PromptAndApply(
      cfg, this, result.changedWeightPositions, false);
  if (loadsRecalculated)
    ReloadData();

  if (SummaryPanel::Instance())
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);
  if (RiggingPanel::Instance())
    RiggingPanel::Instance()->RefreshData();
  gui::sceneviewrefresh::RefreshLayout2DViewsAfterSceneChange(this);
}

SupportTablePanel *SupportTablePanel::Instance() { return s_instance; }

void SupportTablePanel::SetInstance(SupportTablePanel *panel) {
  s_instance = panel;
}

bool SupportTablePanel::IsActivePage() const {
  if (IsBeingDeleted())
    return false;
  wxWindow *parent = GetParent();
  if (!parent || parent->IsBeingDeleted())
    return false;
  auto *nb = dynamic_cast<wxNotebook *>(parent);
  if (!nb || nb->IsBeingDeleted())
    return false;
  const int selection = nb->GetSelection();
  if (selection == wxNOT_FOUND || selection < 0 ||
      selection >= static_cast<int>(nb->GetPageCount()))
    return false;
  return nb->GetPage(static_cast<size_t>(selection)) == this;
}

// Applies a primary hover highlight to one support row.
void SupportTablePanel::HighlightSupport(const std::string &uuid) {
  HighlightSupport(uuid, {});
}

// Applies primary and related group-hover highlights to support rows.
void SupportTablePanel::HighlightSupport(
    const std::string &uuid, const std::vector<std::string> &relatedUuids) {
  size_t count =
      std::min(rowUuids.size(), static_cast<size_t>(table->GetItemCount()));
  std::vector<bool> primaryRows(table->GetItemCount(), false);
  std::vector<bool> secondaryRows(table->GetItemCount(), false);
  for (size_t i = 0; i < count; ++i) {
    if (!uuid.empty() && rowUuids[i] == uuid)
      primaryRows[i] = true;
    else if (std::find(relatedUuids.begin(), relatedUuids.end(), rowUuids[i]) !=
             relatedUuids.end())
      secondaryRows[i] = true;
  }
  store->SetHighlightRows(primaryRows, secondaryRows, wxColour(170, 220, 0),
                          wxColour(110, 210, 150), wxColour(0, 0, 0));
  table->Refresh();
}

void SupportTablePanel::ClearSelection() {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();
  table->UnselectAll();
  UpdateSelectionHighlight();
}

std::vector<std::string> SupportTablePanel::GetSelectedUuids() const {
  wxDataViewItemArray selections;
  table->GetSelections(selections);
  std::vector<std::string> uuids;
  uuids.reserve(selections.size());
  for (const auto &it : selections) {
    const wxUIntPtr rowKey = gui::StableItemKey(*table, it);
    if (auto uuid = identityIndex.UuidForKey(rowKey); !uuid.empty())
      uuids.push_back(std::move(uuid));
  }
  return uuids;
}

void SupportTablePanel::SelectByUuid(const std::vector<std::string> &uuids,
                                   bool notifySelectionChanged) {

  std::unique_ptr<wxEventBlocker> selectionBlocker;
  if (!notifySelectionChanged) {
    selectionBlocker = std::make_unique<wxEventBlocker>(
        table, wxEVT_DATAVIEW_SELECTION_CHANGED);
  }
  table->UnselectAll();
  std::vector<bool> selectedRows(table->GetItemCount(), false);
  for (const auto &u : uuids) {
    if (const auto modelRow = identityIndex.ModelRowForUuid(u)) {
      const int row = static_cast<int>(*modelRow);
      table->SelectRow(row);
      if (row >= 0 && static_cast<size_t>(row) < selectedRows.size())
        selectedRows[row] = true;
    }
  }
  store->SetSelectedRows(selectedRows);
}

void SupportTablePanel::DeleteSelected(bool pushUndoState) {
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

  auto &scene = cfg.GetScene();
  std::vector<scene_grouping::SceneTransformTarget> removalTargets;
  for (int r : rows) {
    if (r >= 0 && static_cast<size_t>(r) < rowUuids.size())
      removalTargets.push_back({MvrNodeType::Support, rowUuids[r]});
  }
  if (removalTargets.empty() || !gui::organization::CheckRemovalEditable(*this, cfg, removalTargets))
    return;
  if (pushUndoState)
    cfg.PushUndoState("delete support");
  cfg.SetSelectedSupports({});
  scene_node_operations::RemoveNodes(scene, removalTargets);
  {
    wxEventBlocker selectionBlocker(table, wxEVT_DATAVIEW_SELECTION_CHANGED);
    identityIndex.ClearModelRows();
    for (int r : rows) {
      if ((size_t)r < rowUuids.size()) {
        wxDataViewItem rowItem = table->RowToItem(static_cast<unsigned int>(r));
        const wxUIntPtr rowKey = gui::StableItemKey(*table, rowItem);
        rowUuids.erase(rowUuids.begin() + r);
        if ((size_t)r < rowLoadStates.size())
          rowLoadStates.erase(rowLoadStates.begin() + r);
        identityIndex.RemoveKey(rowKey);
        loadStateByKey.erase(rowKey);
        store->DeleteItem(r);
      }
    }
    RebuildRowCachesFromRowKeys();
  }

  if (SummaryPanel::Instance())
    SummaryPanel::Instance()->RefreshForActiveSceneTable(this);

  if (RiggingPanel::Instance())
    RiggingPanel::Instance()->RefreshData();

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
  gui::sceneviewrefresh::RefreshLayout2DViewsAfterSceneChange(this);

  RestoreTableSelection({});
}

void SupportTablePanel::RestoreTableSelection(
    const std::vector<std::string> &selectedUuids) {
    gui::RestoreTableSelection(*table, identityIndex, selectedUuids);
    UpdateSelectionHighlight();
}

void SupportTablePanel::RebuildRowCachesFromRowKeys() {
  if (!table || !store)
    return;
  const unsigned int count = table->GetItemCount();
  rowUuids.assign(count, std::string());
  rowLoadStates.assign(count, HoistLoadLimitUtils::LoadLimitState::Normal);
  for (unsigned int row = 0; row < count; ++row) {
    wxDataViewItem item = table->RowToItem(row);
    const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
    rowUuids[row] = identityIndex.UuidForKey(rowKey);
    identityIndex.SetModelRow(rowKey, row);
    auto loadIt = loadStateByKey.find(rowKey);
    if (loadIt != loadStateByKey.end())
      rowLoadStates[row] = loadIt->second;
  }
}

std::string SupportTablePanel::UuidForItem(const wxDataViewItem &item) const {
  if (!store || !item.IsOk())
    return {};
  const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
  return identityIndex.UuidForKey(rowKey);
}

void SupportTablePanel::SetLoadStateForRow(
    unsigned int row, const HoistLoadLimitUtils::LoadLimitState &state) {
  if (!table || !store || row >= table->GetItemCount())
    return;
  if (row >= rowLoadStates.size())
    rowLoadStates.resize(table->GetItemCount(),
                         HoistLoadLimitUtils::LoadLimitState::Normal);
  rowLoadStates[row] = state;
  wxDataViewItem item = table->RowToItem(row);
  const wxUIntPtr rowKey = gui::StableItemKey(*table, item);
  loadStateByKey[rowKey] = state;
}

// Reapplies UUID-based selection after user-driven column sorting changes row order.
void SupportTablePanel::OnColumnSorted(wxDataViewEvent &event) {
  if (deferredSelectionGuard)
    deferredSelectionGuard->NotifyContentChanged();

  const std::vector<std::string> selectedUuids =
      guiConfigServices->LegacyConfigManager().GetSelectedSupports();

  RestoreTableSelection(selectedUuids);
  event.Skip();
}
