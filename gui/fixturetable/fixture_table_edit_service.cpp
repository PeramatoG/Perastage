#include "table_transform_edit.h"
#include "layer_identity.h"
#include "fixture_table_edit_service.h"
#include "properties/scene_property_edits.h"
#include "fixture_patch_service.h"
#include "fixture_identifier_values.h"
#include "fixture_network_reference.h"
#include "filesystem_path_utils.h"

#include "fixture_table_columns.h"

#include "../resource_reference_sync.h"
#include "consolepanel.h"
#include "gdtf_fixture_category.h"
#include "gdtf_mutation_audit.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "gdtf_archive_reader.h"
#include "gdtf_description_reader.h"
#include "matrixutils.h"
#include "scene_grouping.h"
#include "scene_node_operations.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <filesystem>
#include <unordered_map>

namespace FixtureTableEditService {

namespace {
// Presentation-only adapter; Core owns assignment selection and mutation.
bool ApplyPrimaryPatch(Fixture &fixture, const std::string &requested) {
  const auto result = perastage::patch::SetFixturePrimaryPatch(fixture, requested);
  if (!result && ConsolePanel::Instance())
    ConsolePanel::Instance()->AppendMessage(wxString::FromUTF8(result.detail));
  return static_cast<bool>(result);
}

// Rejected edits must not leave displayed patch cells ahead of scene state.
void RestorePatchCells(wxDataViewListCtrl *table, size_t row, const Fixture &fixture) {
  const auto patch = perastage::patch::ParseFixturePatchAddress(fixture.address);
  table->SetValue(wxVariant(patch ? static_cast<long>(patch->universe) : 0L), row,
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe));
  table->SetValue(wxVariant(patch ? static_cast<long>(patch->channel) : 0L), row,
      FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel));
}

constexpr const char *kUnassignedPosition = "Unassigned";

// Checks whether two fixtures share the same category-bearing type profile.
bool IsSameFixtureCategoryType(const Fixture &fixture,
                               const Fixture &reference) {
  if (!reference.gdtfSpec.empty()) {
    if (fixture.gdtfSpec != reference.gdtfSpec)
      return false;
    return reference.gdtfMode.empty() || fixture.gdtfMode == reference.gdtfMode;
  }
  if (!reference.typeName.empty() && fixture.typeName != reference.typeName)
    return false;
  return !reference.typeName.empty();
}

// Normalizes empty position names for grouped physical summaries.
struct SceneUpdateTracking {
  size_t updatedCount = 0;
  wxString firstName;
  wxString firstUuid;
  bool anyChanged = false;
  bool undoPushed = false;
};

void AppendChangeLogIfNeeded(SceneUpdateTracking &tracking, bool logChanges) {
  if (!tracking.anyChanged || !logChanges)
    return;

  ConsolePanel *console = ConsolePanel::Instance();
  if (!console)
    return;

  wxString msg;
  if (tracking.updatedCount == 1)
    msg = "Updated fixture " + tracking.firstName + " (UUID " +
          tracking.firstUuid + ")";
  else if (tracking.updatedCount > 1)
    msg = wxString::Format("Updated %zu fixtures", tracking.updatedCount);
  if (!msg.empty())
    console->AppendMessage(msg);
}

void TrackUpdatedFixture(const Fixture &fixture, SceneUpdateTracking &tracking,
                         bool logChanges) {
  tracking.anyChanged = true;
  if (!logChanges || !ConsolePanel::Instance())
    return;

  ++tracking.updatedCount;
  if (tracking.updatedCount == 1) {
    tracking.firstName = wxString::FromUTF8(fixture.instanceName.c_str());
    tracking.firstUuid = wxString::FromUTF8(fixture.uuid.c_str());
  }
}

void PushUndoIfNeeded(FixtureTableEditService::ISceneAdapter &adapter,
                      SceneUpdateTracking &tracking) {
  if (tracking.undoPushed)
    return;
  adapter.PushUndoState("edit fixture");
  tracking.undoPushed = true;
}

std::vector<size_t>
ResolveTargetRows(wxDataViewListCtrl *table,
                  const std::vector<std::string> &rowUuids) {
  std::vector<size_t> rows;
  if (!table)
    return rows;

  const size_t count =
      std::min(static_cast<size_t>(table->GetItemCount()), rowUuids.size());
  rows.reserve(count);

  wxDataViewItemArray selections;
  table->GetSelections(selections);
  if (!selections.empty()) {
    for (const auto &selection : selections) {
      const int row = table->ItemToRow(selection);
      if (row >= 0 && static_cast<size_t>(row) < count)
        rows.push_back(static_cast<size_t>(row));
    }
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    return rows;
  }

  for (size_t i = 0; i < count; ++i)
    rows.push_back(i);
  return rows;
}

std::vector<size_t>
ResolveTargetRows(wxDataViewListCtrl *table,
                  const std::vector<std::string> &rowUuids,
                  const std::vector<unsigned int> *explicitTargetRows) {
  if (!explicitTargetRows)
    return ResolveTargetRows(table, rowUuids);

  std::vector<size_t> rows;
  if (!table)
    return rows;

  const size_t count =
      std::min(static_cast<size_t>(table->GetItemCount()), rowUuids.size());
  rows.reserve(explicitTargetRows->size());
  for (const unsigned int row : *explicitTargetRows) {
    if (static_cast<size_t>(row) < count)
      rows.push_back(static_cast<size_t>(row));
  }
  std::sort(rows.begin(), rows.end());
  rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
  return rows;
}

// Keep the two optional standard columns in sync during in-place ID edits.
void ReadFixtureId(wxDataViewListCtrl &table, unsigned row, Fixture &fixture) {
  using namespace FixtureTableColumns;
  wxVariant value;
  table.GetValue(value, row, ToIndex(Column::FixtureId));
  const int selected = static_cast<int>(value.GetLong());
  if (selected == fixture.fixtureId) return;
  fixture.fixtureId = selected;
  if (!selected && !fixture.identifierSource) {
    fixture.fixtureIdText = "0";
    fixture.fixtureIdNumeric = 0;
  }
  const auto ids = fixture_identity::Resolve(fixture);
  table.SetValue(wxString::FromUTF8(ids.text), row, ToIndex(Column::FixtureIdText));
  table.SetValue(wxString::Format("%d", ids.numeric), row, ToIndex(Column::FixtureIdNumeric));
}

// Applies full fixture table rows back into the scene while preserving stable
// resource references.
void ApplyFullRowChanges(
    FixtureTableEditService::ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::vector<wxString> &gdtfPaths,
    const std::unordered_set<std::string> *manualCategoryUuids,
    perastage::organization::PositionKeys *changedWeightPositions, bool logChanges, int editedColumn) {
  auto &scene = adapter.GetScene();
  const perastage::organization::PositionIndex positions(scene);
  const auto distanceUnitSystem = adapter.GetDistanceUnitSystem();
  const auto weightUnitSystem = adapter.GetWeightUnitSystem();

  using Column = FixtureTableColumns::Column;
  const auto reads = [editedColumn](Column column) {
    return editedColumn == wxNOT_FOUND ||
           editedColumn == FixtureTableColumns::ToIndex(column);
  };
  const bool replacingModel = reads(Column::ModelFile);

  SceneUpdateTracking tracking;

  size_t count = std::min((size_t)table->GetItemCount(), rowUuids.size());
  // Keep scene writes and undo states limited to rows with real changes.
  for (size_t i = 0; i < count; ++i) {
    auto it = scene.fixtures.find(rowUuids[i]);
    if (it == scene.fixtures.end())
      continue;

    const Fixture old = it->second;
    Fixture next = old;
    const bool forceManualCategory =
        manualCategoryUuids &&
        manualCategoryUuids->find(rowUuids[i]) != manualCategoryUuids->end();

    if (replacingModel && i < gdtfPaths.size())
      next.gdtfSpec = gui::PreserveSceneResourceReferenceForTableSync(
          scene.basePath, old.gdtfSpec, std::string(gdtfPaths[i].ToUTF8()));

    if (next.gdtfSpec != old.gdtfSpec) {
      auto path = PathUtils::PathFromUtf8(next.gdtfSpec);
      if (!path.is_absolute()) path = PathUtils::PathFromUtf8(scene.basePath) / path;
      const auto archive = gdtf::ReadGdtfArchive(path);
      next.SetSourcePlanningPower(gdtf::ReadGdtfDescription(archive.descriptionXml).electricalPower.planningW);
      const auto check = fixture_network::InspectReferences(next, path);
      if (!check) {
        if (ConsolePanel::Instance()) ConsolePanel::Instance()->AppendMessage(wxString::FromUTF8(check.detail));
        continue;
      }
    }
    wxVariant v;
    if (reads(Column::Name)) {
      table->GetValue(
          v, i, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Name));
      next.instanceName = std::string(v.GetString().ToUTF8());
    }

    if (reads(Column::FixtureId))
      ReadFixtureId(*table, i, next);

    if (reads(Column::Layer)) {
      table->GetValue(
          v, i, FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Layer));
      layerdomain::PrepareLayerEdit(scene, next, std::string(v.GetString().ToUTF8()));
    }


    if (reads(Column::Universe) || reads(Column::Channel)) {
      table->GetValue(v, i, FixtureTableColumns::ToIndex(Column::Universe));
      const long universe = v.GetLong();
      table->GetValue(v, i, FixtureTableColumns::ToIndex(Column::Channel));
      const long channel = v.GetLong();
      const auto requestedPatch = universe > 0 && channel > 0
          ? wxString::Format("%ld.%ld", universe, channel).ToStdString()
          : std::string{};
      if (requestedPatch != old.address && !ApplyPrimaryPatch(next, requestedPatch)) {
        RestorePatchCells(table, i, old);
        continue;
      }
    }
    if (reads(Column::Type) || replacingModel) {
      table->GetValue(v, i, FixtureTableColumns::ToIndex(Column::Type));
      next.typeName = std::string(v.GetString().ToUTF8());
    }
    if (reads(Column::Mode) || replacingModel) {
      table->GetValue(v, i, FixtureTableColumns::ToIndex(Column::Mode));
      next.gdtfMode = std::string(v.GetString().ToUTF8());
    }

    next.transform = gui::ReadTableTransform<FixtureTableColumns::Column>(
        *table, i, old.transform, distanceUnitSystem, editedColumn);
    const bool transformChanged = gui::TableTransformChanged(next.transform, old.transform);

    const bool changingMode = reads(Column::Mode) || replacingModel;
    if (reads(Column::Weight) || changingMode) {
      table->GetValue(v, i, FixtureTableColumns::ToIndex(Column::Weight));
      if (const auto parsed = Units::ParseWeightToKilograms(
              std::string(v.GetString().ToUTF8()), weightUnitSystem))
        next.weightKg = static_cast<float>(*parsed);
    }
    const bool weightChanged = !Units::NearlyEqualWeightKilograms(
        old.weightKg, next.weightKg, 0.001);
    if (weightChanged) {
      next.physicalPropertiesSource = FixturePhysicalPropertiesSource::Manual;
      next.physicalPropertiesDirty = true;
    }

    if (reads(Column::Category) || replacingModel) {
      table->GetValue(
          v, i,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category));
      next.category = GdtfFixtureCategory::NormalizeCategory(
          std::string(v.GetString().ToUTF8()));
      if (!next.category.empty() &&
          (forceManualCategory || next.category != old.category)) {
        next.categorySource = GdtfFixtureCategory::kManualSource;
        next.categorySourceReason.clear();
      }
    }

    if (reads(Column::VisualColor) || replacingModel) {
      table->GetValue(
          v, i,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::VisualColor));
      if (v.GetType() == "wxDataViewIconText") {
        wxDataViewIconText icon;
        icon << v;
        wxString txt = icon.GetText();
        if (!txt.IsEmpty())
          next.visualColorHex = std::string(txt.ToUTF8());
        else
          next.visualColorHex.clear();
      } else {
        next.visualColorHex = std::string(v.GetString().ToUTF8());
      }
    }

    if (reads(Column::MvrColor)) {
      table->GetValue(
          v, i,
          FixtureTableColumns::ToIndex(FixtureTableColumns::Column::MvrColor));
      if (v.GetType() == "wxDataViewIconText") {
        wxDataViewIconText icon;
        icon << v;
        next.mvrFixtureColorHex = std::string(icon.GetText().ToUTF8());
      } else {
        next.mvrFixtureColorHex = std::string(v.GetString().ToUTF8());
      }
    }

    const bool fixtureChanged =
        old.gdtfSpec != next.gdtfSpec ||
        old.instanceName != next.instanceName ||
        old.fixtureId != next.fixtureId || old.layer != next.layer || old.layerUuid != next.layerUuid ||
        old.address != next.address ||
        old.typeName != next.typeName || old.gdtfMode != next.gdtfMode ||
        transformChanged || old.InputPowerW() != next.InputPowerW() ||
        !Units::NearlyEqualWeightKilograms(old.weightKg, next.weightKg,
                                           0.001) ||
        old.category != next.category ||
        old.categorySource != next.categorySource ||
        old.categorySourceReason != next.categorySourceReason ||
        old.visualColorHex != next.visualColorHex ||
        old.mvrFixtureColorHex != next.mvrFixtureColorHex;
    if (!fixtureChanged)
      continue;

    PushUndoIfNeeded(adapter, tracking);
    if (weightChanged && changedWeightPositions) {
      changedWeightPositions->insert(positions.For(old));
      changedWeightPositions->insert(positions.For(next));
    }
    const Matrix requestedWorldTransform = next.transform;
    next.transform = old.transform;
    layerdomain::CommitLayerEdit(scene, next, old.layerUuid);
    it->second = next;
    if (transformChanged) {
      scene_node_operations::ApplyExactWorldTransform(
          scene, MvrNodeType::Fixture, it->second.uuid,
          requestedWorldTransform);
    }
    if (!next.typeName.empty() && !next.category.empty() &&
        next.categorySource == GdtfFixtureCategory::kManualSource) {
      GdtfDictionary::UpdateCategoryForFile(next.typeName, next.gdtfSpec,
                                            next.category);
    }

    TrackUpdatedFixture(it->second, tracking, logChanges);
  }

  AppendChangeLogIfNeeded(tracking, logChanges);
}

void ApplyPatchChanges(FixtureTableEditService::ISceneAdapter &adapter,
                       wxDataViewListCtrl *table,
                       const std::vector<std::string> &rowUuids,
                       bool logChanges) {
  auto &scene = adapter.GetScene();
  SceneUpdateTracking tracking;
  const auto targetRows = ResolveTargetRows(table, rowUuids);
  std::vector<std::pair<size_t, Fixture>> staged;
  const auto restore = [&] {
    for (auto index : targetRows)
      if (scene.fixtures.contains(rowUuids[index]))
        RestorePatchCells(table, index, scene.fixtures.at(rowUuids[index]));
  };

  for (size_t row : targetRows) {
    auto it = scene.fixtures.find(rowUuids[row]);
    if (it == scene.fixtures.end()) {
      restore();
      return;
    }

    const Fixture old = it->second;
    Fixture next = old;

    wxVariant value;
    table->GetValue(
        value, row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe));
    const long universe = value.GetLong();
    table->GetValue(
        value, row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel));
    const long channel = value.GetLong();

    if (universe > 0 && channel > 0)
      next.address =
          wxString::Format("%ld.%ld", universe, channel).ToStdString();
    else
      next.address.clear();

    if (universe < 0 || channel < 0 || channel > 512 || (universe > 0 && channel == 0)) {
      restore();
      return;
    }
    if (old.address == next.address)
      continue;
    if (!ApplyPrimaryPatch(next, next.address)) {
      restore();
      return;
    }
    staged.emplace_back(row, std::move(next));
  }
  for (auto &[row, next] : staged) {
    PushUndoIfNeeded(adapter, tracking);
    auto &fixture = scene.fixtures.at(rowUuids[row]);
    fixture = std::move(next);
    TrackUpdatedFixture(fixture, tracking, logChanges);
  }

  AppendChangeLogIfNeeded(tracking, logChanges);
}

std::string ExtractColorValue(const wxVariant &value) {
  if (value.GetType() == "wxDataViewIconText") {
    wxDataViewIconText icon;
    icon << value;
    const wxString text = icon.GetText();
    return text.IsEmpty() ? std::string() : std::string(text.ToUTF8());
  }
  return std::string(value.GetString().ToUTF8());
}

void ApplyAppearanceChanges(FixtureTableEditService::ISceneAdapter &adapter,
                            wxDataViewListCtrl *table,
                            const std::vector<std::string> &rowUuids,
                            bool logChanges) {
  auto &scene = adapter.GetScene();
  SceneUpdateTracking tracking;
  const size_t rowCount =
      std::min(static_cast<size_t>(table->GetItemCount()), rowUuids.size());
  std::unordered_set<std::string> updatedDictionaryKeys;

  for (size_t row = 0; row < rowCount; ++row) {
    auto it = scene.fixtures.find(rowUuids[row]);
    if (it == scene.fixtures.end())
      continue;

    wxVariant value;
    table->GetValue(
        value, row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::VisualColor));
    const std::string nextColor = ExtractColorValue(value);
    if (it->second.visualColorHex == nextColor)
      continue;

    PushUndoIfNeeded(adapter, tracking);
    it->second.visualColorHex = nextColor;
    TrackUpdatedFixture(it->second, tracking, logChanges);

    const std::string dictionaryKey =
        it->second.typeName + '\x1f' + it->second.gdtfSpec + '\x1f' +
        it->second.gdtfMode;
    if (updatedDictionaryKeys.insert(dictionaryKey).second) {
      GdtfDictionary::UpdateVisualColorForFile(
          it->second.typeName, it->second.gdtfSpec, it->second.gdtfMode,
          nextColor);
    }
  }

  AppendChangeLogIfNeeded(tracking, logChanges);
}

// Applies category edits and synchronizes the type-level category across
// matching fixtures.
void ApplyCategoryChanges(
    FixtureTableEditService::ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::unordered_set<std::string> *manualCategoryUuids, bool logChanges,
    const std::vector<unsigned int> *explicitTargetRows = nullptr) {
  auto &scene = adapter.GetScene();
  SceneUpdateTracking tracking;
  auto targetRows = ResolveTargetRows(table, rowUuids, explicitTargetRows);
  if (table && manualCategoryUuids) {
    const size_t count =
        std::min(static_cast<size_t>(table->GetItemCount()), rowUuids.size());
    for (size_t row = 0; row < count; ++row) {
      if (manualCategoryUuids->find(rowUuids[row]) !=
          manualCategoryUuids->end())
        targetRows.push_back(row);
    }
    std::sort(targetRows.begin(), targetRows.end());
    targetRows.erase(std::unique(targetRows.begin(), targetRows.end()),
                     targetRows.end());
  }
  std::unordered_map<std::string, std::string> manualCategoriesByType;

  for (size_t row : targetRows) {
    auto it = scene.fixtures.find(rowUuids[row]);
    if (it == scene.fixtures.end())
      continue;

    const Fixture old = it->second;
    Fixture next = old;

    const bool forceManualCategory =
        manualCategoryUuids &&
        manualCategoryUuids->find(rowUuids[row]) != manualCategoryUuids->end();

    wxVariant value;
    table->GetValue(
        value, row,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Category));
    next.category = GdtfFixtureCategory::NormalizeCategory(
        std::string(value.GetString().ToUTF8()));
    if (!next.category.empty() &&
        (forceManualCategory || next.category != old.category)) {
      next.categorySource = GdtfFixtureCategory::kManualSource;
      next.categorySourceReason.clear();
    }

    if (old.category == next.category &&
        old.categorySource == next.categorySource &&
        old.categorySourceReason == next.categorySourceReason)
      continue;

    PushUndoIfNeeded(adapter, tracking);
    it->second.category = next.category;
    it->second.categorySource = next.categorySource;
    it->second.categorySourceReason = next.categorySourceReason;
    if (!next.typeName.empty() && !next.category.empty() &&
        next.categorySource == GdtfFixtureCategory::kManualSource) {
      manualCategoriesByType[next.typeName] = next.category;
    }
    TrackUpdatedFixture(it->second, tracking, logChanges);

    for (auto &[uuid, fixture] : scene.fixtures) {
      if (uuid == it->first || !IsSameFixtureCategoryType(fixture, next))
        continue;
      if (fixture.category == next.category &&
          fixture.categorySource == next.categorySource &&
          fixture.categorySourceReason == next.categorySourceReason)
        continue;
      fixture.category = next.category;
      fixture.categorySource = next.categorySource;
      fixture.categorySourceReason = next.categorySourceReason;
      TrackUpdatedFixture(fixture, tracking, logChanges);
    }
  }

  GdtfDictionary::UpdateCategoriesBulk(manualCategoriesByType);
  AppendChangeLogIfNeeded(tracking, logChanges);
}
} // namespace

std::vector<int> BuildOrderedRows(const std::vector<int> &selectedRows,
                                  const std::vector<int> &selectionOrder) {
  std::vector<int> orderedRows;
  for (int idx : selectionOrder)
    if (std::find(selectedRows.begin(), selectedRows.end(), idx) !=
        selectedRows.end())
      orderedRows.push_back(idx);
  for (int idx : selectedRows)
    if (std::find(orderedRows.begin(), orderedRows.end(), idx) ==
        orderedRows.end())
      orderedRows.push_back(idx);
  return orderedRows;
}

void PropagateTypeValues(wxDataViewListCtrl *table,
                         const wxDataViewItemArray &selections, int col) {
  const auto column = FixtureTableColumns::FromIndex(col);
  if (!column || !FixtureTableColumns::IsTypeLevelPropagated(*column))
    return;

  std::unordered_map<std::string, wxVariant> typeValues;
  for (const auto &it : selections) {
    int r = table->ItemToRow(it);
    if (r == wxNOT_FOUND)
      continue;
    wxVariant vType, vMode, vVal;
    table->GetValue(
        vType, r,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
    table->GetValue(
        vMode, r,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Mode));
    table->GetValue(vVal, r, col);
    std::string key = std::string(vType.GetString().ToUTF8());
    if (FixtureTableColumns::IsVisualColor(*column)) {
      key.push_back('\x1f');
      key += std::string(vMode.GetString().ToUTF8());
    }
    typeValues[key] = vVal;
  }

  unsigned int rowCount = table->GetItemCount();
  for (unsigned int i = 0; i < rowCount; ++i) {
    wxVariant vType, vMode;
    table->GetValue(
        vType, i,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Type));
    table->GetValue(
        vMode, i,
        FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Mode));
    std::string key = std::string(vType.GetString().ToUTF8());
    if (FixtureTableColumns::IsVisualColor(*column)) {
      key.push_back('\x1f');
      key += std::string(vMode.GetString().ToUTF8());
    }
    auto it = typeValues.find(key);
    if (it == typeValues.end())
      continue;

    wxVariant currentValue;
    table->GetValue(currentValue, i, col);
    if (FixtureTableColumns::IsVisualColor(*column)) {
      if (ExtractColorValue(currentValue) == ExtractColorValue(it->second))
        continue;
    } else if (currentValue.GetString() == it->second.GetString()) {
      continue;
    }

    table->SetValue(it->second, i, col);
  }
}

void UpdateSceneData(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                     const std::vector<std::string> &rowUuids,
                     const std::vector<wxString> &gdtfPaths,
                     const std::unordered_set<std::string> *manualCategoryUuids,
                     perastage::organization::PositionKeys *changedWeightPositions,
                     bool logChanges) {
  UpdateFullRowData(adapter, table, rowUuids, gdtfPaths, manualCategoryUuids,
                    changedWeightPositions, logChanges);
}

void UpdatePatchForRows(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                        const std::vector<std::string> &rowUuids,
                        bool logChanges) {
  ApplyPatchChanges(adapter, table, rowUuids, logChanges);
}

void UpdateAppearanceForRows(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                             const std::vector<std::string> &rowUuids,
                             bool logChanges) {
  ApplyAppearanceChanges(adapter, table, rowUuids, logChanges);
}

void UpdateCategoryForRows(
    ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::unordered_set<std::string> *manualCategoryUuids,
    bool logChanges) {
  ApplyCategoryChanges(adapter, table, rowUuids, manualCategoryUuids,
                       logChanges);
}

void UpdateCategoryForRows(
    ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::vector<unsigned int> &targetRows,
    const std::unordered_set<std::string> *manualCategoryUuids,
    bool logChanges) {
  ApplyCategoryChanges(adapter, table, rowUuids, manualCategoryUuids,
                       logChanges, &targetRows);
}

void UpdateFullRowData(
    ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::vector<wxString> &gdtfPaths,
    const std::unordered_set<std::string> *manualCategoryUuids,
    perastage::organization::PositionKeys *changedWeightPositions, bool logChanges, int editedColumn) {
  ApplyFullRowChanges(adapter, table, rowUuids, gdtfPaths, manualCategoryUuids,
                      changedWeightPositions, logChanges, editedColumn);
}

void ApplyNameChanges(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                      const std::vector<std::string> &rowUuids,
                      const std::vector<int> &selectedRows,
                      bool logChanges) {
  using FixtureTableColumns::Column;
  const auto column = FixtureTableColumns::ToIndex(Column::Name);

  auto &scene = adapter.GetScene();
  SceneUpdateTracking tracking;
  using namespace perastage::query;
  std::vector<PropertyEdit> edits;
  edits.reserve(selectedRows.size());
  for (int row : selectedRows) {
    if (row < 0 || static_cast<size_t>(row) >= rowUuids.size() ||
        static_cast<size_t>(row) >= table->GetItemCount())
      return;

    wxVariant value;
    table->GetValue(value, row, column);
    edits.push_back({{perastage::scene_identity::ObjectKind::Fixture, rowUuids[row]},
                     "object.name", std::string(value.GetString().ToUTF8())});
  }
  const auto result = ApplyPropertyEdits(scene, edits, adapter.GetPropertyEditAccess(), [&] {
    PushUndoIfNeeded(adapter, tracking);
  });
  if (result.status != PropertyStatus::Value) {
    for (const int row : selectedRows) {
      const auto fixture = scene.fixtures.find(rowUuids[row]);
      if (fixture != scene.fixtures.end())
        table->SetValue(wxString::FromUTF8(fixture->second.instanceName), row,
                        column);
    }
    return;
  }
  if (logChanges)
    LogUpdatedFixtures(scene, result.affected);
}

void LogUpdatedFixtures(
    const MvrScene &scene,
    std::span<const perastage::scene_identity::ObjectReference> affected) {
  SceneUpdateTracking tracking;
  for (const auto &target : affected) {
    if (const auto found = scene.fixtures.find(target.uuid); found != scene.fixtures.end())
      TrackUpdatedFixture(found->second, tracking, true);
  }
  AppendChangeLogIfNeeded(tracking, true);
}

} // namespace FixtureTableEditService
