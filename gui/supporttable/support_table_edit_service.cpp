#include "table_transform_edit.h"
#include "layer_identity.h"
#include "support_table_edit_service.h"

#include "matrixutils.h"
#include "scene_node_operations.h"
#include "support.h"
#include "table_column_indices.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <wx/dataview.h>

namespace SupportTableEditService {
namespace {

using SupportColumn = SupportTableColumns::Column;

// Converts a support column to its stable model index.
constexpr int ColumnIndex(SupportColumn column) {
  return TableColumnIndices::ToIndex(column);
}

// Normalizes empty position names for load recalculation tracking.
std::string NormalizePositionName(const std::string &positionName) {
  return positionName.empty() ? "Unassigned" : positionName;
}

// Compares source-resolved numeric values without changing existing precision.
bool NearlyEqualFloat(float a, float b) {
  return std::abs(a - b) < 0.0001f;
}

// Preserves inherited text unless the displayed effective value was edited.
void MarkTextFieldManualIfEdited(const std::string &editedValue,
                                 const std::string &oldEffectiveValue,
                                 std::string &fieldSource,
                                 const std::string &oldFieldValue,
                                 std::string &fieldValue) {
  if (editedValue != oldEffectiveValue) {
    fieldSource = "Manual";
    fieldValue = editedValue;
    return;
  }
  if (!IsManualHoistDataSource(fieldSource))
    fieldValue = oldFieldValue;
}

// Preserves inherited numeric data unless the displayed effective value changed.
void MarkNumericFieldManualIfEdited(float editedValue, float oldEffectiveValue,
                                    std::string &fieldSource,
                                    float oldFieldValue, float &fieldValue) {
  if (!NearlyEqualFloat(editedValue, oldEffectiveValue)) {
    fieldSource = "Manual";
    fieldValue = editedValue;
    return;
  }
  if (!IsManualHoistDataSource(fieldSource))
    fieldValue = oldFieldValue;
}

// Resolves preset defaults using the stable profile ID before the legacy label.
std::optional<HoistPresetDefaults>
FindPresetDefaults(const ISceneAdapter &adapter, const Support &support) {
  std::optional<DummyHoistProfile> profile;
  if (!support.dummyProfileId.empty())
    profile = adapter.FindDummyProfileById(support.dummyProfileId);
  if (!profile.has_value() && !support.dummyPreset.empty())
    profile = adapter.FindDummyProfileByDisplayName(support.dummyPreset);
  if (!profile.has_value())
    return std::nullopt;
  return HoistPresetDefaults{profile->motorName, profile->motorManufacturer,
                             profile->motorModel, profile->capacityKg,
                             profile->weightKg, profile->hoistFunction};
}

// Resolves defaults from the fixture linked to a support motor.
std::optional<HoistFixtureDefaults>
FindFixtureDefaults(const MvrScene &scene, const Support &support) {
  if (support.motorFixtureUuid.empty())
    return std::nullopt;
  const auto it = scene.fixtures.find(support.motorFixtureUuid);
  if (it == scene.fixtures.end())
    return std::nullopt;
  return BuildHoistFixtureDefaults(it->second);
}

} // namespace

// Applies committed support table rows to their UUID-matched scene supports.
Result UpdateSceneData(ISceneAdapter &adapter, const Request &request) {
  Result result;
  if (!request.table)
    return result;

  const auto reads = [&](SupportColumn column) {
    return request.editedColumn == wxNOT_FOUND ||
           request.editedColumn == ColumnIndex(column);
  };
  const bool editMotorData = reads(SupportColumn::Motor) ||
      reads(SupportColumn::Function) || reads(SupportColumn::Capacity) ||
      reads(SupportColumn::Weight);

  auto &scene = adapter.GetScene();
  const auto distanceUnit = adapter.GetDistanceUnitSystem();
  const auto weightUnit = adapter.GetWeightUnitSystem();
  const size_t count = std::min(static_cast<size_t>(request.table->GetItemCount()),
                                request.rowUuids.size());
  bool undoPushed = false;
  const auto pushUndoIfNeeded = [&]() {
    if (!undoPushed) {
      adapter.PushUndoState("edit support");
      undoPushed = true;
    }
  };

  for (size_t row = 0; row < count; ++row) {
    auto it = scene.supports.find(request.rowUuids[row]);
    if (it == scene.supports.end())
      continue;
    const Support old = it->second;
    Support next = old;
    wxVariant value;
    const auto readText = [&](SupportColumn column) {
      request.table->GetValue(value, row, ColumnIndex(column));
      return std::string(value.GetString().ToUTF8());
    };

    if (reads(SupportColumn::Name))
      next.name = readText(SupportColumn::Name);
    if (reads(SupportColumn::Type))
      next.function = readText(SupportColumn::Type);
    if (reads(SupportColumn::DummyPreset)) {
      next.dummyPreset = readText(SupportColumn::DummyPreset);
      if (next.dummyPreset.empty()) {
        next.dummyProfileId.clear();
      } else if (old.dummyPreset != next.dummyPreset || old.dummyProfileId.empty()) {
        const auto profile = adapter.FindDummyProfileByDisplayName(next.dummyPreset);
        next.dummyProfileId = profile ? profile->id : "";
      }
    }
    if (reads(SupportColumn::Layer))
      layerdomain::PrepareLayerEdit(scene, next, readText(SupportColumn::Layer));
    if (reads(SupportColumn::HangPosition))
      next.positionName = readText(SupportColumn::HangPosition);

    next.transform = gui::ReadTableTransform<SupportColumn>(
        *request.table, row, old.transform, distanceUnit, request.editedColumn);
    const bool transformChanged = gui::TableTransformChanged(next.transform, old.transform);

    if (reads(SupportColumn::ChainLength)) {
      double chainLength;
      if (wxString::FromUTF8(readText(SupportColumn::ChainLength)).ToDouble(&chainLength) &&
          std::isfinite(chainLength) && chainLength >= 0 &&
          chainLength <= std::numeric_limits<float>::max())
        next.chainLength = static_cast<float>(chainLength);
    }

    if (reads(SupportColumn::Load)) {
      if (const auto parsed = Units::ParseWeightToKilograms(
              readText(SupportColumn::Load), weightUnit)) {
        next.loadKg = static_cast<float>(*parsed);
        const auto automatic = request.pendingAutomaticLoadByUuid.find(old.uuid);
        if (automatic != request.pendingAutomaticLoadByUuid.end()) {
          next.loadSource = ShouldUseAutomaticHoistLoad(
                                old.loadKg, next.loadKg, automatic->second)
                                ? "Auto"
                                : "Manual";
          if (next.loadSource == "Auto")
            next.loadKg = automatic->second;
        }
      }
    }

    if (editMotorData) {
      const auto oldEffective = ResolveEffectiveSupportData(
          old, FindPresetDefaults(adapter, old), FindFixtureDefaults(scene, old));
      const auto readWeight = [&](SupportColumn column, float effectiveValue,
                                  float originalValue, std::string &source,
                                  float &target) {
        if (!reads(column))
          return;
        const auto parsed = Units::ParseWeightToKilograms(readText(column), weightUnit);
        if (!parsed)
          return;
        source = ResolveHoistFieldDataSource(source, next.hoistDataSource);
        target = static_cast<float>(*parsed);
        // The inherited value can contain more precision than the table.
        if (Units::FormatWeightFromKilograms(target, weightUnit, Units::ValueFormatContext::Table) ==
            Units::FormatWeightFromKilograms(effectiveValue, weightUnit, Units::ValueFormatContext::Table))
          target = originalValue;
        else
          MarkNumericFieldManualIfEdited(target, effectiveValue, source, originalValue, target);
      };
      readWeight(SupportColumn::Capacity, oldEffective.capacityKg, old.capacityKg,
                 next.capacitySource, next.capacityKg);
      readWeight(SupportColumn::Weight, oldEffective.weightKg, old.weightKg,
                 next.weightSource, next.weightKg);

      if (reads(SupportColumn::Motor)) {
        next.motorNameSource =
            ResolveHoistFieldDataSource(next.motorNameSource, next.hoistDataSource);
        next.motorName = readText(SupportColumn::Motor);
        MarkTextFieldManualIfEdited(next.motorName, oldEffective.motorName,
                                    next.motorNameSource, old.motorName, next.motorName);
      }
      if (reads(SupportColumn::Function)) {
        next.hoistFunctionSource =
            ResolveHoistFieldDataSource(next.hoistFunctionSource, next.hoistDataSource);
        next.hoistFunction = NormalizeHoistFunction(readText(SupportColumn::Function));
        MarkTextFieldManualIfEdited(next.hoistFunction, oldEffective.hoistFunction,
                                    next.hoistFunctionSource, old.hoistFunction, next.hoistFunction);
      }
    }

    const bool supportChanged =
        old.name != next.name || old.function != next.function ||
        old.hoistFunction != next.hoistFunction ||
        old.motorName != next.motorName ||
        old.motorManufacturer != next.motorManufacturer ||
        old.motorModel != next.motorModel ||
        old.dummyProfileId != next.dummyProfileId ||
        old.dummyPreset != next.dummyPreset ||
        NormalizeHoistDataSource(old.hoistDataSource) !=
            NormalizeHoistDataSource(next.hoistDataSource) ||
        old.layer != next.layer || old.layerUuid != next.layerUuid || old.positionName != next.positionName ||
        transformChanged || old.chainLength != next.chainLength ||
        !Units::NearlyEqualWeightKilograms(old.capacityKg, next.capacityKg,
                                           0.001) ||
        !Units::NearlyEqualWeightKilograms(old.weightKg, next.weightKg, 0.001) ||
        !Units::NearlyEqualWeightKilograms(old.loadKg, next.loadKg, 0.001) ||
        old.loadSource != next.loadSource ||
        NormalizeHoistDataSource(old.motorNameSource) !=
            NormalizeHoistDataSource(next.motorNameSource) ||
        NormalizeHoistDataSource(old.motorManufacturerSource) !=
            NormalizeHoistDataSource(next.motorManufacturerSource) ||
        NormalizeHoistDataSource(old.motorModelSource) !=
            NormalizeHoistDataSource(next.motorModelSource) ||
        NormalizeHoistDataSource(old.capacitySource) !=
            NormalizeHoistDataSource(next.capacitySource) ||
        NormalizeHoistDataSource(old.weightSource) !=
            NormalizeHoistDataSource(next.weightSource) ||
        NormalizeHoistDataSource(old.hoistFunctionSource) !=
            NormalizeHoistDataSource(next.hoistFunctionSource);
    const bool weightChanged = !Units::NearlyEqualWeightKilograms(
        old.weightKg, next.weightKg, 0.001);
    if (!supportChanged)
      continue;

    pushUndoIfNeeded();
    result.anyChanged = true;
    if (weightChanged) {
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
          scene, MvrNodeType::Support, it->second.uuid,
          requestedWorldTransform);
    if (old.positionName != next.positionName && !it->second.position.empty())
      scene.positions[it->second.position] = it->second.positionName;
  }
  return result;
}

} // namespace SupportTableEditService
