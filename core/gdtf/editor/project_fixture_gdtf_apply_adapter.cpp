#include "project_fixture_gdtf_apply_adapter.h"

#include "filesystem_path_utils.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <system_error>
#include <utility>

namespace gdtf {
namespace {

// Reports whether a changed-field set includes a specific field.
bool ContainsField(const std::set<GdtfFieldId> &fields, GdtfFieldId field) {
  return fields.count(field) > 0;
}

// Checks whether all changed fields are owned by the fixture adapter.
bool HasOnlySupportedFields(const GdtfApplyRequest &request,
                            std::string &unsupportedField) {
  const std::set<GdtfFieldId> documentFields = {
      GdtfFieldId::FixtureTypeDescription, GdtfFieldId::Weight,
      GdtfFieldId::PowerConsumption};
  const std::set<GdtfFieldId> contextFields = {
      GdtfFieldId::FixtureTypeName, GdtfFieldId::SourceFileReference,
      GdtfFieldId::ModeName, GdtfFieldId::PowerConsumption};
  for (const auto field : request.changedDocumentFields) {
    if (!documentFields.count(field)) {
      unsupportedField = std::to_string(static_cast<int>(field));
      return false;
    }
  }
  for (const auto field : request.changedContextFields) {
    if (!contextFields.count(field)) {
      unsupportedField = std::to_string(static_cast<int>(field));
      return false;
    }
  }
  return true;
}

// Adds a validation message to a failed fixture apply result.
ProjectFixtureGdtfApplyResult Fail(std::string message) {
  ProjectFixtureGdtfApplyResult result;
  result.common.success = false;
  result.common.validationErrors.push_back(message);
  result.common.diagnostics.push_back(std::move(message));
  return result;
}

// Returns a human-readable position name for hoist recalculation diagnostics.
std::string EffectivePositionName(const Fixture &fixture) {
  return fixture.positionName.empty() ? "Unassigned" : fixture.positionName;
}

// Never mutate the bound file. It may be external or referenced by undo.
std::string StageDefinition(const ProjectFixtureGdtfApplyServices &services,
                            const ProjectFixtureGdtfApplyInput &input,
                            const ProjectFixtureGdtfApplyResult &result,
                            fixture_gdtf::PreparedDerivative &prepared) {
  const auto &request = input.request;
  if (request.writePolicy != GdtfWritePolicy::CreateDerivativeBeforeMutation)
    return "Project fixture edits require a private derivative.";
  if (!services.prepareDerivative || !services.publishDerivative ||
      !services.discardDerivative || !services.writeDocumentMutation)
    return "Derivative publication services are not available.";
  std::string diagnostic;
  if (!services.prepareDerivative(request.sourcePath, result.resultingType,
                                  result.resultingMode, prepared, diagnostic))
    return diagnostic.empty() ? "Could not prepare a private GDTF derivative." : diagnostic;
  for (const auto &[id, member] : *input.fixtures) {
    std::error_code ec;
    const auto bound = PathUtils::ResolveSceneResourcePath(member.gdtfSpec, input.sceneRoot);
    if (member.gdtfSpec == prepared.publishedReference ||
        (!bound.empty() && PathUtils::AreFilesystemPathsEquivalent(
            bound, prepared.publishedPath, ec)) || ec) {
      services.discardDerivative(prepared);
      return "The destination is already bound to a fixture or cannot be verified.";
    }
  }
  if (!services.writeDocumentMutation(prepared.workingPath, request, diagnostic)) {
    services.discardDerivative(prepared);
    return diagnostic.empty() ? "Could not update GDTF document fields." : diagnostic;
  }
  return {};
}

} // namespace

// Stores the injected non-GUI services used by the fixture apply adapter.
ProjectFixtureGdtfApplyAdapter::ProjectFixtureGdtfApplyAdapter(
    ProjectFixtureGdtfApplyServices services)
    : services_(std::move(services)) {}

// Resolve the original resource before allocating any destination. Bindings
// may differ by relative path, native spelling or filesystem alias.
FixtureEditPlan ProjectFixtureGdtfApplyAdapter::Plan(const ProjectFixtureGdtfApplyInput &input) {
  FixtureEditPlan plan;
  const auto &request = input.request;
  if (!input.fixtures || !input.fixtures->contains(request.stableHostId)) {
    plan.error = "Missing fixture binding.";
    return plan;
  }
  const auto &owner = input.fixtures->at(request.stableHostId);
  const auto resolve = [&](const Fixture &f) {
    return PathUtils::ResolveSceneResourcePath(f.gdtfSpec, input.sceneRoot);
  };
  const auto source = resolve(owner);
  std::error_code ec;
  if (owner.gdtfSpec.empty() || source.empty() ||
      !PathUtils::AreFilesystemPathsEquivalent(source, request.sourcePath, ec) || ec) {
    plan.error = "The selected GDTF does not match the project binding.";
    return plan;
  }
  for (const auto &[id, f] : *input.fixtures) {
    if (f.gdtfSpec.empty()) continue;
    const auto path = resolve(f);
    if (path.empty()) {
      if (f.gdtfSpec == owner.gdtfSpec) plan.error = "Invalid project binding.";
      continue;
    }
    if (PathUtils::AreFilesystemPathsEquivalent(source, path, ec))
      plan.users.push_back(id);
    if (ec) plan.error = "Ambiguous project GDTF binding.";
  }
  std::sort(plan.users.begin(), plan.users.end());
  plan.targets = request.createFixtureVariant ? std::vector{request.stableHostId} : plan.users;
  return plan;
}

// Applies a session request to fixture project data after policy preflight.
ProjectFixtureGdtfApplyResult ProjectFixtureGdtfApplyAdapter::Apply(
    const ProjectFixtureGdtfApplyInput &input) const {
  const auto &request = input.request;
  if (request.contextKind != GdtfEditorContextKind::ProjectFixture)
    return Fail("GDTF apply request is not bound to a project fixture.");
  if (request.stableHostId.empty())
    return Fail("GDTF apply request is missing a stable fixture UUID.");
  if (!input.fixtures)
    return Fail("Fixture apply input is missing project fixture data.");
  auto targetIt = input.fixtures->find(request.stableHostId);
  if (targetIt == input.fixtures->end())
    return Fail("Target fixture UUID was not found.");
  std::string unsupportedField;
  if (!HasOnlySupportedFields(request, unsupportedField))
    return Fail("Fixture apply request contains unsupported field: " +
                unsupportedField + ".");

  if (ContainsField(request.changedDocumentFields, GdtfFieldId::PowerConsumption) && !request.values.powerConsumptionW)
    return Fail("A GDTF power correction requires an explicit numeric value.");
  if (ContainsField(request.changedDocumentFields, GdtfFieldId::PowerConsumption) &&
      services_.canWritePlanningPower && !services_.canWritePlanningPower(request.sourcePath)) {
    auto corrected = input;
    corrected.request.changedDocumentFields.erase(GdtfFieldId::PowerConsumption);
    corrected.request.changedContextFields.insert(GdtfFieldId::PowerConsumption);
    auto retained = Apply(corrected);
    retained.common.diagnostics.push_back("Planning power was retained as a project override; the GDTF has no safe canonical electrical write target.");
    return retained;
  }
  const bool descriptionChanged = ContainsField(
      request.changedDocumentFields, GdtfFieldId::FixtureTypeDescription);
  const bool weightChanged = ContainsField(request.changedDocumentFields, GdtfFieldId::Weight);
  const bool powerChanged = ContainsField(request.changedDocumentFields, GdtfFieldId::PowerConsumption);
  const bool powerOverrideChanged = ContainsField(request.changedContextFields, GdtfFieldId::PowerConsumption);
  const bool documentChanged = descriptionChanged || weightChanged || powerChanged;
  const bool typeChanged = ContainsField(request.changedContextFields, GdtfFieldId::FixtureTypeName);
  const bool sourceChanged = ContainsField(request.changedContextFields, GdtfFieldId::SourceFileReference);
  const bool modeChanged = ContainsField(request.changedContextFields, GdtfFieldId::ModeName);

  if (weightChanged && !request.values.weightKg)
    return Fail("A weight edit requires a numeric value.");
  if (documentChanged && sourceChanged)
    return Fail("Apply or discard the source change before editing the definition.");
  FixtureEditPlan plan;
  plan.targets = {request.stableHostId};
  if (documentChanged) {
    plan = Plan(input);
    if (!plan.error.empty()) return Fail(plan.error);
    if (input.preview && *input.preview != plan) return Fail("Fixture bindings changed.");
  }
  const Fixture original = targetIt->second;
  const std::string resultingType = request.values.fixtureTypeName.value_or(original.typeName);
  const std::string resultingMode = request.values.modeName.value_or(original.gdtfMode);
  const std::string resultingSource = sourceChanged ? request.values.sourceFileReference.value_or("") : original.gdtfSpec;
  const float resultingWeight = request.values.weightKg.value_or(original.weightKg);
  const float resultingPower = request.values.powerConsumptionW.value_or(original.powerConsumptionW);

  if (!services_.checkWriteTargets)
    return Fail("Project fixture editing requires an access policy.");
  if (auto denial = services_.checkWriteTargets(plan.targets))
    return Fail(*denial);

  if (resultingType.empty())
    return Fail("Fixture type name cannot be empty.");
  if (!std::isfinite(resultingWeight) || resultingWeight < 0.0f)
    return Fail("Weight must be finite and non-negative.");
  if (!std::isfinite(resultingPower) || resultingPower < 0.0f)
    return Fail("Power consumption must be finite and non-negative.");

  std::error_code ec;
  if ((documentChanged || sourceChanged || modeChanged) &&
      (request.sourcePath.empty() || !std::filesystem::is_regular_file(request.sourcePath, ec)))
    return Fail("Resolved GDTF source path is not an existing regular file.");

  if (sourceChanged || documentChanged) {
    for (const auto &uuid : plan.targets) {
      const auto &fixture = input.fixtures->at(uuid);
      const auto &mode = uuid == request.stableHostId ? resultingMode : fixture.gdtfMode;
      if (documentChanged && !mode.empty() &&
          (!services_.modeExists || !services_.modeExists(request.sourcePath, mode)))
        return Fail("Incompatible fixture mode: " + mode);
      auto check = fixture_network::CheckBindingReference(fixture, resultingSource);
      if (check) check = services_.inspectNetworks ? services_.inspectNetworks(fixture, request.sourcePath)
          : fixture_network::CheckReferences(fixture, std::nullopt);
      if (!check) {
        auto failed = Fail(check.detail);
        failed.networkConflict = check;
        return failed;
      }
    }
  }
  std::unordered_map<std::string, Fixture> preparedUpdates;

  ProjectFixtureGdtfApplyResult result;
  result.common.success = true;
  result.common.resultingGdtfPath = request.sourcePath;
  result.resultingType = resultingType;
  result.resultingMode = resultingMode;
  result.resultingSourceReference = resultingSource;
  result.resultingWeightKg = resultingWeight;
  result.resultingPowerConsumptionW = resultingPower;

  if ((modeChanged || sourceChanged || documentChanged) && !resultingMode.empty() &&
      (!services_.modeExists || !services_.modeExists(request.sourcePath, resultingMode)))
    return Fail("Selected GDTF mode does not exist in the resolved document.");
  if ((modeChanged || sourceChanged || documentChanged) && !resultingMode.empty() && services_.channelCount)
    result.derivedChannelCount = services_.channelCount(request.sourcePath, resultingMode);

  fixture_gdtf::PreparedDerivative preparedDerivative;
  if (documentChanged) {
    const auto error = StageDefinition(services_, input, result, preparedDerivative);
    if (!error.empty()) return Fail(error);
    result.common.derivativeCreated = true;
    result.common.resultingGdtfPath = preparedDerivative.publishedPath;
    result.resultingSourceReference = preparedDerivative.publishedReference;
    result.physicalPropertiesWritten = true;
    result.externalFileCreatedOrModified = true;
    result.common.changedGdtfFields = request.changedDocumentFields;
  }

  Fixture preparedTarget = original;
  preparedTarget.typeName = resultingType;
  preparedTarget.gdtfMode = resultingMode;
  preparedTarget.gdtfSpec = result.resultingSourceReference;
  if (sourceChanged && !preparedTarget.package.Matches(preparedTarget.gdtfSpec))
    preparedTarget.package = {preparedTarget.gdtfSpec, gdtf_package::Leaf(preparedTarget.gdtfSpec),
                              "local", {}};
  if (sourceChanged && services_.readPlanningPower)
    preparedTarget.SetSourcePlanningPower(services_.readPlanningPower(request.sourcePath));
  if (sourceChanged && services_.readWeight) {
    if (const auto weight = services_.readWeight(request.sourcePath); weight && *weight != original.weightKg) {
      preparedTarget.weightKg = result.resultingWeightKg = *weight;
      result.weightChangedFixtureUuids.insert(request.stableHostId);
      result.changedWeightPositionNames.insert(EffectivePositionName(original));
    }
  }
  result.contextSelectionChanged = typeChanged || sourceChanged || modeChanged || result.common.derivativeCreated;

  if (documentChanged) {
    for (const auto &uuid : plan.targets) {
      Fixture updated = uuid == request.stableHostId ? preparedTarget : input.fixtures->at(uuid);
      if (weightChanged && updated.weightKg != resultingWeight) {
        result.weightChangedFixtureUuids.insert(uuid);
        result.changedWeightPositionNames.insert(EffectivePositionName(updated));
      }
      updated.gdtfSpec = result.resultingSourceReference;
      updated.package = {updated.gdtfSpec, gdtf_package::Leaf(updated.gdtfSpec), "perastage", {}};
      if (weightChanged) updated.weightKg = resultingWeight;
      if (powerChanged) {
        updated.SetSourcePlanningPower(resultingPower);
      }
      if (weightChanged || powerChanged) {
        updated.physicalPropertiesDirty = updated.planningPowerOverrideW.has_value();
        updated.physicalPropertiesSource = updated.physicalPropertiesDirty
            ? FixturePhysicalPropertiesSource::Manual : FixturePhysicalPropertiesSource::Gdtf;
      }
      preparedUpdates.emplace(uuid, std::move(updated));
      result.affectedFixtureUuids.insert(uuid);
    }
    result.physicalPropagationOccurred = !result.affectedFixtureUuids.empty();
  } else if (result.contextSelectionChanged || powerOverrideChanged) {

    preparedUpdates.emplace(request.stableHostId, std::move(preparedTarget));
    result.affectedFixtureUuids.insert(request.stableHostId);
  }

  if (powerOverrideChanged) {
    auto &target = preparedUpdates[request.stableHostId];
    if (target.uuid.empty()) target = preparedTarget;
    if (request.values.powerConsumptionW) target.SetPlanningPowerOverride(*request.values.powerConsumptionW);
    else {
      target.planningPowerOverrideW.reset();
      target.SetSourcePlanningPower(preparedTarget.sourcePowerConsumptionW);
    }
    result.resultingPowerConsumptionW = target.powerConsumptionW;
  }
  const bool changed = documentChanged || result.contextSelectionChanged || powerOverrideChanged;
  result.common.projectInstanceResynchronizationRequired = changed;
  result.common.viewerRefreshRequired = changed;
  result.common.hoistLoadRecalculationRequired = !result.changedWeightPositionNames.empty();
  result.common.projectDirtyStateMustBeUpdated = changed;
  if (documentChanged) {
    std::string diagnostic;
    if ((input.stillCurrent && !input.stillCurrent()) || Plan(input) != plan ||
        services_.checkWriteTargets(plan.targets) ||
        !services_.publishDerivative(preparedDerivative, diagnostic)) {
      services_.discardDerivative(preparedDerivative);
      return Fail(diagnostic.empty() ? "Could not validate and publish the GDTF derivative." : diagnostic);
    }
  }
  result.updatedFixtures = std::move(preparedUpdates);
  return result;
}

} // namespace gdtf
