#include "table_transform_edit.h"
#include "layer_identity.h"
#include "truss_table_edit_service.h"

#include "../resource_reference_sync.h"
#include "matrixutils.h"
#include "scene_node_operations.h"
#include "table_column_indices.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <wx/dataview.h>

namespace TrussTableEditService {
namespace {

using TrussColumn = TrussTableColumns::Column;

// Converts a truss column to its stable model index.
constexpr int ColumnIndex(TrussColumn column) {
  return TableColumnIndices::ToIndex(column);
}

// Normalizes empty position names for load recalculation tracking.
std::string NormalizePositionName(const std::string &positionName) {
  return positionName.empty() ? "Unassigned" : positionName;
}

// Builds the current identity key for shared truss type dimensions.
std::string MakeTypeKey(const Truss &truss) {
  return truss.name + "\x1f" + truss.manufacturer + "\x1f" + truss.model;
}

struct Dimensions {
  float length;
  float width;
  float height;
  float weight;
};

// Records a changed truss only once for presentation-layer logging.
void TrackUpdatedTruss(const Truss &truss,
                       std::unordered_set<std::string> &changedTrussIds,
                       Result &result) {
  if (changedTrussIds.insert(truss.uuid).second)
    result.updatedTrusses.emplace_back(truss.name, truss.uuid);
}

} // namespace

// Applies committed truss table rows to the scene and synchronizes equal types.
Result UpdateSceneData(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                       const std::vector<std::string> &rowUuids,
                       const std::vector<wxString> &modelPaths,
                       const std::vector<wxString> &symbolPaths, int editedColumn) {
  Result result;
  if (!table)
    return result;

  const auto reads = [editedColumn](TrussColumn column) {
    return editedColumn == wxNOT_FOUND || editedColumn == ColumnIndex(column);
  };
  const bool updateDimensions = reads(TrussColumn::Length) ||
      reads(TrussColumn::Width) || reads(TrussColumn::Height) ||
      reads(TrussColumn::Weight);

  auto &scene = adapter.GetScene();
  const auto distanceUnit = adapter.GetDistanceUnitSystem();
  const auto weightUnit = adapter.GetWeightUnitSystem();
  const size_t count =
      std::min(static_cast<size_t>(table->GetItemCount()), rowUuids.size());
  std::unordered_map<std::string, Dimensions> dimensionsByType;
  std::unordered_set<std::string> replacedTypes;
  std::unordered_set<std::string> changedTrussIds;
  bool undoPushed = false;
  const auto pushUndoIfNeeded = [&]() {
    if (!undoPushed) {
      adapter.PushUndoState("edit truss");
      undoPushed = true;
    }
  };

  for (size_t row = 0; row < count; ++row) {
    auto it = scene.trusses.find(rowUuids[row]);
    if (it == scene.trusses.end())
      continue;

    const Truss old = it->second;
    Truss next = old;
    wxVariant value;

    if (reads(TrussColumn::Name)) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Name));
      next.name = std::string(value.GetString().mb_str());
    }

    if (reads(TrussColumn::Layer)) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Layer));
      layerdomain::PrepareLayerEdit(scene, next, std::string(value.GetString().mb_str()));
    }

    if (reads(TrussColumn::ModelFile)) {
      if (row < symbolPaths.size())
        next.symbolFile = gui::PreserveSceneResourceReferenceForTableSync(
            scene.basePath, old.symbolFile,
            std::string(symbolPaths[row].ToUTF8()));
      else if (row < modelPaths.size())
        next.symbolFile = gui::PreserveSceneResourceReferenceForTableSync(
            scene.basePath, old.symbolFile, std::string(modelPaths[row].ToUTF8()));
      else {
        table->GetValue(value, row, ColumnIndex(TrussColumn::ModelFile));
        next.symbolFile = std::string(value.GetString().ToUTF8());
      }

      if (row < modelPaths.size())
        next.modelFile = gui::PreserveSceneResourceReferenceForTableSync(
            scene.basePath, old.modelFile, std::string(modelPaths[row].ToUTF8()),
            old.symbolFile);
      else {
        table->GetValue(value, row, ColumnIndex(TrussColumn::ModelFile));
        next.modelFile = std::string(value.GetString().ToUTF8());
      }
    }

    if (reads(TrussColumn::HangPosition)) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::HangPosition));
      next.positionName = std::string(value.GetString().mb_str());
    }

    next.transform = gui::ReadTableTransform<TrussColumn>(
        *table, row, old.transform, distanceUnit, editedColumn);
    const bool transformChanged = gui::TableTransformChanged(next.transform, old.transform);

    const bool replacementChanged = next.modelFile != old.modelFile ||
                                    next.symbolFile != old.symbolFile;
    if (reads(TrussColumn::Manufacturer) || replacementChanged) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Manufacturer));
      next.manufacturer = std::string(value.GetString().mb_str());
    }

    if (reads(TrussColumn::Model) || replacementChanged) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Model));
      next.model = std::string(value.GetString().mb_str());
    }

    const auto readDistance = [&](TrussColumn column, float &target) {
      if (!reads(column) && !replacementChanged)
        return;
      table->GetValue(value, row, ColumnIndex(column));
      if (const auto parsed = Units::ParseDistanceToMillimeters(
              std::string(value.GetString().ToUTF8()), distanceUnit))
        target = static_cast<float>(*parsed);
    };
    readDistance(TrussColumn::Length, next.lengthMm);
    readDistance(TrussColumn::Width, next.widthMm);
    readDistance(TrussColumn::Height, next.heightMm);
    if (reads(TrussColumn::Weight) || replacementChanged) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Weight));
      if (const auto parsed = Units::ParseWeightToKilograms(
              std::string(value.GetString().ToUTF8()), weightUnit))
        next.weightKg = static_cast<float>(*parsed);
    }

    if (reads(TrussColumn::Load)) {
      table->GetValue(value, row, ColumnIndex(TrussColumn::Load));
      const std::string loadText = std::string(value.GetString().ToUTF8());
      if (loadText.empty()) {
        next.manualLoadKg = 0.0f;
        next.hasManualLoadOverride = false;
      } else if (const auto parsed =
                     Units::ParseWeightToKilograms(loadText, weightUnit)) {
        next.manualLoadKg = static_cast<float>(*parsed);
        next.hasManualLoadOverride = true;
      }
    }

    const bool weightChanged = !Units::NearlyEqualWeightKilograms(
        old.weightKg, next.weightKg, 0.001);
    const bool hangPositionChanged = old.positionName != next.positionName;
    const bool rowChanged =
        old.name != next.name || old.layer != next.layer ||
        old.modelFile != next.modelFile || old.symbolFile != next.symbolFile ||
        hangPositionChanged || transformChanged ||
        old.manufacturer != next.manufacturer || old.model != next.model ||
        !Units::NearlyEqualDistanceMillimeters(old.lengthMm, next.lengthMm,
                                               0.5) ||
        !Units::NearlyEqualDistanceMillimeters(old.widthMm, next.widthMm,
                                               0.5) ||
        !Units::NearlyEqualDistanceMillimeters(old.heightMm, next.heightMm,
                                               0.5) ||
        weightChanged ||
        old.hasManualLoadOverride != next.hasManualLoadOverride ||
        !Units::NearlyEqualWeightKilograms(old.manualLoadKg, next.manualLoadKg,
                                           0.001);
    const bool trussChanged = rowChanged || old.layerUuid != next.layerUuid;

    if (trussChanged) {
      pushUndoIfNeeded();
      result.anyChanged = true;
      if (weightChanged || hangPositionChanged) {
        result.changedWeightPositions.insert(
            NormalizePositionName(old.positionName));
        result.changedWeightPositions.insert(
            NormalizePositionName(next.positionName));
      }
      const Matrix requestedWorldTransform = next.transform;
      next.transform = old.transform;
      layerdomain::CommitLayerEdit(scene, next);
      it->second = next;
      if (transformChanged)
        scene_node_operations::ApplyExactWorldTransform(
            scene, MvrNodeType::Truss, it->second.uuid,
            requestedWorldTransform);
      if (hangPositionChanged && !it->second.position.empty())
        scene.positions[it->second.position] = it->second.positionName;
      TrackUpdatedTruss(it->second, changedTrussIds, result);
    }

    if (!updateDimensions && !replacementChanged)
      continue;
    const bool physicalChanged =
        old.lengthMm != next.lengthMm || old.widthMm != next.widthMm ||
        old.heightMm != next.heightMm || weightChanged;
    if (editedColumn != wxNOT_FOUND && !replacementChanged && !physicalChanged)
      continue;
    const Truss &canonicalSource = trussChanged ? it->second : old;
    const std::string key = MakeTypeKey(canonicalSource);
    if (replacementChanged)
      replacedTypes.insert(key);
    // Ownership migration must not replace the physical source for a type.
    if (rowChanged || !dimensionsByType.contains(key)) {
      dimensionsByType[key] = {canonicalSource.lengthMm,
                               canonicalSource.widthMm,
                               canonicalSource.heightMm,
                               canonicalSource.weightKg};
    }
  }

  for (size_t row = 0; !dimensionsByType.empty() && row < count; ++row) {
    auto it = scene.trusses.find(rowUuids[row]);
    if (it == scene.trusses.end())
      continue;
    const auto dimensions = dimensionsByType.find(MakeTypeKey(it->second));
    if (dimensions == dimensionsByType.end())
      continue;

    const auto &shared = dimensions->second;
    const bool replaced = replacedTypes.contains(dimensions->first);
    const bool changedLength = (reads(TrussColumn::Length) || replaced) &&
                               it->second.lengthMm != shared.length;
    const bool changedWidth = (reads(TrussColumn::Width) || replaced) &&
                              it->second.widthMm != shared.width;
    const bool changedHeight = (reads(TrussColumn::Height) || replaced) &&
                               it->second.heightMm != shared.height;
    const bool changedWeight = (reads(TrussColumn::Weight) || replaced) &&
        !Units::NearlyEqualWeightKilograms(it->second.weightKg, shared.weight, 0.001);
    if (!changedLength && !changedWidth && !changedHeight && !changedWeight)
      continue;

    pushUndoIfNeeded();
    result.anyChanged = true;
    const auto setDistance = [&](TrussColumn column, float distance) {
      const auto text = distance <= 0.0f && column != TrussColumn::Length
          ? wxString()
          : wxString::Format("%.2f", Units::DistanceMillimetersToDisplay(distance, distanceUnit));
      table->SetValue(wxVariant(text), row, ColumnIndex(column));
    };
    if (changedLength) {
      it->second.lengthMm = shared.length;
      setDistance(TrussColumn::Length, shared.length);
    }
    if (changedWidth) {
      it->second.widthMm = shared.width;
      setDistance(TrussColumn::Width, shared.width);
    }
    if (changedHeight) {
      it->second.heightMm = shared.height;
      setDistance(TrussColumn::Height, shared.height);
    }
    if (changedWeight) {
      it->second.weightKg = shared.weight;
      result.changedWeightPositions.insert(NormalizePositionName(it->second.positionName));
      const auto text = wxString::Format(
          "%.2f", Units::WeightKilogramsToDisplay(shared.weight, weightUnit));
      table->SetValue(wxVariant(text), row, ColumnIndex(TrussColumn::Weight));
    }
    TrackUpdatedTruss(it->second, changedTrussIds, result);
  }

  return result;
}

} // namespace TrussTableEditService
