#include "basic_definition.h"
#include "source_fingerprint.h"
#include "file_import_utils.h"
#include "gdtf_document_mutation.h"
#include "gdtf_canonicalizer.h"
#include "inspection/gdtf_inspection.h"
#include "runtime_storage.h"
#include "uuidutils.h"

#include <algorithm>
#include <cctype>

namespace gdtf {
namespace fs = std::filesystem;
namespace {
using Field = GdtfFieldId;
using namespace perastage::inspection;

struct Cleanup {
  fs::path path;
  ~Cleanup() {
    std::error_code ec;
    fs::remove(path, ec);
  }
};

bool Inside(fs::path parent, const fs::path &root) {
  std::error_code ec;
  if (root.empty() || !fs::exists(root, ec)) return bool(ec);
  while (!parent.empty()) {
    if (fs::equivalent(parent, root, ec) || ec) return true;
    if (parent == parent.root_path()) break;
    parent = parent.parent_path();
  }
  return false;
}

DocumentMutationRequest Mutation(const GdtfApplyRequest &draft) {
  const auto &v = draft.values;
  DocumentMutationRequest m;
  m.revisionText = "Updated";
  for (auto field : draft.changedDocumentFields) {
    switch (field) {
    case Field::FixtureTypeName: m.name = v.fixtureTypeName; break;
    case Field::ShortName: m.shortName = v.shortName; break;
    case Field::LongName: m.longName = v.longName; break;
    case Field::Manufacturer: m.manufacturer = v.manufacturer; break;
    case Field::FixtureTypeDescription:
      m.descriptionSet = true;
      m.description = v.fixtureTypeDescription.value_or("");
      break;
    case Field::Weight:
      m.weightSet = true;
      m.weightKg = v.weightKg.value_or(-1);
      break;
    case Field::PowerConsumption:
      m.powerSet = true;
      m.powerW = v.powerConsumptionW.value_or(-1);
      break;
    default: continue;
    }
    m.revisionText += m.revisionText == "Updated" ? " " : ", ";
    m.revisionText += FindGdtfFieldDescriptor(field)->displayName;
  }
  return m;
}

std::string Verify(const fs::path &stage, const GdtfEditSession &session) {
  auto report = InspectGdtf(stage);
  if (auto error = CheckDefinition(report); !error.empty()) return error;
  const auto standard = GdtfCanonicalizer::ValidateArchive(stage);
  if (!standard.success)
    return standard.errors.empty() ? "Invalid GDTF archive." : standard.errors.front();
  const auto &before = session.Document().Description();
  const auto &after = report.document->Description();
  if (!IsValidUuid(after.fixtureTypeId) || before.fixtureTypeId != after.fixtureTypeId ||
      before.dataVersion != after.dataVersion || after.fixtureTypeName.empty() ||
      !report.document->Archive().standardsCompliantDescriptionLocation)
    return "Invalid GDTF identity, version or description location.";
  if (after.revisions.size() != before.revisions.size() + (session.RequiresApply() ? 1 : 0))
    return "Unexpected revision count.";
  const auto reread = MakeStandaloneContext(std::move(*report.document), GdtfWritePolicy::ReadOnly);
  for (const auto &[field, capability] : session.Context().fieldCapabilities) {
    if (field == Field::SourceFileReference) continue;
    if (GetEditableValue(reread.initialValues, field) != GetEditableValue(session.CurrentValues(), field))
      return "Staged GDTF does not match the edited values.";
  }
  return {};
}

std::string Prepare(const fs::path &stage, const GdtfEditSession &session,
                    const GdtfApplyRequest &draft) {
  std::error_code ec;
  fs::permissions(stage, fs::perms::owner_write, fs::perm_options::add, ec);
  if (ec) return ec.message();
  if (session.RequiresApply()) {
    auto mutation = Mutation(draft);
    if (const auto &creation = session.Context().creation) {
      mutation.recordCreation = true;
      mutation.revisionText = creation->revision +
          (session.IsDirty() ? ". " + mutation.revisionText : "");
    }
    const auto result = MutateDocument(PathUtils::PathToUtf8(stage), mutation, "Perastage");
    if (!result.success || !result.changed)
      return result.errors.empty() ? "GDTF mutation failed." : result.errors.front();
  }
  return Verify(stage, session);
}

bool Current(const fs::path &source, const StandaloneSave &save) {
  return !save.openedVersion.empty() && !save.confirmedVersion.empty() &&
      FileVersion(source) == save.openedVersion &&
      FileVersion(save.destination) == save.confirmedVersion;
}
} // namespace

bool HasEmptyModeCollection(const GdtfDocument &document) {
  if (!document.Valid() || !document.Modes().empty()) return false;
  tinyxml2::XMLDocument xml;
  if (xml.Parse(document.Archive().descriptionXml.c_str()) != tinyxml2::XML_SUCCESS) return false;
  const auto *root = xml.FirstChildElement("GDTF");
  const auto *fixture = root ? root->FirstChildElement("FixtureType") : nullptr;
  const auto *modes = fixture ? fixture->FirstChildElement("DMXModes") : nullptr;
  return modes && !modes->FirstChildElement() && !modes->NextSiblingElement("DMXModes");
}

std::string CheckDefinition(const perastage::inspection::GdtfInspectionResult &report) {
  if (!report.Success()) return "Unable to inspect staged GDTF.";
  const auto &after = report.document->Description();
  for (const auto &check : report.validation) {
    if (check.layer == ValidationLayer::Schema && after.dataVersion != "1.2") continue;
    if (check.status == ValidationStatus::Valid) continue;
    // The schema permits an empty DMXModes collection on a passive device.
    if (check.layer == ValidationLayer::SemanticInteroperability &&
        HasEmptyModeCollection(*report.document) &&
        !check.diagnostics.empty() && std::ranges::all_of(check.diagnostics, [](const auto &d) {
          return d.severity < DiagnosticSeverity::Error || d.code == "gdtf.description.missing_usable_dmx_mode";
        })) continue;
    return check.diagnostics.empty() ? "GDTF validation failed." : check.diagnostics.front().message;
  }
  return {};
}

std::string FileVersion(const fs::path &path) {
  std::error_code ec;
  if (!fs::exists(path, ec)) return ec ? "" : "absent";
  if (!fs::is_regular_file(path, ec)) return {};
  const auto digest = FileImportUtils::ComputeFileSha256(path);
  return digest ? BuildGdtfSourceFingerprint(path) + "|" + *digest : "";
}

bool ExternalDestination(const fs::path &path, const ProtectedRoots &roots) {
  std::error_code ec;
  auto ext = PathUtils::PathToUtf8(path.extension());
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) { return std::tolower(ch); });
  if (ext != ".gdtf" || fs::is_symlink(path, ec)) return false;
  const auto parent = fs::canonical(path.parent_path(), ec);
  if (ec || Inside(parent, runtime_storage::GetPerastageRuntimeRoot())) return false;
  for (const auto &root : roots)
    if (Inside(parent, root)) return false;
  if (!fs::exists(path, ec)) return !ec;
  if (!fs::is_regular_file(path, ec) || fs::hard_link_count(path, ec) != 1) return false;
  constexpr auto writable = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
  return (fs::status(path, ec).permissions() & writable) != fs::perms::none && !ec;
}

std::string ValidateStandalone(const GdtfEditSession &session, const std::string &openedVersion) {
  const auto draft = session.BuildApplyRequest();
  if (draft.contextKind != GdtfEditorContextKind::StandaloneFile || !session.Context().editingAllowed)
    return "Unsupported or read-only GDTF.";
  const auto errors = session.Validate();
  if (!errors.empty()) return errors.front().message;
  if (openedVersion.empty() || FileVersion(draft.sourcePath) != openedVersion)
    return "File changed on disk. Reopen before validating.";
  runtime_storage::TemporaryWorkspace workspace("gdtf-validation");
  if (!workspace.IsValid()) return "Validation workspace unavailable.";
  const auto stage = workspace.Path() / "definition.gdtf";
  std::error_code ec;
  if (!fs::copy_file(draft.sourcePath, stage, ec)) return ec.message();
  return Prepare(stage, session, draft);
}

std::string PublishStandalone(const GdtfEditSession &session, const StandaloneSave &save) {
  const auto draft = session.BuildApplyRequest();
  const auto &source = draft.sourcePath;
  const auto &target = save.destination;
  if (draft.contextKind != GdtfEditorContextKind::StandaloneFile || !session.Context().editingAllowed)
    return "Unsupported or read-only GDTF.";
  const auto errors = session.Validate();
  if (!errors.empty()) return errors.front().message;
  if (!ExternalDestination(target, save.protectedRoots))
    return "Protected destination. Choose another file.";
  std::error_code ec;
  if (const auto &creation = session.Context().creation; creation && !creation->original.empty()) {
    if (PathUtils::BuildFilesystemIdentityKey(creation->original) == PathUtils::BuildFilesystemIdentityKey(target) ||
        fs::equivalent(creation->original, target, ec))
      return "Choose a destination different from the original definition.";
  }
  const bool same = fs::equivalent(source, target, ec);
  if (same && draft.writePolicy != GdtfWritePolicy::OverwriteOwnedFile)
    return "Choose a separate external file.";
  if (!Current(source, save)) return "File changed on disk. Reopen before saving.";
  if (same && !session.IsDirty()) return {};

  const auto stage = target.parent_path() / (GenerateUuid() + ".gdtf");
  if (!fs::copy_file(source, stage, ec)) return "Cannot stage the GDTF copy.";
  Cleanup cleanup{stage};
  if (auto error = Prepare(stage, session, draft); !error.empty()) return error;

  // Serialize the final comparison and rename across editor processes.
  auto lockPath = target;
  lockPath += ".perastage-lock";
  if (!fs::create_directory(lockPath, ec)) return "Cannot acquire destination lock.";
  Cleanup unlock{lockPath};
  if (!ExternalDestination(target, save.protectedRoots) || !Current(source, save))
    return "Source or destination changed during validation.";
  if (save.backup && fs::exists(target, ec)) {
    auto backup = target;
    backup += ".bak";
    if (!fs::copy_file(target, backup, ec)) return "Cannot create backup. Check for an existing .bak file.";
    if (!Current(source, save)) return "File changed during backup.";
  }
  std::string error;
  if (!ReplaceArchiveAtomically(stage, target, error)) return error;
  return {};
}
} // namespace gdtf
