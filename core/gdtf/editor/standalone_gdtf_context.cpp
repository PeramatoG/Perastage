#include "standalone_gdtf_context.h"

#include "filesystem_path_utils.h"

namespace gdtf {

// Builds a standalone-file context through shared read services without project
// dependencies.
GdtfEditorContext
BuildStandaloneGdtfEditorContext(const std::filesystem::path &sourcePath,
                                 GdtfWritePolicy writePolicy) {
  return MakeStandaloneContext(LoadGdtfDocument(sourcePath), writePolicy);
}

GdtfEditorContext MakeStandaloneContext(GdtfDocument document, GdtfWritePolicy writePolicy) {
  const auto sourcePath = document.SourcePath();
  GdtfEditorContext context;
  context.kind = GdtfEditorContextKind::StandaloneFile;
  context.sourcePath = sourcePath;
  context.sourceKind = GdtfSourceKind::StandaloneExternalFile;
  context.writePolicy = writePolicy;
  context.document = std::move(document);
  const auto &description = context.document.Description();
  context.editingAllowed = context.document.Valid() &&
      (description.dataVersion == "1.2" || description.dataVersion == "1.1" ||
       description.dataVersion == "1.0") &&
      (writePolicy == GdtfWritePolicy::OverwriteOwnedFile ||
       writePolicy == GdtfWritePolicy::SaveAsNewStandaloneFile);
  context.stableHostId = PathUtils::PathToUtf8(sourcePath);
  context.hostLabel = PathUtils::PathToUtf8(sourcePath.filename());
  context.initialValues.fixtureTypeName = description.fixtureTypeName;
  context.initialValues.manufacturer = description.manufacturer;
  context.initialValues.shortName = description.shortName;
  context.initialValues.longName = description.longName;
  context.initialValues.fixtureTypeDescription = description.description;
  if (description.weightKgPresent) context.initialValues.weightKg = description.weightKg;
  context.initialValues.powerConsumptionW = description.electricalPower.planningW;
  if (!description.dmxModeNames.empty())
    context.initialValues.modeName = description.dmxModeNames.front();
  context.initialValues.sourceFileReference =
      context.hostLabel;
  const auto documentCapability = context.editingAllowed
                                      ? MakeDocumentEditCapability()
                                      : MakeReadOnlyCapability(
                                            GdtfFieldValueKind::DocumentValue);
  context.fieldCapabilities[GdtfFieldId::FixtureTypeName] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::Manufacturer] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::ShortName] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::LongName] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::FixtureTypeDescription] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::Weight] = documentCapability;
  context.fieldCapabilities[GdtfFieldId::PowerConsumption] =
      description.electricalPower.canCorrectInput ? documentCapability :
      MakeReadOnlyCapability(GdtfFieldValueKind::DocumentValue);
  context.fieldCapabilities[GdtfFieldId::ModeName] =
      MakeReadOnlyCapability(GdtfFieldValueKind::ContextSelection);
  context.fieldCapabilities[GdtfFieldId::SourceFileReference] =
      MakeReadOnlyCapability(GdtfFieldValueKind::ContextSelection);
  return context;
}

// Builds a standalone edit session without creating windows or registering file
// associations.
GdtfEditSession
BuildStandaloneGdtfEditSession(const std::filesystem::path &sourcePath,
                               GdtfWritePolicy writePolicy) {
  return GdtfEditSession(
      BuildStandaloneGdtfEditorContext(sourcePath, writePolicy));
}

} // namespace gdtf
