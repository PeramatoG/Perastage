#include "fixture_gdtf_apply_services.h"
#include "configmanager.h"
#include "fixture_network_reference.h"

#include "gdtf_mutation_audit.h"
#include "inspection/xml_schema_validation.h"
#include "gdtf_archive_reader.h"
#include "gdtf_description_reader.h"
#include "gdtfdictionary.h"
#include "fixture_gdtf_derivative_publication.h"
#include "gdtfloader.h"
#include "filesystem_path_utils.h"
#include "guiconfigservices.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>
#include <wx/intl.h>

namespace {

// Adds a changed fixture document field label when the request contains it.
void AddChangedDocumentFieldLabel(const gdtf::GdtfApplyRequest &request,
                                  gdtf::GdtfFieldId field, const char *label,
                                  std::vector<std::string> &labels) {
  if (request.changedDocumentFields.count(field) > 0)
    labels.emplace_back(label);
}

// Joins changed fixture document field labels for revision text.
std::string JoinDocumentFieldLabels(const std::vector<std::string> &labels) {
  std::string joined;
  for (size_t i = 0; i < labels.size(); ++i) {
    if (i > 0)
      joined += (i + 1 == labels.size()) ? " and " : ", ";
    joined += labels[i];
  }
  return joined;
}

// Builds a concise revision summary for fixture document mutations.
std::string BuildFixtureDocumentRevisionText(
    const gdtf::GdtfApplyRequest &request) {
  std::vector<std::string> labels;
  AddChangedDocumentFieldLabel(request,
                               gdtf::GdtfFieldId::FixtureTypeDescription,
                               "FixtureType Description", labels);
  AddChangedDocumentFieldLabel(request, gdtf::GdtfFieldId::Weight, "Weight",
                               labels);
  AddChangedDocumentFieldLabel(request,
                               gdtf::GdtfFieldId::PowerConsumption,
                               "PowerConsumption", labels);
  if (labels.empty())
    return "Updated GDTF fixture type document fields from Perastage";
  return "Updated GDTF " + JoinDocumentFieldLabels(labels) + " from Perastage";
}

// Joins mutation diagnostics into one actionable service message.
std::string BuildMutationDiagnostic(const std::filesystem::path &path,
                                    const GdtfDocumentMutationResult &result) {
  std::ostringstream out;
  out << "Could not publish GDTF document mutation for '"
      << PathUtils::PathToUtf8(path) << "'";
  if (!result.errors.empty()) {
    out << ": ";
    for (size_t i = 0; i < result.errors.size(); ++i) {
      if (i > 0)
        out << "; ";
      out << result.errors[i];
    }
  }
  if (!result.warnings.empty()) {
    out << " Warnings: ";
    for (size_t i = 0; i < result.warnings.size(); ++i) {
      if (i > 0)
        out << "; ";
      out << result.warnings[i];
    }
  }
  return out.str();
}

} // namespace

namespace gui {

// Builds the GUI-hosted service bridge used by the non-GUI fixture adapter.
gdtf::ProjectFixtureGdtfApplyServices MakeFixtureGdtfApplyServices(
    const ConfigManager &config) {
  gdtf::ProjectFixtureGdtfApplyServices services;
  services.checkWriteTargets = [&config](std::span<const std::string> uuids)
      -> std::optional<std::string> {
    std::vector<perastage::scene_identity::ObjectReference> targets;
    targets.reserve(uuids.size());
    for (const auto &uuid : uuids)
      targets.push_back({perastage::scene_identity::ObjectKind::Fixture, uuid});
    if (config.GetSceneAccessIndex().Validate(targets, false, false))
      return std::string(_("The selection contains protected scene elements.").ToUTF8());
    return std::nullopt;
  };
  services.inspectNetworks = fixture_network::InspectReferences;
  services.readPlanningPower = [](const std::filesystem::path &path) {
    return gdtf::ReadGdtfDescription(gdtf::ReadGdtfArchive(path).descriptionXml).electricalPower.planningW;
  };
  services.readWeight = [](const std::filesystem::path &path) -> std::optional<float> {
    const auto description = gdtf::ReadGdtfDescription(gdtf::ReadGdtfArchive(path).descriptionXml);
    if (description.weightKgPresent) return description.weightKg;
    return std::nullopt;
  };
  services.canWritePlanningPower = [](const std::filesystem::path &path) {
    const auto archive = gdtf::ReadGdtfArchive(path);
    return archive.Success() && gdtf::ReadGdtfDescription(archive.descriptionXml).electricalPower.canCorrectInput;
  };
  services.modeExists = [](const std::filesystem::path &path,
                           const std::string &mode) {
    const auto modes = GetGdtfModes(PathUtils::PathToUtf8(path));
    return std::count(modes.begin(), modes.end(), mode) == 1;
  };
  services.channelCount = [](const std::filesystem::path &path,
                             const std::string &mode) {
    return GetGdtfModeChannelCount(PathUtils::PathToUtf8(path), mode);
  };
  services.writeDocumentMutation = [](const std::filesystem::path &path,
                                       const gdtf::GdtfApplyRequest &request,
                                       std::string &diagnostic) {
    GdtfDocumentMutationRequest mutation;
    mutation.descriptionSet = request.changedDocumentFields.count(
                                  gdtf::GdtfFieldId::FixtureTypeDescription) > 0;
    mutation.description = request.values.fixtureTypeDescription.value_or(std::string());
    mutation.weightSet = request.changedDocumentFields.count(gdtf::GdtfFieldId::Weight) > 0;
    mutation.weightKg = request.values.weightKg.value_or(0.0f);
    mutation.powerSet = request.changedDocumentFields.count(
                            gdtf::GdtfFieldId::PowerConsumption) > 0;
    mutation.powerW = request.values.powerConsumptionW.value_or(0.0f);
    mutation.createFixtureVariant = request.createFixtureVariant;
    mutation.revisionText = BuildFixtureDocumentRevisionText(request);
    const GdtfDocumentMutationResult result = MutateGdtfDocumentWithResult(
        PathUtils::PathToUtf8(path), mutation,
        GdtfMutationAudit::BuildPerastageModifiedBy());
    if (result.success && mutation.powerSet) {
      const auto archive = gdtf::ReadGdtfArchive(path);
      const auto snapshot = gdtf::ReadGdtfDescription(archive.descriptionXml);
      if (!archive.Success() || !snapshot.Success() || snapshot.electricalPower.planningW != mutation.powerW) {
        diagnostic = "The corrected GDTF could not be read back.";
        return false;
      }
      if (snapshot.dataVersion == "1.2") {
        using namespace perastage::inspection;
        const auto check = ValidateXmlAgainstSchema(archive.descriptionXml, Gdtf12Schema());
        if (check.schema.status != ValidationStatus::Valid) {
          diagnostic = "The corrected GDTF failed 1.2 validation.";
          if (!check.schema.diagnostics.empty()) diagnostic += " " + check.schema.diagnostics.front().message;
          return false;
        }
      }
    }
    if (!result.success)
      diagnostic = BuildMutationDiagnostic(path, result);
    return result.success && result.changed;
  };
  services.prepareDerivative = [](const std::filesystem::path &source,
                                 const std::string &fixtureType,
                                 const std::string &,
                                 fixture_gdtf::PreparedDerivative &prepared,
                                 std::string &diagnostic) {
    if (fixtureType.empty()) {
      diagnostic = "Fixture type context is required to create a derivative.";
      return false;
    }
    const MvrScene &scene = GetDefaultGuiConfigServices().Project().GetScene();
    return fixture_gdtf::PrepareProjectDerivative(
        source, PathUtils::PathFromUtf8(scene.basePath),
        GdtfDictionary::BuildPerastageCanonicalGdtfFileName(
            PathUtils::PathToUtf8(source)),
        prepared, diagnostic, true);
  };
  services.publishDerivative = fixture_gdtf::PublishPreparedDerivative;
  services.discardDerivative = fixture_gdtf::DiscardPreparedDerivative;
  return services;
}

} // namespace gui
