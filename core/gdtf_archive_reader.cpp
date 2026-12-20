#include "symbols/fixture_symbol_operation_counters.h"
#include "gdtf_archive_reader.h"

#include "archive_entry_path.h"
#include "archive_zip_transfer.h"
#include "archive_zip_directory.h"
#include "wx_path_utils.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <exception>
#include <fstream>
#include <memory>
#include <optional>
#include <system_error>

#include <wx/string.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace gdtf {
namespace {
constexpr std::uint64_t kMaxDescriptionXmlBytes = 64ull * 1024ull * 1024ull;

struct DescriptionCandidate {
  std::string path;
  std::string xml;
};

// Converts ASCII characters to lower case for stable archive-key comparison.
std::string LowerAscii(std::string value) {
  std::transform(
      value.begin(), value.end(), value.begin(),
      [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

using RawZipEntryName = perastage::archive::zip::DirectoryEntry;

struct DecodedZipEntryName {
  std::string path;
  bool usedUtf8Fallback = false;
  bool failed = false;
};

// Reports whether raw bytes contain only portable ASCII characters.
bool IsAscii(const std::string &value) {
  return std::all_of(value.begin(), value.end(),
                     [](unsigned char c) { return c < 0x80; });
}

// Reads shared raw ZIP names while leaving GDTF compatibility policy local.
perastage::archive::zip::DirectoryReadResult
ReadRawCentralDirectoryNames(const std::filesystem::path &path) {
  return perastage::archive::zip::ReadDirectory(path);
}

// Decodes one raw ZIP entry name according to GDTF compatibility policy.
DecodedZipEntryName DecodeZipEntryName(const RawZipEntryName &raw) {
  DecodedZipEntryName decoded;
  if (raw.utf8Flag || !IsAscii(raw.bytes)) {
    if (!perastage::archive::zip::IsValidUtf8(raw.bytes)) {
      decoded.failed = true;
      return decoded;
    }
    decoded.path = raw.bytes;
    decoded.usedUtf8Fallback = !raw.utf8Flag && !IsAscii(raw.bytes);
    return decoded;
  }
  decoded.path = raw.bytes;
  return decoded;
}

// Normalizes ZIP entry names to archive-relative paths with forward slashes.
std::string NormalizeArchivePath(std::string path) {
  path = perastage::archive::NormalizeEntrySeparators(std::move(path));
  while (path.rfind("./", 0) == 0)
    path.erase(0, 2);
  return path;
}

// Reports whether a normalized archive path is unsafe to materialize or trust.
bool IsUnsafeArchivePath(const std::string &path) {
  return perastage::archive::IsUnsafeNormalizedEntryPath(path);
}

// Returns the final archive path component for case-insensitive lookup.
std::string ArchiveFileName(const std::string &path) {
  const size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}


// Converts UTF-8 archive-style text to a filesystem path component.
std::filesystem::path PathFromUtf8(const std::string &path) {
  std::u8string utf8(path.begin(), path.end());
  return std::filesystem::path(utf8);
}

// Builds preferred wheel resource paths for standard and compatible lookup.
std::vector<std::string> BuildResourcePreferredPaths(const std::string &normalizedRequest) {
  std::vector<std::string> preferred;
  auto addPath = [&](const std::string &path) {
    const std::string normalized = NormalizeArchivePath(path);
    if (std::find(preferred.begin(), preferred.end(), normalized) == preferred.end())
      preferred.push_back(normalized);
  };
  addPath(normalizedRequest);
  const bool hasDirectory = normalizedRequest.find('/') != std::string::npos;
  const bool hasExtension = ArchiveFileName(normalizedRequest).find('.') != std::string::npos;
  static const char *extensions[] = {".png", ".svg", ".jpg", ".jpeg", ".bmp"};
  static const char *directories[] = {"wheels/", "wheels/gobos/", "wheels/animation/",
                                      "wheels/graphic/", "graphics/"};
  if (!hasDirectory) {
    for (const char *directory : directories) {
      addPath(std::string(directory) + normalizedRequest);
      if (!hasExtension) {
        for (const char *extension : extensions)
          addPath(std::string(directory) + normalizedRequest + extension);
      }
    }
  } else if (!hasExtension) {
    for (const char *extension : extensions)
      addPath(normalizedRequest + extension);
  }
  return preferred;
}

// Reads a bounded filesystem resource from an already-exploded GDTF resource root.
bool TryReadExplodedGdtfResource(const std::filesystem::path &sourcePath,
                                 const std::string &normalizedRequest,
                                 const std::vector<std::string> &preferredPaths,
                                 const std::vector<std::filesystem::path> &extraResourceRoots,
                                 std::uint64_t maxBytes,
                                 GdtfResourceReadResult &result) {
  std::vector<std::filesystem::path> roots;
  for (const auto &root : extraResourceRoots) {
    if (!root.empty())
      roots.push_back(root);
  }
  std::error_code ec;
  if (std::filesystem::is_directory(sourcePath, ec) && !ec)
    roots.push_back(sourcePath);
  const std::filesystem::path parent = sourcePath.parent_path();
  if (!parent.empty()) {
    roots.push_back(parent / sourcePath.stem());
    roots.push_back(parent);
  }

  struct FilesystemCandidate { std::filesystem::path root; std::string relative; };
  std::vector<FilesystemCandidate> candidates;
  auto addCandidate = [&](const std::filesystem::path &root, const std::string &relative) {
    if (root.empty() || relative.empty() || IsUnsafeArchivePath(relative))
      return;
    std::error_code rootEc;
    const auto canonicalRoot = std::filesystem::weakly_canonical(root, rootEc);
    if (rootEc)
      return;
    const std::filesystem::path candidatePath = root / PathFromUtf8(relative);
    std::error_code fileEc;
    if (!std::filesystem::is_regular_file(candidatePath, fileEc) || fileEc)
      return;
    const auto canonicalCandidate = std::filesystem::weakly_canonical(candidatePath, fileEc);
    if (fileEc)
      return;
    const auto rootText = canonicalRoot.native();
    const auto candidateText = canonicalCandidate.native();
    if (candidateText.size() < rootText.size() ||
        !std::equal(rootText.begin(), rootText.end(), candidateText.begin()))
      return;
    const std::string normalizedRelative = NormalizeArchivePath(relative);
    auto exists = std::find_if(candidates.begin(), candidates.end(), [&](const FilesystemCandidate &candidate) {
      return LowerAscii(candidate.relative) == LowerAscii(normalizedRelative);
    });
    if (exists == candidates.end())
      candidates.push_back({root, normalizedRelative});
  };

  for (const auto &root : roots) {
    for (const auto &relative : preferredPaths)
      addCandidate(root, relative);
    addCandidate(root, normalizedRequest);
  }

  if (candidates.empty())
    return false;
  if (candidates.size() > 1) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::ResourcePathAmbiguous,
                                  "Requested GDTF resource path is ambiguous in extracted resource folders.",
                                  normalizedRequest});
    return true;
  }

  const auto &candidate = candidates.front();
  const std::filesystem::path filePath = candidate.root / PathFromUtf8(candidate.relative);
  std::error_code sizeEc;
  const auto fileSize = std::filesystem::file_size(filePath, sizeEc);
  if (sizeEc || fileSize > maxBytes) {
    result.diagnostics.push_back({sizeEc ? ArchiveDiagnosticCode::ResourceReadFailed
                                         : ArchiveDiagnosticCode::ResourceEntryTooLarge,
                                  sizeEc ? "Could not read extracted GDTF resource size."
                                         : "Requested extracted GDTF resource exceeds the safe read limit.",
                                  candidate.relative});
    return true;
  }

  std::ifstream input(filePath, std::ios::binary);
  if (!input) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceReadFailed,
                                  "Could not open extracted GDTF resource.", candidate.relative});
    return true;
  }
  std::vector<unsigned char> bytes(static_cast<std::size_t>(fileSize));
  if (!bytes.empty())
    input.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!input && !input.eof()) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceReadFailed,
                                  "Could not read extracted GDTF resource.", candidate.relative});
    return true;
  }

  result.entryPath = candidate.relative;
  result.bytes = std::move(bytes);
  result.size = static_cast<std::uint64_t>(result.bytes.size());
  result.mediaKind = LowerAscii(ArchiveFileName(result.entryPath));
  result.caseInsensitiveFallback = true;
  result.filesystemFallback = true;
  result.diagnostics.push_back({ArchiveDiagnosticCode::Utf8FallbackUsed,
                                "Using extracted GDTF resource folder fallback.", result.entryPath});
  return true;
}

// Adds a structured diagnostic to the archive result.
void AddDiagnostic(ArchiveReadResult &result, ArchiveDiagnosticCode code,
                   std::string message, std::string entryPath = {}) {
  result.diagnostics.push_back(
      {code, std::move(message), std::move(entryPath)});
}

// Rejects malformed raw identities before wxWidgets can skip or reorder them.
bool ValidateRawZipEntryNames(const std::vector<RawZipEntryName> &rawNames,
                              ArchiveReadResult &result) {
  bool valid = true;
  for (const RawZipEntryName &rawName : rawNames) {
    if (!DecodeZipEntryName(rawName).failed)
      continue;
    AddDiagnostic(
        result, ArchiveDiagnosticCode::FilenameDecodeFailed,
        "A GDTF archive entry filename could not be decoded safely.");
    valid = false;
  }
  return valid;
}

// Reports whether an archive diagnostic prevents a usable read result.
bool IsFatalDiagnostic(ArchiveDiagnosticCode code) {
  switch (code) {
  case ArchiveDiagnosticCode::None:
  case ArchiveDiagnosticCode::NonCanonicalDescriptionXml:
    return false;
  case ArchiveDiagnosticCode::EmptySourcePath:
  case ArchiveDiagnosticCode::OpenFailed:
  case ArchiveDiagnosticCode::NoReadableEntries:
  case ArchiveDiagnosticCode::MissingDescriptionXml:
  case ArchiveDiagnosticCode::DuplicateDescriptionXml:
  case ArchiveDiagnosticCode::AmbiguousDescriptionXml:
  case ArchiveDiagnosticCode::EmptyDescriptionXml:
  case ArchiveDiagnosticCode::UnsafeEntryPath:
  case ArchiveDiagnosticCode::EntryReadFailed:
  case ArchiveDiagnosticCode::EntryTooLarge:
  case ArchiveDiagnosticCode::FilesystemError:
  case ArchiveDiagnosticCode::UnexpectedException:
  case ArchiveDiagnosticCode::FilenameDecodeFailed:
  case ArchiveDiagnosticCode::FilenameEncodingAmbiguous:
  case ArchiveDiagnosticCode::ResourceNotFound:
  case ArchiveDiagnosticCode::ResourcePathAmbiguous:
  case ArchiveDiagnosticCode::ResourceEntryTooLarge:
  case ArchiveDiagnosticCode::ResourceReadFailed:
  case ArchiveDiagnosticCode::UnsafeResourcePath:
  case ArchiveDiagnosticCode::ResourceFilenameDecodeFailed:
    return true;
  case ArchiveDiagnosticCode::Utf8FlagMissing:
  case ArchiveDiagnosticCode::Utf8FallbackUsed:
  case ArchiveDiagnosticCode::LegacyFilenameEncodingUsed:
    return false;
  }
  return true;
}

// Selects description.xml using canonical-first tolerant read rules.
void SelectDescriptionCandidate(
    ArchiveReadResult &result,
    const std::vector<DescriptionCandidate> &candidates) {
  std::vector<DescriptionCandidate> exactRoot;
  std::vector<DescriptionCandidate> rootCaseInsensitive;
  std::vector<DescriptionCandidate> nested;
  for (const auto &candidate : candidates) {
    const bool root = candidate.path.find('/') == std::string::npos;
    const std::string lowerName = LowerAscii(ArchiveFileName(candidate.path));
    if (candidate.path == "description.xml")
      exactRoot.push_back(candidate);
    else if (root && lowerName == "description.xml")
      rootCaseInsensitive.push_back(candidate);
    else if (!root && lowerName == "description.xml")
      nested.push_back(candidate);
  }

  if (exactRoot.size() > 1) {
    AddDiagnostic(
        result, ArchiveDiagnosticCode::DuplicateDescriptionXml,
        "The GDTF archive contains multiple canonical description.xml entries.",
        exactRoot.front().path);
    return;
  }
  if (!exactRoot.empty()) {
    result.descriptionXml = exactRoot.front().xml;
    result.descriptionEntryPath = exactRoot.front().path;
    result.standardsCompliantDescriptionLocation = true;
    return;
  }

  if (rootCaseInsensitive.size() == 1) {
    result.descriptionXml = rootCaseInsensitive.front().xml;
    result.descriptionEntryPath = rootCaseInsensitive.front().path;
    result.usedCompatibilityDescriptionFallback = true;
    AddDiagnostic(
        result, ArchiveDiagnosticCode::NonCanonicalDescriptionXml,
        "Using non-standard root description.xml name for compatibility.",
        rootCaseInsensitive.front().path);
    return;
  }
  if (rootCaseInsensitive.size() > 1) {
    AddDiagnostic(result, ArchiveDiagnosticCode::DuplicateDescriptionXml,
                  "The GDTF archive contains multiple root case-insensitive "
                  "description.xml entries.",
                  rootCaseInsensitive.front().path);
    return;
  }

  if (nested.size() == 1) {
    result.descriptionXml = nested.front().xml;
    result.descriptionEntryPath = nested.front().path;
    result.usedCompatibilityDescriptionFallback = true;
    AddDiagnostic(result, ArchiveDiagnosticCode::NonCanonicalDescriptionXml,
                  "Using nested description.xml for compatibility; canonical "
                  "GDTF stores it at the archive root.",
                  nested.front().path);
    return;
  }
  if (nested.size() > 1) {
    AddDiagnostic(
        result, ArchiveDiagnosticCode::AmbiguousDescriptionXml,
        "The GDTF archive contains multiple nested description.xml candidates.",
        nested.front().path);
    return;
  }

  AddDiagnostic(result, ArchiveDiagnosticCode::MissingDescriptionXml,
                "The GDTF archive does not contain description.xml.");
}

using namespace perastage::archive;
using zip::BoundedZip;

bool ReadCurrentEntry(BoundedZip &zip, std::string &out, std::uint64_t maxBytes) {
  return zip.Read([&](const char *bytes, std::size_t count) {
    out.append(bytes, count);
    return true;
  }, maxBytes);
}

// Owns only the files created by this extraction, leaving pre-existing data intact.
class ExtractedFiles {
public:
  ~ExtractedFiles() {
    if (committed_) return;
    for (const auto &path : files_) {
      std::error_code error;
      std::filesystem::remove(path, error);
    }
  }
  void Track(const std::filesystem::path &path) { files_.push_back(path); }
  void Commit() { committed_ = true; }
private:
  std::vector<std::filesystem::path> files_;
  bool committed_ = false;
};
} // namespace

// Reports whether the archive read found one usable description.xml payload.
bool ArchiveReadResult::Success() const {
  if (descriptionXml.empty())
    return false;
  return std::none_of(diagnostics.begin(), diagnostics.end(),
                      [](const ArchiveDiagnostic &diagnostic) {
                        return IsFatalDiagnostic(diagnostic.code);
                      });
}

// Opens a GDTF archive, inventories entries, and reads description.xml only.
ArchiveReadResult ReadGdtfArchive(const std::filesystem::path &sourcePath) {
  return ReadGdtfArchive(sourcePath, {});
}

ArchiveReadResult ReadGdtfArchive(const std::filesystem::path &sourcePath,
                                  const std::function<bool()> &canceled) {
  if (canceled && canceled()) return {};
  ArchiveReadResult result;
  result.sourcePath = sourcePath;
  try {
    if (sourcePath.empty()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EmptySourcePath,
                    "GDTF source path is empty.");
      return result;
    }

    std::error_code ec;
    if (!std::filesystem::exists(sourcePath, ec) || ec) {
      AddDiagnostic(result, ArchiveDiagnosticCode::OpenFailed,
                    "Could not access GDTF archive.");
      return result;
    }
    if (!std::filesystem::is_regular_file(sourcePath, ec) || ec) {
      AddDiagnostic(result, ArchiveDiagnosticCode::OpenFailed,
                    "GDTF source is not a regular file.");
      return result;
    }

    wxFileInputStream input(
        WxPathUtils::WxStringFromFilesystemPath(sourcePath));
    symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
    if (!input.IsOk()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::OpenFailed,
                    "Could not open GDTF archive.");
      return result;
    }

    const auto directory = ReadRawCentralDirectoryNames(sourcePath);
    const auto &rawNames = directory.entries;
    if (directory.status == zip::DirectoryReadStatus::ResourceLimit) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EntryTooLarge, "GDTF directory exceeds the safe inventory limit.");
      return result;
    }
    if (!ValidateRawZipEntryNames(rawNames, result))
      return result;
    BoundedZip zipInput(input, GdtfLimits);
    size_t entryIndex = 0;
    std::vector<DescriptionCandidate> descriptionCandidates;
    std::uint64_t retainedDescriptionBytes = 0;
    while (auto entry = zipInput.Next()) {
      if (canceled && canceled()) return {};
      DecodedZipEntryName decodedName;
      if (entryIndex < rawNames.size()) {
        decodedName = DecodeZipEntryName(rawNames[entryIndex]);
      } else {
        const auto logicalName = entry->GetName(wxPATH_UNIX);
        const auto utf8 = logicalName.ToUTF8();
        decodedName.path = utf8 ? std::string(utf8.data()) : std::string();
      }
      ++entryIndex;
      std::string entryPath = NormalizeArchivePath(decodedName.path);
      if (decodedName.failed) {
        AddDiagnostic(
            result, ArchiveDiagnosticCode::FilenameDecodeFailed,
            "A GDTF archive entry filename could not be decoded safely.");
        continue;
      }
      ArchiveEntry inventoryEntry;
      inventoryEntry.path = entryPath;
      inventoryEntry.directory = entry->IsDir();
      inventoryEntry.nameUsedUtf8CompatibilityFallback =
          decodedName.usedUtf8Fallback;
      if (decodedName.usedUtf8Fallback)
        ++result.utf8FlagMissingEntryCount;
      const wxFileOffset size = entry->GetSize();
      if (size >= 0) {
        inventoryEntry.sizeKnown = true;
        inventoryEntry.size = static_cast<std::uint64_t>(size);
      }
      result.entries.push_back(inventoryEntry);

      if (IsUnsafeArchivePath(entryPath)) {
        AddDiagnostic(result, ArchiveDiagnosticCode::UnsafeEntryPath,
                      "The GDTF archive contains an unsafe entry path.",
                      entryPath);
        continue;
      }

      if (!entry->IsDir() &&
          LowerAscii(ArchiveFileName(entryPath)) == "description.xml") {
        if (inventoryEntry.sizeKnown &&
            inventoryEntry.size > kMaxDescriptionXmlBytes) {
          AddDiagnostic(result, ArchiveDiagnosticCode::EntryTooLarge,
                        "description.xml is larger than the safe read limit.",
                        entryPath);
          continue;
        }
        std::string currentXml;
        if (!ReadCurrentEntry(zipInput, currentXml, kMaxDescriptionXmlBytes - retainedDescriptionBytes)) {
          AddDiagnostic(result, ArchiveDiagnosticCode::EntryReadFailed,
                        "Could not read description.xml from the GDTF archive.",
                        entryPath);
          continue;
        }
        retainedDescriptionBytes += currentXml.size();
        descriptionCandidates.push_back({entryPath, std::move(currentXml)});
      }
    }

    if (!zipInput.Good()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EntryReadFailed, zip::TransferMessage(zipInput.Status()));
      return result;
    }

    if (result.utf8FlagMissingEntryCount > 0) {
      AddDiagnostic(result, ArchiveDiagnosticCode::Utf8FallbackUsed,
                    "GDTF archive uses valid UTF-8 filenames without the ZIP "
                    "UTF-8 flag; compatibility fallback applied to " +
                        std::to_string(result.utf8FlagMissingEntryCount) +
                        " entries.");
    }

    if (result.entries.empty()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::NoReadableEntries,
                    "The GDTF archive does not contain readable entries.");
    }
    SelectDescriptionCandidate(result, descriptionCandidates);
    if (result.descriptionEntryPath.empty()) {
      return result;
    }
    if (result.descriptionXml.empty() ||
        result.descriptionXml.find_first_not_of(" \t\r\n") ==
            std::string::npos) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EmptyDescriptionXml,
                    "description.xml is empty.", result.descriptionEntryPath);
      result.descriptionXml.clear();
    }
  } catch (const std::filesystem::filesystem_error &error) {
    AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                  std::string("Filesystem error while reading GDTF archive: ") +
                      error.what());
  } catch (const std::system_error &error) {
    AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                  std::string("System error while reading GDTF archive: ") +
                      error.what());
  } catch (const std::exception &error) {
    AddDiagnostic(result, ArchiveDiagnosticCode::UnexpectedException,
                  std::string("Unexpected error while reading GDTF archive: ") +
                      error.what());
  } catch (...) {
    AddDiagnostic(result, ArchiveDiagnosticCode::UnexpectedException,
                  "Unknown error while reading GDTF archive.");
  }

  return result;
}

// Reports whether a resource read found one usable bounded entry payload.
bool GdtfResourceReadResult::Success() const {
  return !entryPath.empty() && !bytes.empty() &&
         std::none_of(diagnostics.begin(), diagnostics.end(),
                      [](const ArchiveDiagnostic &diagnostic) {
                        return IsFatalDiagnostic(diagnostic.code);
                      });
}

// Reads one requested GDTF archive resource without extracting the archive.
GdtfResourceReadResult ReadGdtfArchiveResource(
    const std::filesystem::path &sourcePath,
    const std::string &requestedPath,
    std::uint64_t maxBytes,
    const std::vector<std::filesystem::path> &extraResourceRoots) {
  GdtfResourceReadResult result;
  result.sourcePath = sourcePath;
  result.requestedPath = requestedPath;
  const std::string normalizedRequest = NormalizeArchivePath(requestedPath);
  if (sourcePath.empty() || normalizedRequest.empty()) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::EmptySourcePath,
                                  "GDTF source path or resource path is empty.", normalizedRequest});
    return result;
  }
  if (IsUnsafeArchivePath(normalizedRequest)) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::UnsafeResourcePath,
                                  "Requested GDTF resource path is unsafe.", normalizedRequest});
    return result;
  }
  const std::vector<std::string> preferredPaths = BuildResourcePreferredPaths(normalizedRequest);
  const auto directory = ReadRawCentralDirectoryNames(sourcePath);
  const auto &rawNames = directory.entries;
  if (directory.status == zip::DirectoryReadStatus::ResourceLimit) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceEntryTooLarge,
                                  "GDTF directory exceeds the safe inventory limit.", normalizedRequest});
    return result;
  }
  for (const RawZipEntryName &rawName : rawNames) {
    if (!DecodeZipEntryName(rawName).failed)
      continue;
    result.diagnostics.push_back(
        {ArchiveDiagnosticCode::FilenameDecodeFailed,
         "A GDTF archive entry filename could not be decoded safely.", {}});
    return result;
  }
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(sourcePath));
  symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
  if (!input.IsOk()) {
    if (TryReadExplodedGdtfResource(sourcePath, normalizedRequest, preferredPaths, extraResourceRoots, maxBytes, result))
      return result;
    result.diagnostics.push_back({ArchiveDiagnosticCode::OpenFailed,
                                  "Could not open GDTF archive.", normalizedRequest});
    return result;
  }

  const std::string lowerRequest = LowerAscii(normalizedRequest);
  const std::string requestFile = LowerAscii(ArchiveFileName(normalizedRequest));
  std::vector<std::string> lowerPreferredPaths;
  lowerPreferredPaths.reserve(preferredPaths.size());
  for (const auto &path : preferredPaths)
    lowerPreferredPaths.push_back(LowerAscii(path));
  struct Candidate { std::string path; bool exact = false; bool preferred = false; };
  std::vector<Candidate> candidates;
  BoundedZip inventory(input, GdtfLimits);
  size_t entryIndex = 0;
  while (auto entry = inventory.Next()) {
    DecodedZipEntryName decodedName;
    if (entryIndex < rawNames.size())
      decodedName = DecodeZipEntryName(rawNames[entryIndex]);
    else {
      const auto logicalName = entry->GetName(wxPATH_UNIX);
      const auto utf8 = logicalName.ToUTF8();
      decodedName.path = utf8 ? std::string(utf8.data()) : std::string();
    }
    ++entryIndex;
    const std::string path = NormalizeArchivePath(decodedName.path);
    if (entry->IsDir() || IsUnsafeArchivePath(path))
      continue;
    const std::string lowerPath = LowerAscii(path);
    const std::string lowerFile = LowerAscii(ArchiveFileName(path));
    const bool preferred = std::find(lowerPreferredPaths.begin(), lowerPreferredPaths.end(), lowerPath) != lowerPreferredPaths.end();
    if (path == normalizedRequest)
      candidates.push_back({path, true, preferred});
    else if (preferred || lowerPath == lowerRequest || lowerFile == requestFile ||
             (!requestFile.empty() && lowerFile.rfind(requestFile + ".", 0) == 0))
      candidates.push_back({path, false, preferred});
  }
  if (!inventory.Good()) {
    result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceReadFailed,
                                  zip::TransferMessage(inventory.Status()), normalizedRequest});
    return result;
  }
  auto exact = std::find_if(candidates.begin(), candidates.end(), [](const Candidate &candidate) {
    return candidate.exact;
  });
  if (exact != candidates.end()) {
    result.entryPath = exact->path;
  } else {
    std::vector<Candidate> preferredCandidates;
    for (const auto &candidate : candidates) {
      if (candidate.preferred)
        preferredCandidates.push_back(candidate);
    }
    if (preferredCandidates.size() == 1) {
      result.entryPath = preferredCandidates.front().path;
      result.caseInsensitiveFallback = true;
      result.diagnostics.push_back({ArchiveDiagnosticCode::Utf8FallbackUsed,
                                    "Using canonical wheel resource path fallback.", result.entryPath});
    } else if (candidates.size() == 1) {
      result.entryPath = candidates.front().path;
      result.caseInsensitiveFallback = true;
      result.diagnostics.push_back({ArchiveDiagnosticCode::Utf8FallbackUsed,
                                    "Using unambiguous compatible resource path fallback.", result.entryPath});
    } else if (candidates.empty()) {
      if (TryReadExplodedGdtfResource(sourcePath, normalizedRequest, preferredPaths, extraResourceRoots, maxBytes, result))
        return result;
      result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceNotFound,
                                    "Requested GDTF resource is missing.", normalizedRequest});
      return result;
    } else {
      result.diagnostics.push_back({ArchiveDiagnosticCode::ResourcePathAmbiguous,
                                    "Requested GDTF resource path is ambiguous.", normalizedRequest});
      return result;
    }
  }

  wxFileInputStream dataInput(
      WxPathUtils::WxStringFromFilesystemPath(sourcePath));
  symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
  BoundedZip zipInput(dataInput, GdtfLimits);
  entryIndex = 0;
  while (auto entry = zipInput.Next()) {
    DecodedZipEntryName decodedName;
    if (entryIndex < rawNames.size())
      decodedName = DecodeZipEntryName(rawNames[entryIndex]);
    else {
      const auto logicalName = entry->GetName(wxPATH_UNIX);
      const auto utf8 = logicalName.ToUTF8();
      decodedName.path = utf8 ? std::string(utf8.data()) : std::string();
    }
    ++entryIndex;
    const std::string path = NormalizeArchivePath(decodedName.path);
    if (path != result.entryPath)
      continue;
    const wxFileOffset knownSize = entry->GetSize();
    if (knownSize >= 0 && static_cast<std::uint64_t>(knownSize) > maxBytes) {
      result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceEntryTooLarge,
                                    "Requested GDTF resource exceeds the safe read limit.", result.entryPath});
      return result;
    }
    std::string bytes;
    if (!ReadCurrentEntry(zipInput, bytes, maxBytes)) {
      result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceReadFailed,
                                    "Could not read requested GDTF resource.", result.entryPath});
      return result;
    }
    result.bytes.assign(bytes.begin(), bytes.end());
    result.size = static_cast<std::uint64_t>(result.bytes.size());
    result.mediaKind = LowerAscii(ArchiveFileName(result.entryPath));
    return result;
  }
  result.diagnostics.push_back({ArchiveDiagnosticCode::ResourceReadFailed,
                                "Requested GDTF resource disappeared during read.", result.entryPath});
  return result;
}

// Extracts a GDTF archive using the shared Unicode-safe entry-name policy.
ArchiveReadResult
ExtractGdtfArchive(const std::filesystem::path &sourcePath,
                   const std::filesystem::path &destinationRoot) {
  ArchiveReadResult result;
  result.sourcePath = sourcePath;
  try {
    if (sourcePath.empty() || destinationRoot.empty()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EmptySourcePath,
                    "GDTF source or destination path is empty.");
      return result;
    }

    std::error_code ec;
    std::filesystem::create_directories(destinationRoot, ec);
    if (ec) {
      AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                    "Could not create GDTF extraction directory.");
      return result;
    }

    wxFileInputStream input(
        WxPathUtils::WxStringFromFilesystemPath(sourcePath));
    symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
    if (!input.IsOk()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::OpenFailed,
                    "Could not open GDTF archive.");
      return result;
    }

    const auto directory = ReadRawCentralDirectoryNames(sourcePath);
    const auto &rawNames = directory.entries;
    if (directory.status == zip::DirectoryReadStatus::ResourceLimit) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EntryTooLarge, "GDTF directory exceeds the safe inventory limit.");
      return result;
    }
    if (!ValidateRawZipEntryNames(rawNames, result))
      return result;
    BoundedZip zipInput(input, GdtfLimits);
    zip::DiskHeadroom disk(destinationRoot);
    ExtractedFiles extracted;
    size_t entryIndex = 0;
    while (auto entry = zipInput.Next()) {
      DecodedZipEntryName decodedName;
      if (entryIndex < rawNames.size()) {
        decodedName = DecodeZipEntryName(rawNames[entryIndex]);
      } else {
        const auto logicalName = entry->GetName(wxPATH_UNIX);
        const auto utf8 = logicalName.ToUTF8();
        decodedName.path = utf8 ? std::string(utf8.data()) : std::string();
      }
      ++entryIndex;

      const std::string entryPath = NormalizeArchivePath(decodedName.path);
      if (decodedName.failed) {
        AddDiagnostic(
            result, ArchiveDiagnosticCode::FilenameDecodeFailed,
            "A GDTF archive entry filename could not be decoded safely.");
        continue;
      }

      ArchiveEntry inventoryEntry;
      inventoryEntry.path = entryPath;
      inventoryEntry.directory = entry->IsDir();
      inventoryEntry.nameUsedUtf8CompatibilityFallback =
          decodedName.usedUtf8Fallback;
      if (decodedName.usedUtf8Fallback)
        ++result.utf8FlagMissingEntryCount;
      const wxFileOffset size = entry->GetSize();
      if (size >= 0) {
        inventoryEntry.sizeKnown = true;
        inventoryEntry.size = static_cast<std::uint64_t>(size);
      }
      result.entries.push_back(inventoryEntry);

      if (IsUnsafeArchivePath(entryPath)) {
        AddDiagnostic(result, ArchiveDiagnosticCode::UnsafeEntryPath,
                      "The GDTF archive contains an unsafe entry path.",
                      entryPath);
        continue;
      }

      std::u8string relativeUtf8;
      relativeUtf8.reserve(entryPath.size());
      for (char ch : entryPath)
        relativeUtf8.push_back(static_cast<char8_t>(ch));
      const std::filesystem::path relative =
          std::filesystem::path(std::move(relativeUtf8));
      const std::filesystem::path destinationPath = destinationRoot / relative;
      if (!IsContainedExtractionPath(destinationRoot, destinationPath)) {
        AddDiagnostic(result, ArchiveDiagnosticCode::UnsafeEntryPath,
                      "The GDTF archive entry would extract outside the destination.", entryPath);
        return result;
      }

      std::filesystem::create_directories(
          entry->IsDir() ? destinationPath : destinationPath.parent_path(), ec);
      if (ec) {
        AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                      "Could not create GDTF extraction directory.", entryPath);
        return result;
      }
      if (entry->IsDir()) continue;
      if (std::filesystem::exists(destinationPath, ec) || ec) {
        AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                      "GDTF extraction destination already exists.", entryPath);
        return result;
      }

      extracted.Track(destinationPath);
      std::ofstream output(destinationPath, std::ios::binary);
      const auto limit = LowerAscii(ArchiveFileName(entryPath)) == "description.xml"
                             ? GdtfXmlBytes : GdtfLimits.entryBytes;
      if (!output || !zip::TransferFile(zipInput, output, disk, [](const char *, std::size_t) {}, limit)) {
        const auto status = zipInput.Good() ? zip::TransferStatus::WriteError : zipInput.Status();
        AddDiagnostic(result, ArchiveDiagnosticCode::EntryReadFailed, zip::TransferMessage(status), entryPath);
        return result;
      }
    }
    if (!zipInput.Good()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::EntryReadFailed, zip::TransferMessage(zipInput.Status()));
      return result;
    }
    if (std::none_of(result.diagnostics.begin(), result.diagnostics.end(),
                     [](const auto &diagnostic) { return IsFatalDiagnostic(diagnostic.code); }))
      extracted.Commit();

    if (result.utf8FlagMissingEntryCount > 0) {
      AddDiagnostic(result, ArchiveDiagnosticCode::Utf8FallbackUsed,
                    "GDTF archive uses valid UTF-8 filenames without the ZIP "
                    "UTF-8 flag; compatibility fallback applied to " +
                        std::to_string(result.utf8FlagMissingEntryCount) +
                        " entries.");
    }
    if (result.entries.empty()) {
      AddDiagnostic(result, ArchiveDiagnosticCode::NoReadableEntries,
                    "The GDTF archive does not contain readable entries.");
    }
  } catch (const std::filesystem::filesystem_error &error) {
    AddDiagnostic(
        result, ArchiveDiagnosticCode::FilesystemError,
        std::string("Filesystem error while extracting GDTF archive: ") +
            error.what());
  } catch (const std::system_error &error) {
    AddDiagnostic(result, ArchiveDiagnosticCode::FilesystemError,
                  std::string("System error while extracting GDTF archive: ") +
                      error.what());
  } catch (const std::exception &error) {
    AddDiagnostic(
        result, ArchiveDiagnosticCode::UnexpectedException,
        std::string("Unexpected error while extracting GDTF archive: ") +
            error.what());
  } catch (...) {
    AddDiagnostic(result, ArchiveDiagnosticCode::UnexpectedException,
                  "Unknown error while extracting GDTF archive.");
  }
  return result;
}

} // namespace gdtf
