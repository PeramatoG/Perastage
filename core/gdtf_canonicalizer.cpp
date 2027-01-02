#include "wx_path_utils.h"
#include "gdtf_canonicalizer.h"
#include "archive_staging_directory.h"
#include "archive_zip_transfer.h"
#include "project_archive_publication.h"
#include "runtime_storage.h"

#include "gdtf_mutation_audit.h"
#include "gdtf_fixture_type_vocabulary.h"
#include "uuidutils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <memory>
#include <sstream>
#include <unordered_set>

#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace fs = std::filesystem;

namespace GdtfCanonicalizer {
namespace {

constexpr const char *kCanonicalizationRevisionText =
    "Canonicalized GDTF structure for Perastage export";
struct ZipEntryData {
  std::string name;
  std::string bytes;
  bool canonicalName = true;
  fs::path staged;
};

// Returns a lowercase copy for case-insensitive comparisons.
std::string Lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

// Normalizes ZIP entry separators and removes leading relative prefixes.
std::string NormalizeArchivePath(std::string value) {
  std::replace(value.begin(), value.end(), '\\', '/');
  while (value.rfind("./", 0) == 0)
    value.erase(0, 2);
  while (!value.empty() && value.front() == '/')
    value.erase(value.begin());
  return value;
}

// Returns the filename portion of a normalized archive entry path.
std::string ArchiveFileName(const std::string &value) {
  const std::string normalized = NormalizeArchivePath(value);
  const size_t slash = normalized.find_last_of('/');
  return slash == std::string::npos ? normalized : normalized.substr(slash + 1);
}

using namespace perastage::archive;

// Keeps XML and small resources in memory and streams large assets to a
// workspace. Every entry is validated before an output archive can publish.
bool ReadZipEntries(const fs::path &path, const fs::path &staging,
                    std::vector<ZipEntryData> &entries, Result &result,
                    bool stageResources = true) {
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(path));
  if (!input.IsOk()) {
    result.errors.push_back("Could not open GDTF archive: " + path.string());
    return false;
  }
  zip::BoundedZip reader(input, GdtfLimits);
  zip::DiskHeadroom disk(staging);
  std::uint64_t retained = 0;
  while (auto entry = reader.Next()) {
    if (entry->IsDir()) continue;
    ZipEntryData data;
    const auto logicalName = entry->GetName(wxPATH_UNIX);
    const auto name = logicalName.ToUTF8();
    const std::string originalName = name ? std::string(name.data(), name.length()) : std::string();
    data.name = NormalizeArchivePath(originalName);
    data.canonicalName = data.name == originalName;
    const bool description = Lower(ArchiveFileName(data.name)) == "description.xml";
    const auto available = GdtfLimits.retainedBytes - retained;
    const auto inMemory = description ? std::min(GdtfXmlBytes, available)
        : std::min(16 * MiB, available - std::min(GdtfXmlBytes, available));
    std::ofstream spool;
    const auto read = reader.Read([&](const char *bytes, std::size_t count) {
      if (!description && !stageResources) return true;
      if (!description && !spool.is_open() && count > inMemory - data.bytes.size()) {
        data.staged = staging / std::to_string(entries.size());
        spool.open(data.staged, std::ios::binary);
        if (!spool || !disk.Reserve(data.bytes.size())) return false;
        spool.write(data.bytes.data(), static_cast<std::streamsize>(data.bytes.size()));
        std::string{}.swap(data.bytes);
      }
      if (!spool.is_open()) {
        data.bytes.append(bytes, count);
        return true;
      }
      if (!spool || !disk.Reserve(count)) return false;
      spool.write(bytes, static_cast<std::streamsize>(count));
      return static_cast<bool>(spool);
    }, description ? inMemory : GdtfLimits.entryBytes);
    const bool finalized = !spool.is_open() || zip::FinishOutput(spool);
    if (!read || !finalized) {
      const auto status = reader.Good() ? zip::TransferStatus::WriteError : reader.Status();
      result.errors.push_back(data.name + ": " + zip::TransferMessage(status));
      return false;
    }
    retained += data.bytes.size();
    entries.push_back(std::move(data));
  }
  if (!reader.Good()) result.errors.push_back(zip::TransferMessage(reader.Status()));
  return reader.Good();
}

// Writes all entries to a ZIP archive in stable path order.
bool WriteZipEntries(const fs::path &destination, std::vector<ZipEntryData> &entries,
                     Result &result) {
  std::stable_sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
    if (a.name == "description.xml")
      return b.name != "description.xml";
    if (b.name == "description.xml")
      return false;
    return a.name < b.name;
  });

  StagingDirectory staging(destination.parent_path());
  if (!staging.Valid()) {
    result.errors.push_back("Could not create GDTF publication staging directory.");
    return false;
  }
  const auto path = staging.Path() / "archive.gdtf";
  wxFileOutputStream output(WxPathUtils::WxStringFromFilesystemPath(path));
  if (!output.IsOk()) {
    result.errors.push_back("Could not create canonical GDTF archive: " +
                            path.string());
    return false;
  }
  wxZipOutputStream zip(output);
  for (const ZipEntryData &data : entries) {
    auto *entry = new wxZipEntry(data.name);
    // Generated ZIP metadata must not change nested GDTF payloads between
    // canonical PSTG and standalone MVR publication of the same snapshot.
    entry->SetDateTime(wxDateTime(1, wxDateTime::Jan, 1980));
    entry->SetMethod(wxZIP_METHOD_DEFLATE);
    if (!zip.PutNextEntry(entry)) {
      result.errors.push_back("Could not create GDTF archive entry: " +
                              data.name);
      return false;
    }
    if (!data.staged.empty()) {
      std::ifstream input(data.staged, std::ios::binary);
      std::array<char, 64 * 1024> buffer;
      while (zip.IsOk() && (input.read(buffer.data(), buffer.size()) || input.gcount()))
        zip.Write(buffer.data(), static_cast<std::size_t>(input.gcount()));
      if (!input.eof() || input.bad()) {
        result.errors.push_back("Could not read staged GDTF resource: " + data.name);
        return false;
      }
    } else if (!data.bytes.empty()) {
      zip.Write(data.bytes.data(), data.bytes.size());
    }
    if (!zip.IsOk() || !zip.CloseEntry()) {
      result.errors.push_back("Could not write GDTF archive entry: " +
                              data.name);
      return false;
    }
  }
  if (!zip.Close() || !output.Close()) {
    result.errors.push_back("Could not finalize GDTF archive: " +
                            path.string());
    return false;
  }
  std::string error;
  if (!project_archive::Publish(path, destination, error)) {
    result.errors.push_back("Could not publish GDTF archive: " + error);
    return false;
  }
  return true;
}

// Checks whether a string is a valid GUID token.
bool IsValidGuid(const std::string &value) {
  if (value.size() != 36)
    return false;
  for (size_t i = 0; i < value.size(); ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (value[i] != '-')
        return false;
    } else if (!std::isxdigit(static_cast<unsigned char>(value[i]))) {
      return false;
    }
  }
  return true;
}

// Appends a diagnostic with optional source context.
void AddError(Result &result, const Options &options, const std::string &message) {
  if (options.sourceLabel.empty())
    result.errors.push_back(message);
  else
    result.errors.push_back(options.sourceLabel + ": " + message);
}

// Builds a deterministic UUID from stable FixtureType data.
std::string BuildStableFixtureTypeId(const tinyxml2::XMLElement *fixtureType,
                                     const Options &options) {
  std::ostringstream seed;
  if (!options.stableIdSeed.empty())
    seed << options.stableIdSeed << '|';
  if (fixtureType) {
    for (const char *attr : {"Manufacturer", "Name", "ShortName", "LongName", "Description"}) {
      if (const char *value = fixtureType->Attribute(attr))
        seed << attr << '=' << value << '|';
    }
  }
  const std::string text = seed.str().empty() ? "Perastage GDTF" : seed.str();
  return DeriveDeterministicUuid(text);
}

// Returns true when a FixtureType child name is standard.
bool IsStandardFixtureTypeChild(const char *name) {
  return gdtf::IsStandardFixtureTypeChild(name ? name : "");
}

// Returns the official order index for a FixtureType child.
int OrderIndex(const char *name) {
  return gdtf::FixtureTypeChildOrderIndex(name ? name : "");
}

// Serializes XML to a string for change detection.
std::string PrintDocument(tinyxml2::XMLDocument &doc) {
  tinyxml2::XMLPrinter printer;
  doc.Print(&printer);
  return printer.CStr();
}

// Removes only known Perastage-owned legacy metadata and reports the mutation.
bool RemoveKnownLegacyPerastageMetadata(tinyxml2::XMLElement *fixtureType) {
  bool changed = false;
  if (const char *editor = fixtureType->Attribute("Editor");
      editor && gdtf::IsLegacyPerastageEditorValue(editor)) {
    fixtureType->DeleteAttribute("Editor");
    changed = true;
  }
  for (tinyxml2::XMLElement *element = fixtureType->FirstChildElement(); element;) {
    tinyxml2::XMLElement *next = element->NextSiblingElement();
    if (std::string(element->Name()) == "PerastageMutationAudit") {
      fixtureType->DeleteChild(element);
      changed = true;
    }
    element = next;
  }
  return changed;
}

// Reorders FixtureType children to the official GDTF order.
bool ReorderFixtureTypeChildren(tinyxml2::XMLElement *fixtureType) {
  std::vector<tinyxml2::XMLNode *> ordered;
  int lastIndex = -1;
  bool changed = false;
  for (tinyxml2::XMLElement *child = fixtureType->FirstChildElement(); child;
       child = child->NextSiblingElement()) {
    const int index = OrderIndex(child->Name());
    if (index < 0)
      return false;
    if (index < lastIndex)
      changed = true;
    lastIndex = std::max(lastIndex, index);
  }
  if (!changed)
    return false;
  for (const std::string_view name : gdtf::kFixtureTypeChildOrder) {
    const std::string childName(name);
    for (tinyxml2::XMLElement *child = fixtureType->FirstChildElement(childName.c_str()); child;
         child = child->NextSiblingElement(childName.c_str()))
      ordered.push_back(child);
  }
  tinyxml2::XMLDocument *doc = fixtureType->GetDocument();
  std::vector<tinyxml2::XMLNode *> cloned;
  cloned.reserve(ordered.size());
  for (tinyxml2::XMLNode *node : ordered)
    cloned.push_back(node->DeepClone(doc));

  for (tinyxml2::XMLNode *node = fixtureType->FirstChild(); node;) {
    tinyxml2::XMLNode *next = node->NextSibling();
    if (node->ToElement())
      fixtureType->DeleteChild(node);
    node = next;
  }

  for (tinyxml2::XMLNode *node : cloned)
    fixtureType->InsertEndChild(node);
  return true;
}

// Finds the standard FixtureType node in a GDTF document.
tinyxml2::XMLElement *FindFixtureType(tinyxml2::XMLDocument &doc) {
  tinyxml2::XMLElement *root = doc.FirstChildElement("GDTF");
  return root ? root->FirstChildElement("FixtureType") : nullptr;
}

// Validates root and FixtureType structure common to all export paths.
Result ValidateDocumentStructure(const tinyxml2::XMLDocument &doc,
                                 const Options &options) {
  Result result;
  result.success = true;
  const tinyxml2::XMLElement *root = doc.FirstChildElement("GDTF");
  if (!root) {
    AddError(result, options, "missing GDTF root node");
  } else if (!root->Attribute("DataVersion")) {
    AddError(result, options, "GDTF root is missing DataVersion");
  }
  const tinyxml2::XMLElement *fixtureType = root ? root->FirstChildElement("FixtureType") : nullptr;
  if (!fixtureType) {
    AddError(result, options, "missing FixtureType node");
  } else {
    const char *id = fixtureType->Attribute("FixtureTypeID");
    if (!id || !IsValidGuid(id) || IsPlaceholderFixtureTypeId(id))
      AddError(result, options, "FixtureTypeID is missing, invalid, or a placeholder");

    int last = -1;
    for (const tinyxml2::XMLElement *child = fixtureType->FirstChildElement(); child;
         child = child->NextSiblingElement()) {
      const int index = OrderIndex(child->Name());
      if (index < 0)
        AddError(result, options, std::string("unknown FixtureType child node: ") + child->Name());
      else if (index < last)
        AddError(result, options, "FixtureType children are not in official GDTF order");
      last = std::max(last, index);
    }
    for (const tinyxml2::XMLAttribute *attribute = fixtureType->FirstAttribute();
         attribute; attribute = attribute->Next()) {
      if (!gdtf::IsStandardFixtureTypeAttribute(attribute->Name()))
        AddError(result, options, std::string("unknown FixtureType attribute: ") +
                                      attribute->Name());
    }
    if (!fixtureType->FirstChildElement("AttributeDefinitions"))
      AddError(result, options, "missing required FixtureType/AttributeDefinitions section");
    if (!fixtureType->FirstChildElement("Geometries"))
      AddError(result, options, "missing required FixtureType/Geometries section");
    if (!fixtureType->FirstChildElement("DMXModes"))
      AddError(result, options, "missing required FixtureType/DMXModes section");
  }
  result.success = result.errors.empty();
  return result;
}

} // namespace

// Returns true when the FixtureTypeID is a known non-unique placeholder.
bool IsPlaceholderFixtureTypeId(const std::string &value) {
  const std::string lower = Lower(value);
  return lower.empty() || lower == "00000000-0000-0000-0000-000000000000" ||
         lower == "00000000-0000-0000-0000-000000000001";
}

// Canonicalizes a parsed GDTF description.xml document in memory.
Result CanonicalizeDescription(tinyxml2::XMLDocument &doc, const Options &options) {
  Result result;
  const std::string before = PrintDocument(doc);
  tinyxml2::XMLElement *root = doc.FirstChildElement("GDTF");
  if (!root) {
    AddError(result, options, "missing GDTF root node");
    return result;
  }
  if (!root->Attribute("DataVersion")) {
    root->SetAttribute("DataVersion", "1.2");
    result.changed = true;
  }
  tinyxml2::XMLElement *fixtureType = FindFixtureType(doc);
  if (!fixtureType) {
    AddError(result, options, "missing FixtureType node");
    return result;
  }

  const char *id = fixtureType->Attribute("FixtureTypeID");
  if (!id || !IsValidGuid(id) || IsPlaceholderFixtureTypeId(id)) {
    const bool placeholderRepairAllowed =
        id && IsPlaceholderFixtureTypeId(id) &&
        options.allowPlaceholderFixtureTypeIdRepair;
    if (!options.allowFixtureTypeIdRepair && !placeholderRepairAllowed) {
      AddError(result, options, "FixtureTypeID is missing, invalid, or a placeholder");
      return result;
    }
    fixtureType->SetAttribute("FixtureTypeID", BuildStableFixtureTypeId(fixtureType, options).c_str());
    result.changed = true;
  }

  if (options.projectUnsupportedFixtureTypeContent) {
    for (auto *attribute = fixtureType->FirstAttribute(); attribute;) {
      const auto *next = attribute->Next();
      if (!gdtf::IsStandardFixtureTypeAttribute(attribute->Name())) {
        result.omissions.push_back(std::string("FixtureType/@") +
                                   attribute->Name() + "=" +
                                   attribute->Value());
        fixtureType->DeleteAttribute(attribute->Name());
        result.changed = true;
      }
      attribute = next;
    }
    for (auto *child = fixtureType->FirstChildElement(); child;) {
      auto *next = child->NextSiblingElement();
      if (OrderIndex(child->Name()) < 0) {
        tinyxml2::XMLPrinter evidence;
        child->Accept(&evidence);
        result.omissions.push_back(std::string("FixtureType/") + child->Name() +
                                   ": " + evidence.CStr());
        fixtureType->DeleteChild(child);
        result.changed = true;
      }
      child = next;
    }
  }
  result.changed = RemoveKnownLegacyPerastageMetadata(fixtureType) || result.changed;
  result.changed = ReorderFixtureTypeChildren(fixtureType) || result.changed;

  const std::string afterStructure = PrintDocument(doc);
  if (!options.revisionAlreadyRecorded && (result.changed || before != afterStructure)) {
    GdtfMutationAudit::AppendRevision(
        fixtureType, doc, kCanonicalizationRevisionText,
        GdtfMutationAudit::BuildPerastageModifiedBy(), 0, "",
        GdtfMutationAudit::RevisionPolicy::SkipEquivalentAction,
        !options.omitGeneratedRevisionDate);
    ReorderFixtureTypeChildren(fixtureType);
  }
  result.changed = result.changed || before != PrintDocument(doc);

  Result validation = ValidateDocumentStructure(doc, options);
  result.errors.insert(result.errors.end(), validation.errors.begin(), validation.errors.end());
  result.warnings.insert(result.warnings.end(), validation.warnings.begin(), validation.warnings.end());
  result.success = result.errors.empty();
  return result;
}

// Validates a parsed GDTF description.xml document against export rules.
Result ValidateDescription(const tinyxml2::XMLDocument &doc, const Options &options) {
  return ValidateDocumentStructure(doc, options);
}

// Canonicalizes a GDTF archive into another archive path.
Result CanonicalizeArchive(const fs::path &sourcePath, const fs::path &destinationPath,
                           const Options &options) {
  Result result;
  runtime_storage::TemporaryWorkspace staging("gdtf-canonical", false);
  std::vector<ZipEntryData> entries;
  if (!staging.IsValid()) {
    result.errors.push_back("Could not create GDTF workspace.");
    return result;
  }
  if (!ReadZipEntries(sourcePath, staging.Path(), entries, result))
    return result;
  auto descIt = std::find_if(entries.begin(), entries.end(), [](const ZipEntryData &entry) {
    return Lower(ArchiveFileName(entry.name)) == "description.xml";
  });
  if (descIt == entries.end()) {
    AddError(result, options, "missing description.xml in GDTF archive");
    return result;
  }
  const bool canonicalDescriptionPath = descIt->name == "description.xml";
  descIt->name = "description.xml";
  tinyxml2::XMLDocument doc;
  if (doc.Parse(descIt->bytes.c_str(), descIt->bytes.size()) != tinyxml2::XML_SUCCESS) {
    AddError(result, options, "unreadable description.xml");
    return result;
  }
  Result xmlResult = CanonicalizeDescription(doc, options);
  result.changed = xmlResult.changed;
  result.warnings = xmlResult.warnings;
  result.omissions = xmlResult.omissions;
  result.errors = xmlResult.errors;
  if (!xmlResult.success)
    return result;
  if (!xmlResult.changed && canonicalDescriptionPath &&
      std::all_of(entries.begin(), entries.end(),
                  [](const auto &entry) { return entry.canonicalName; })) {
    // Keep unchanged authored archives intact during project/MVR packaging.
    std::error_code comparisonError;
    std::error_code copyError;
    if (!fs::equivalent(sourcePath, destinationPath, comparisonError)) {
      StagingDirectory publication(destinationPath.parent_path());
      if (!publication.Valid()) {
        AddError(result, options, "Could not create GDTF publication staging directory.");
        return result;
      }
      const auto copy = publication.Path() / "archive.gdtf";
      zip::DiskHeadroom disk(publication.Path());
      const auto sourceBytes = fs::file_size(sourcePath, copyError);
      if (copyError || !disk.Reserve(sourceBytes)) {
        AddError(result, options, "Could not reserve space to preserve the unchanged GDTF archive.");
        return result;
      }
      fs::copy_file(sourcePath, copy, copyError);
      std::string publicationError;
      if (copyError || !project_archive::Publish(copy, destinationPath, publicationError)) {
        AddError(result, options, "Could not preserve the unchanged GDTF archive: " +
                 (copyError ? copyError.message() : publicationError));
        return result;
      }
    }
    result.success = true;
    return result;
  }
  descIt->bytes = PrintDocument(doc);
  if (!WriteZipEntries(destinationPath, entries, result))
    return result;
  result.success = result.errors.empty();
  return result;
}

// Writes a resource-free definition in a private staging workspace.
Result WriteNewDefinition(tinyxml2::XMLDocument &doc, const fs::path &path) {
  auto result = ValidateDescription(doc);
  if (!result.success) return result;
  std::error_code ec;
  if (fs::exists(path, ec) || ec || !runtime_storage::IsInsideRuntimeRoot(path)) {
    AddError(result, {}, "New definitions require an unused temporary path.");
    result.success = false;
    return result;
  }
  std::vector<ZipEntryData> entries{{"description.xml", PrintDocument(doc)}};
  result.success = WriteZipEntries(path, entries, result);
  return result;
}

// Rewrites a GDTF archive after applying a focused description mutation.
Result RewriteArchiveDescription(const fs::path &sourcePath,
                                 const fs::path &destinationPath,
                                 const DescriptionMutator &mutator) {
  return RewriteArchiveResources(sourcePath, destinationPath, {}, mutator);
}

Result RewriteArchiveResources(const fs::path &sourcePath,
                               const fs::path &destinationPath,
                               const std::vector<ResourceMutation> &resources,
                               const DescriptionMutator &mutator) {
  Result result;
  runtime_storage::TemporaryWorkspace staging("gdtf-canonical", false);
  std::vector<ZipEntryData> entries;
  if (!staging.IsValid()) {
    result.errors.push_back("Could not create GDTF workspace.");
    return result;
  }
  if (!ReadZipEntries(sourcePath, staging.Path(), entries, result))
    return result;
  auto description =
      std::find_if(entries.begin(), entries.end(), [](const ZipEntryData &entry) {
        return Lower(entry.name) == "description.xml";
      });
  if (description == entries.end())
    return result;
  tinyxml2::XMLDocument document;
  if (document.Parse(description->bytes.c_str(), description->bytes.size()) !=
      tinyxml2::XML_SUCCESS) {
    return result;
  }
  if (!mutator || !mutator(document))
    return result;
  description->name = "description.xml";
  description->bytes = PrintDocument(document);
  for (const auto &resource : resources) {
    const std::string path = NormalizeArchivePath(resource.archivePath);
    bool unsafe = path.empty() || Lower(path) == "description.xml" ||
                  path != resource.archivePath || path.find(':') != std::string::npos;
    std::istringstream segments(path);
    std::string segment;
    while (std::getline(segments, segment, '/'))
      unsafe = unsafe || segment.empty() || segment == "." || segment == "..";
    unsafe = unsafe || path.ends_with('/');
    if (unsafe) {
      result.errors.push_back("An unsafe resource mutation path was rejected.");
      return result;
    }
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const auto &entry) {
      return entry.name == path;
    }), entries.end());
    if (resource.bytes)
      entries.push_back({path, *resource.bytes});
  }
  if (!WriteZipEntries(destinationPath, entries, result))
    return result;
  result.changed = true;
  result.success = result.errors.empty();
  return result;
}

// Validates a GDTF archive against export rules.
Result ValidateArchive(const fs::path &sourcePath, const Options &options) {
  Result result;
  std::vector<ZipEntryData> entries;
  if (!ReadZipEntries(sourcePath, {}, entries, result, false))
    return result;
  auto descIt = std::find_if(entries.begin(), entries.end(), [](const ZipEntryData &entry) {
    return Lower(ArchiveFileName(entry.name)) == "description.xml";
  });
  if (descIt == entries.end()) {
    AddError(result, options, "missing description.xml in GDTF archive");
    return result;
  }
  tinyxml2::XMLDocument doc;
  if (doc.Parse(descIt->bytes.c_str(), descIt->bytes.size()) != tinyxml2::XML_SUCCESS) {
    AddError(result, options, "unreadable description.xml");
    return result;
  }
  return ValidateDescription(doc, options);
}

} // namespace GdtfCanonicalizer
