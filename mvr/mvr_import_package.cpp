#include "recovery_profile.h"
#include "packaged_resource_identity.h"
#include "file_import_utils.h"
#include "performance_metrics.h"
/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "mvr_import_package.h"

#include "archive_entry_path.h"
#include "archive_zip_transfer.h"
#include "wx_path_utils.h"
#include "filesystem_path_utils.h"
#include "logger.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <functional>
#include <iomanip>
#include <memory>
#include <sstream>
#include <unordered_set>

#include <wx/filename.h>
#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace fs = std::filesystem;

namespace {

// Converts a UTF-8 filesystem string without changing its byte sequence.
std::string ToString(const std::u8string &value) {
  return std::string(value.begin(), value.end());
}

// Removes surrounding ASCII whitespace from an archive path.
std::string Trim(const std::string &value) {
  const char *whitespace = " \t\r\n";
  const size_t start = value.find_first_not_of(whitespace);
  if (start == std::string::npos)
    return {};
  const size_t end = value.find_last_not_of(whitespace);
  return value.substr(start, end - start + 1);
}

// Converts archive separators to their portable representation.
std::string NormalizeSlashes(std::string path) {
  return perastage::archive::NormalizeEntrySeparators(std::move(path));
}

// Lowercases ASCII text used for portable archive comparisons.
std::string ToLowerAscii(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return text;
}

// Reports whether a destination path risks the legacy Windows path limit.
bool IsPathLikelyTooLong(const fs::path &path) {
#ifdef _WIN32
  constexpr size_t kLegacyMaxPathSafetyLimit = 245;
  return ToString(path.u8string()).size() >= kLegacyMaxPathSafetyLimit;
#else
  (void)path;
  return false;
#endif
}

// Keep portable archive identities while avoiding host-reserved names.
bool NeedsPathRemap(const fs::path &target, const fs::path &relative) {
#ifdef _WIN32
  if (std::ranges::any_of(relative, [](const fs::path &part) {
        return !part.empty() && part != "." &&
               perastage::archive::IsWindowsDeviceOrAlias(part);
      }))
    return true;
#else
  (void)relative;
#endif
  return IsPathLikelyTooLong(target);
}

// Folds only ASCII uppercase characters for platform-neutral archive identity.
std::string FoldArchiveIdentityAscii(std::string text) {
  for (char &ch : text) {
    if (ch >= 'A' && ch <= 'Z')
      ch = static_cast<char>(ch - 'A' + 'a');
  }
  return text;
}

// Escapes control characters in archive identities used by diagnostics.
std::string EscapeArchiveIdentity(const std::string &identity) {
  std::ostringstream escaped;
  for (unsigned char ch : identity) {
    if (ch < 32 || ch == 127) {
      escaped << "\\x" << std::hex << std::setw(2) << std::setfill('0')
              << static_cast<int>(ch) << std::dec;
    } else {
      escaped << static_cast<char>(ch);
    }
  }
  return escaped.str();
}

// Extracts an MVR stream while preserving archive safety and collision rules.
bool ExtractArchive(wxInputStream &input, runtime_storage::TemporaryWorkspace &workspace,
                    std::unordered_map<std::string, std::string> &pathRemap,
                    std::vector<MvrImportDiagnostic> &diagnostics,
                    bool logActivity, perastage::archive::Limits limits) {
  performance::Scope metric(performance::Work::Extraction);
  const fs::path &destination = workspace.Path();
  using namespace perastage::archive;
  zip::BoundedZip reader(input, limits);
  zip::DiskHeadroom disk(destination);
  std::unordered_map<std::string, std::string> identityByFoldedKey;
  std::unordered_map<std::string, fs::path> extractedPathByIdentity;
  std::unordered_map<std::string, std::string> payloadHashes;
  std::unordered_set<std::string> ambiguousFoldedKeys;

  while (auto entry = reader.Next()) {
    const auto logicalName = entry->GetName(wxPATH_UNIX);
    const auto name = logicalName.ToUTF8();
    const std::string entryName = name ? std::string(name.data(), name.length()) : std::string();
    const std::string normalizedUnsafeCheck = NormalizeSlashes(entryName);
    const fs::path relativeEntryPath =
        PathUtils::PathFromUtf8(normalizedUnsafeCheck);
    if (perastage::archive::IsUnsafeNormalizedEntryPath(
            normalizedUnsafeCheck) ||
        relativeEntryPath.is_absolute() || relativeEntryPath.has_root_name()) {
      if (logActivity)
        Logger::Instance().Log(Logger::Level::Warn,
                               "Skipping unsafe MVR archive entry: " +
                                   entryName);
      continue;
    }
    fs::path fullPath = destination / relativeEntryPath;

    const bool needsRemap = NeedsPathRemap(fullPath, relativeEntryPath);
    if (entry->IsDir() && (needsRemap || relativeEntryPath.lexically_normal() == ".")) continue;
    if (!needsRemap && !IsContainedExtractionPath(destination, fullPath)) {
      diagnostics.push_back({"unsafe_mvr_destination", "Rejected unsafe MVR destination: " + entryName});
      return false;
    }
    if (entry->IsDir()) {
      std::error_code error;
      fs::create_directories(fullPath, error);
      if (error) {
        diagnostics.push_back({"mvr_archive_write_failed", "Could not create MVR directory: " + entryName});
        return false;
      }
      continue;
    }

    const std::string archiveIdentity = normalizedUnsafeCheck;
    const std::string foldedIdentity =
        FoldArchiveIdentityAscii(archiveIdentity);
    if (ambiguousFoldedKeys.contains(foldedIdentity)) {
      pathRemap.erase(mvr::NormalizeImportArchivePath(archiveIdentity));
      continue;
    }
    auto priorIdentityIt = identityByFoldedKey.find(foldedIdentity);
    if (priorIdentityIt != identityByFoldedKey.end()) {
      const bool exactDuplicate = priorIdentityIt->second == archiveIdentity;
      const char *code = exactDuplicate ? "duplicate_mvr_archive_entry"
                                        : "case_colliding_mvr_archive_entry";
      diagnostics.push_back(
          {code, std::string("Rejected ambiguous MVR archive entries '") +
                     EscapeArchiveIdentity(priorIdentityIt->second) +
                     "' and '" + EscapeArchiveIdentity(archiveIdentity) +
                     "'."});
      auto extractedIt = extractedPathByIdentity.find(priorIdentityIt->second);
      if (extractedIt != extractedPathByIdentity.end()) {
        std::error_code removeEc;
        fs::remove(extractedIt->second, removeEc);
        if (removeEc) {
          diagnostics.push_back({"mvr_archive_write_failed", "Could not discard ambiguous MVR resource: " + entryName});
          return false;
        }
        extractedPathByIdentity.erase(extractedIt);
      }
      pathRemap.erase(mvr::NormalizeImportArchivePath(priorIdentityIt->second));
      pathRemap.erase(mvr::NormalizeImportArchivePath(archiveIdentity));
      ambiguousFoldedKeys.insert(foldedIdentity);
      if (foldedIdentity == "generalscenedescription.xml")
        return false;
      continue;
    }
    identityByFoldedKey.emplace(foldedIdentity, archiveIdentity);

    if (!needsRemap) {
      std::error_code error;
      fs::create_directories(fullPath.parent_path(), error);
      if (error) {
        diagnostics.push_back({"mvr_archive_write_failed", "Could not create MVR parent directory: " + entryName});
        return false;
      }
    }

    const std::string normalizedEntryName =
        mvr::NormalizeImportArchivePath(entryName);
    const size_t fullPathLength = ToString(fullPath.u8string()).size();
    const auto tryOpenOutput = [&](const fs::path &path) {
      std::error_code error;
      if (!IsContainedExtractionPath(destination, path) || fs::exists(path, error) || error)
        return std::ofstream{};
      return std::ofstream(path, std::ios::binary);
    };

    std::ofstream output;
    bool remapped = false;
    if (!needsRemap)
      output = tryOpenOutput(fullPath);

    if (!output.is_open()) {
      const fs::path longDir = destination / "_long";
      const std::string extension =
          ToString(PathUtils::PathFromUtf8(entryName).extension().u8string());
      const std::string hashBase =
          std::to_string(std::hash<std::string>{}(normalizedEntryName));
      std::error_code error;
      if (!IsContainedExtractionPath(destination, longDir)) return false;
      fs::create_directories(longDir, error);
      if (error) {
        diagnostics.push_back({"mvr_archive_write_failed", "Could not create long-path workspace: " + entryName});
        return false;
      }

      for (int suffix = 0; suffix < 64 && !output.is_open(); ++suffix) {
        std::string candidateName = hashBase;
        if (suffix > 0)
          candidateName += "_" + std::to_string(suffix);
        candidateName += extension;
        const fs::path candidatePath =
            longDir / PathUtils::PathFromUtf8(candidateName);
        output = tryOpenOutput(candidatePath);
        if (output.is_open()) {
          fullPath = candidatePath;
          pathRemap[normalizedEntryName] = ToString(
              (fs::path("_long") / PathUtils::PathFromUtf8(candidateName))
                  .u8string());
          remapped = true;
        }
      }
    }

    if (!output.is_open()) {
      std::ostringstream message;
      message << "Cannot create file while extracting MVR entry. entry='"
              << entryName << "', path='" << ToString(fullPath.u8string())
              << "', pathLength=" << fullPathLength;
      diagnostics.push_back({"mvr_archive_write_failed", message.str()});
      return false;
    }

    if (remapped) {
      const std::string remappedPath = pathRemap[normalizedEntryName];
      std::ostringstream warning;
      warning << "MVR extraction remapped host-incompatible entry. entry='" << entryName
              << "', remapped='" << remappedPath
              << "', originalLength=" << fullPathLength;
      if (logActivity)
        Logger::Instance().Log(Logger::Level::Warn, warning.str());
    }


    FileImportUtils::detail::Sha256State contentHash;
    const auto hashChunk = [&](const char *buffer, std::size_t count) {
      FileImportUtils::detail::UpdateSha256(contentHash,
          reinterpret_cast<const uint8_t *>(buffer), count);
    };
    const auto limit = foldedIdentity == "generalscenedescription.xml"
                           ? SceneXmlBytes : limits.entryBytes;
    if (!zip::TransferFile(reader, output, disk, hashChunk, limit)) {
      const auto status = reader.Good() ? zip::TransferStatus::WriteError : reader.Status();
      diagnostics.push_back({"mvr_archive_entry_failed",
                             entryName + ": " + zip::TransferMessage(status)});
      return false;
    }
    payloadHashes[archiveIdentity] = FileImportUtils::detail::FinalizeSha256(contentHash);
    extractedPathByIdentity[archiveIdentity] = fullPath;
  }
  if (!reader.Good()) {
    diagnostics.push_back({"mvr_archive_read_failed", zip::TransferMessage(reader.Status())});
    return false;
  }
  // Include the complete package namespace, including external textures. Equal
  // model bytes in packages with different companion resources must not alias.
  std::vector<std::string> manifest;
  for (const auto &[identity, path] : extractedPathByIdentity) {
    const auto hash = payloadHashes.find(identity);
    if (hash != payloadHashes.end())
      manifest.push_back(std::to_string(identity.size()) + ":" + identity + hash->second);
  }
  std::sort(manifest.begin(), manifest.end());
  FileImportUtils::detail::Sha256State packageHash;
  for (const auto &entry : manifest)
    FileImportUtils::detail::UpdateSha256(packageHash,
        reinterpret_cast<const uint8_t *>(entry.data()), entry.size());
  const auto packageIdentity = FileImportUtils::detail::FinalizeSha256(packageHash);
  for (const auto &[identity, path] : extractedPathByIdentity) {
    const auto extension = ToLowerAscii(path.extension().string());
    if (extension == ".3ds" || extension == ".gdtf")
      workspace.KeepAlive(packaged_resources::Register(path,
          packageIdentity + ":" + std::to_string(identity.size()) + ":" + identity));
  }
  return true;
}

// Locates the normative root scene XML or its legacy case-insensitive variant.
fs::path FindSceneXml(const fs::path &rootPath) {
  fs::path sceneFile = rootPath / "GeneralSceneDescription.xml";
  std::error_code error;
  if (fs::exists(sceneFile, error) && !error)
    return sceneFile;

  error.clear();
  for (const auto &entry : fs::directory_iterator(rootPath, error)) {
    if (error)
      break;
    std::error_code regularFileError;
    if (entry.is_regular_file(regularFileError) && !regularFileError &&
        ToLowerAscii(entry.path().filename().string()) ==
            "generalscenedescription.xml") {
      return entry.path();
    }
  }
  return {};
}

} // namespace

namespace mvr {

// Normalizes a packaged resource path for importer lookup and remapping.
std::string NormalizeImportArchivePath(const std::string &archivePath) {
  std::string normalized = Trim(NormalizeSlashes(archivePath));
  const std::string lowered = ToLowerAscii(normalized);
  const size_t gdtfPos = lowered.rfind(".gdtf");
  if (gdtfPos != std::string::npos && gdtfPos > 0) {
    size_t trimPos = gdtfPos;
    while (trimPos > 0 && normalized[trimPos - 1] == ' ')
      --trimPos;
    if (trimPos != gdtfPos)
      normalized.erase(trimPos, gdtfPos - trimPos);
  }
  return normalized;
}

// Safely extracts an MVR stream and locates its root scene description.
std::optional<ImportPackage>
AcquireImportPackage(wxInputStream &input,
                     std::vector<MvrImportDiagnostic> &diagnostics,
                     bool logActivity, perastage::archive::Limits limits) {
  runtime_storage::TemporaryWorkspace workspace("mvr-import", logActivity);
  if (!workspace.IsValid()) {
    if (logActivity)
      Logger::Instance().Log("Failed to create MVR import workspace.");
    return std::nullopt;
  }

  const fs::path rootPath = workspace.Path();
  std::unordered_map<std::string, std::string> pathRemap;
  if (!input.IsSeekable()) {
    using namespace perastage::archive;
    runtime_storage::TemporaryWorkspace spool("mvr-stream", logActivity);
    if (!spool.IsValid()) return std::nullopt;
    const auto source = spool.Path() / "source.mvr";
    std::ofstream output(source, std::ios::binary);
    if (!output) return std::nullopt;
    zip::DiskHeadroom disk(spool.Path());
    std::array<char, 64 * 1024> buffer;
    std::uint64_t total = 0;
    while (true) {
      input.Read(buffer.data(), buffer.size());
      const auto count = input.LastRead();
      if (count > limits.totalBytes - total || !disk.Reserve(count)) {
        diagnostics.push_back({"mvr_archive_spool_failed", "MVR input exceeded the staging limit or available disk space."});
        return std::nullopt;
      }
      total += count;
      output.write(buffer.data(), static_cast<std::streamsize>(count));
      if (!output || input.GetLastError() == wxSTREAM_READ_ERROR) {
        diagnostics.push_back({"mvr_archive_spool_failed", "Could not stage MVR input."});
        return std::nullopt;
      }
      if (!count) break;
    }
    if (!input.Eof() || !zip::FinishOutput(output)) {
      diagnostics.push_back({"mvr_archive_spool_failed", "Could not finalize MVR input."});
      return std::nullopt;
    }
    wxFileInputStream staged(WxPathUtils::WxStringFromFilesystemPath(source));
    if (!staged.IsOk() || !ExtractArchive(staged, workspace, pathRemap, diagnostics, logActivity, limits))
      return std::nullopt;
  } else if (!ExtractArchive(input, workspace, pathRemap, diagnostics, logActivity, limits)) {
    if (logActivity)
      Logger::Instance().Log("Failed to extract MVR file.");
    return std::nullopt;
  }

  int extractedGdtfEntryCount = 0;
  std::error_code countError;
  for (const auto &entry : fs::directory_iterator(rootPath, countError)) {
    if (countError)
      break;
    std::error_code regularFileError;
    if (entry.is_regular_file(regularFileError) && !regularFileError &&
        ToLowerAscii(entry.path().extension().string()) == ".gdtf") {
      ++extractedGdtfEntryCount;
    }
  }
  if (logActivity)
    Logger::Instance().Log(Logger::Level::Info,
                           "MVR extraction diagnostics: basePath='" +
                               ToString(rootPath.u8string()) +
                               "', extractedGdtfEntries=" +
                               std::to_string(extractedGdtfEntryCount));

  const fs::path sceneXmlPath = FindSceneXml(rootPath);
  if (sceneXmlPath.empty()) {
    if (logActivity)
      Logger::Instance().Log("Missing GeneralSceneDescription.xml in MVR.");
    return std::nullopt;
  }

  return ImportPackage{std::move(workspace), rootPath, sceneXmlPath,
                       std::move(pathRemap)};
}

// Adapts owned bytes to the established stream-based package reader.
std::optional<ImportPackage>
AcquireImportPackage(const std::vector<std::uint8_t> &bytes,
                     std::vector<MvrImportDiagnostic> &diagnostics,
                     bool logActivity, perastage::archive::Limits limits) {
  if (bytes.empty())
    return std::nullopt;
  wxMemoryInputStream input(bytes.data(), bytes.size());
  return AcquireImportPackage(input, diagnostics, logActivity, limits);
}

// Adapts a filesystem path to the established stream-based package reader.
std::optional<ImportPackage>
AcquireImportPackage(const std::filesystem::path &path,
                     std::vector<MvrImportDiagnostic> &diagnostics,
                     bool logActivity, perastage::archive::Limits limits) {
  wxFileInputStream input(wxString(path.wstring()));
  if (!input.IsOk())
    return std::nullopt;
  return AcquireImportPackage(input, diagnostics, logActivity, limits);
}

} // namespace mvr

bool mvr::recovery::WritePackage(const std::filesystem::path &path,
                                 const std::string &xml) {
  wxFFileOutputStream file(wxString::FromUTF8(PathUtils::PathToUtf8(path)));
  if (!file.IsOk()) return false;
  wxZipOutputStream zip(file);
  return zip.PutNextEntry("description.xml", wxDateTime(1, wxDateTime::Jan, 1980)) &&
         zip.Write(xml.data(), xml.size()).IsOk() && zip.CloseEntry() &&
         zip.Close() && file.Close();
}
