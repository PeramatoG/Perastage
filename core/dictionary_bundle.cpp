#include "dictionary_bundle.h"
#include "archive_entry_path.h"
#include "archive_staging_directory.h"
#include "project_archive_publication.h"
#include "archive_zip_transfer.h"
#include "wx_path_utils.h"
#include "runtime_storage.h"
#include "active_dictionary_storage.h"
#include "gdtfdictionary.h"
#include "trussdictionary.h"
#include "filesystem_path_utils.h"

#include "dictionary_json_contract.h"
#include "json.hpp"
#include "projectutils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace fs = std::filesystem;

namespace DictionaryBundle {
namespace {

constexpr const char *kBundleKind = "perastage.dictionary_bundle";
constexpr int kFormatVersion = 1;

struct AssetPayload {
  fs::path sourcePath;
  std::string archivePath;
  std::string checksum;
  uintmax_t size = 0;
};

std::string ToLowerCopy(std::string value) {
  std::transform(
      value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

// Preserves the bundle checksum format while processing assets in fixed chunks.
template <class Sink>
bool StreamAsset(const fs::path &path, uintmax_t &size, std::string &checksum, Sink &&sink) {
  std::error_code error;
  if (!fs::is_regular_file(path, error) || error) return false;
  std::ifstream input(path, std::ios::binary);
  if (!input) return false;
  std::array<char, 64 * 1024> buffer;
  std::uint64_t hash = 1469598103934665603ull;
  size = 0;
  while (input.read(buffer.data(), buffer.size()) || input.gcount()) {
    const auto count = static_cast<std::size_t>(input.gcount());
    if (count > perastage::archive::MvrLimits.entryBytes - size ||
        !sink(buffer.data(), count))
      return false;
    size += count;
    for (std::size_t index = 0; index < count; ++index) {
      hash ^= static_cast<unsigned char>(buffer[index]);
      hash *= 1099511628211ull;
    }
  }
  if (!input.eof() || input.bad()) return false;
  std::ostringstream label;
  label << "fnv1a64:" << std::hex << std::setfill('0') << std::setw(16) << hash;
  checksum = label.str();
  return true;
}

bool InspectAsset(const fs::path &path, uintmax_t &size, std::string &checksum) {
  return StreamAsset(path, size, checksum, [](const char *, std::size_t) { return true; });
}

std::string TypeToString(const Type type) {
  switch (type) {
  case Type::Fixtures:
    return "fixtures";
  case Type::Trusses:
    return "trusses";
  }
  return "unknown";
}

bool IsZipByHeader(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  if (!input.is_open())
    return false;
  unsigned char sig[2] = {};
  input.read(reinterpret_cast<char *>(sig), sizeof(sig));
  return input.gcount() == static_cast<std::streamsize>(sizeof(sig)) &&
         sig[0] == 'P' && sig[1] == 'K';
}

bool BeginZipEntry(wxZipOutputStream &zip, const std::string &name) {
  auto *entry = new wxZipEntry();
  entry->SetName(wxString::FromUTF8(name), wxPATH_UNIX);
  entry->SetMethod(wxZIP_METHOD_DEFLATE);
  return zip.PutNextEntry(entry);
}

bool WriteZipEntryFromBytes(wxZipOutputStream &zip,
                            const std::string &entryName,
                            const std::vector<unsigned char> &bytes) {
  if (!BeginZipEntry(zip, entryName)) return false;
  if (!bytes.empty()) {
    zip.Write(bytes.data(), bytes.size());
    if (zip.LastWrite() != bytes.size() || !zip.IsOk()) return false;
  }
  return zip.CloseEntry();
}

bool WriteZipAsset(wxZipOutputStream &zip, const AssetPayload &asset) {
  if (!BeginZipEntry(zip, asset.archivePath)) return false;
  uintmax_t size = 0;
  std::string checksum;
  return StreamAsset(asset.sourcePath, size, checksum, [&](const char *bytes, std::size_t count) {
    zip.Write(bytes, count);
    return zip.IsOk() && zip.LastWrite() == count;
  }) && size == asset.size && checksum == asset.checksum && zip.CloseEntry();
}

std::string BaseNameForArchive(const fs::path &path, size_t fallbackIndex) {
  const std::string filename = path.filename().string();
  if (!filename.empty())
    return filename;
  return "asset_" + std::to_string(fallbackIndex) + ".bin";
}

runtime_storage::TemporaryWorkspace MakeTempStagingWorkspace() {
  return runtime_storage::TemporaryWorkspace("dictionary-bundle");
}

bool SerializeJsonToBytes(const nlohmann::json &json,
                          std::vector<unsigned char> &outBytes) {
  const std::string text = json.dump(2);
  outBytes.assign(text.begin(), text.end());
  return true;
}

nlohmann::json BuildFixturesEntriesJson(
    const std::unordered_map<std::string, GdtfDictionary::Entry> &dict,
    std::vector<AssetPayload> &assets, std::string &error) {
  nlohmann::json entries = nlohmann::json::object();
  std::unordered_map<std::string, std::string> sourceToArchivePath;
  size_t assetIndex = 0;

  std::vector<std::string> keys;
  keys.reserve(dict.size());
  for (const auto &[name, _] : dict)
    keys.push_back(name);
  std::sort(keys.begin(), keys.end());

  for (const auto &name : keys) {
    const auto &entry = dict.at(name);
    if (entry.path.empty() && entry.mode.empty() && entry.category.empty() &&
        entry.visualColorHex.empty())
      continue;

    nlohmann::json outputEntry = nlohmann::json::object();
    if (!entry.path.empty()) {
      const fs::path sourcePath = PathUtils::PathFromUtf8(entry.path);
      if (!fs::exists(sourcePath)) {
        error = "Missing fixture asset for entry '" + name + "': " + entry.path;
        return {};
      }

      const std::string sourceKey = sourcePath.lexically_normal().string();
      auto archiveIt = sourceToArchivePath.find(sourceKey);
      if (archiveIt == sourceToArchivePath.end()) {
        const std::string archivePath =
            "assets/" + BaseNameForArchive(sourcePath, assetIndex++);
        AssetPayload payload;
        payload.sourcePath = sourcePath;
        payload.archivePath = archivePath;
        if (!InspectAsset(sourcePath, payload.size, payload.checksum)) {
          error = "Could not read fixture asset: " + entry.path;
          return {};
        }
        assets.push_back(payload);
        sourceToArchivePath[sourceKey] = archivePath;
        outputEntry["file"] = archivePath;
      } else {
        outputEntry["file"] = archiveIt->second;
      }
    }

    if (!entry.mode.empty())
      outputEntry["mode"] = entry.mode;
    if (!entry.category.empty())
      outputEntry["category"] = entry.category;
    if (!entry.visualColorHex.empty())
      outputEntry["visual_color"] = entry.visualColorHex;

    if (!outputEntry.empty())
      entries[name] = std::move(outputEntry);
  }

  return entries;
}

nlohmann::json
BuildTrussEntriesJson(const std::unordered_map<std::string, std::string> &dict,
    std::vector<AssetPayload> &assets, std::string &error) {
  nlohmann::json entries = nlohmann::json::object();
  std::unordered_map<std::string, std::string> sourceToArchivePath;
  size_t assetIndex = 0;

  std::vector<std::string> keys;
  keys.reserve(dict.size());
  for (const auto &[name, _] : dict)
    keys.push_back(name);
  std::sort(keys.begin(), keys.end());

  for (const auto &name : keys) {
    const std::string &source = dict.at(name);
    if (source.empty())
      continue;

    const fs::path sourcePath = PathUtils::PathFromUtf8(source);
    if (!fs::exists(sourcePath)) {
      error = "Missing truss asset for entry '" + name + "': " + source;
      return {};
    }

    const std::string sourceKey = sourcePath.lexically_normal().string();
    auto archiveIt = sourceToArchivePath.find(sourceKey);
    if (archiveIt == sourceToArchivePath.end()) {
      const std::string archivePath =
          "assets/" + BaseNameForArchive(sourcePath, assetIndex++);
      AssetPayload payload;
      payload.sourcePath = sourcePath;
      payload.archivePath = archivePath;
      if (!InspectAsset(sourcePath, payload.size, payload.checksum)) {
        error = "Could not read truss asset: " + source;
        return {};
      }
      assets.push_back(payload);
      sourceToArchivePath[sourceKey] = archivePath;
      entries[name] = nlohmann::json{{"file", archivePath}};
    } else {
      entries[name] = nlohmann::json{{"file", archiveIt->second}};
    }
  }

  return entries;
}

bool WriteBundle(const fs::path &outputZipPath,
                 const std::string &dictionaryType,
                 const nlohmann::json &entries,
                 const std::vector<AssetPayload> &assets, std::string &error) {
  using namespace perastage::archive;
  if (assets.size() > MvrLimits.entries - 2) {
    error = "Dictionary bundle exceeds the archive entry limit.";
    return false;
  }
  std::unordered_set<std::string> paths;
  for (const auto &asset : assets) {
    if (!paths.insert(ToLowerCopy(asset.archivePath)).second) {
      error = "Dictionary bundle has conflicting archive asset names.";
      return false;
    }
  }
  StagingDirectory stage(outputZipPath.parent_path());
  if (!stage.Valid()) {
    error = "Could not create dictionary bundle staging directory.";
    return false;
  }
  const auto temporary = stage.Path() / "dictionary.zip";
  wxFileOutputStream output(WxPathUtils::WxStringFromFilesystemPath(temporary));
  if (!output.IsOk()) {
    error = "Could not create ZIP file";
    return false;
  }

  wxZipOutputStream zip(output);
  nlohmann::json manifest;
  manifest["kind"] = kBundleKind;
  manifest["format_version"] = kFormatVersion;
  manifest["dictionary_type"] = dictionaryType;
  manifest["dictionary_file"] = "dictionary.json";
  manifest["entries"] = entries;

  nlohmann::json manifestAssets = nlohmann::json::array();
  for (const auto &asset : assets) {
    manifestAssets.push_back(nlohmann::json{{"path", asset.archivePath},
                                            {"checksum", asset.checksum},
                                            {"size", asset.size}});
  }
  manifest["assets"] = std::move(manifestAssets);

  std::vector<unsigned char> manifestBytes;
  SerializeJsonToBytes(manifest, manifestBytes);
  if (manifestBytes.size() > 64 * MiB ||
      !WriteZipEntryFromBytes(zip, "manifest.json", manifestBytes)) {
    error = "Could not write dictionary bundle manifest.";
    return false;
  }

  const nlohmann::json dictionaryRoot =
      DictionaryJsonContract::MakeRoot(dictionaryType, entries);
  std::vector<unsigned char> dictionaryBytes;
  SerializeJsonToBytes(dictionaryRoot, dictionaryBytes);
  if (dictionaryBytes.size() > 64 * MiB ||
      !WriteZipEntryFromBytes(zip, "dictionary.json", dictionaryBytes)) {
    error = "Could not write dictionary bundle metadata.";
    return false;
  }

  std::uint64_t total = manifestBytes.size() + dictionaryBytes.size();
  for (const auto &asset : assets) {
    if (asset.size > MvrLimits.totalBytes - total || !WriteZipAsset(zip, asset)) {
      error = "Failed to pack asset into ZIP: " + asset.sourcePath.string();
      return false;
    }
    total += asset.size;
  }
  if (!zip.Close() || !output.Close()) {
    error = "Could not finalize dictionary bundle.";
    return false;
  }
  return project_archive::Publish(temporary, outputZipPath, error);
}


// Returns true when a ZIP archive path is relative and cannot escape staging.
bool IsSafeArchivePath(const std::string &name) {
  if (name.empty())
    return false;
  const fs::path path = PathUtils::PathFromUtf8(name);
  if (path.is_absolute())
    return false;
  for (const auto &part : path) {
    const std::string text = part.string();
    if (text == ".." || text.empty())
      return false;
  }
  return true;
}

// Removes a path without surfacing cleanup failures.
void RemoveIfExists(const fs::path &path) {
  if (path.empty())
    return;
  std::error_code ec;
  fs::remove_all(path, ec);
}


// Returns a unique sibling path for transaction staging or backup files.
fs::path MakeUniqueSiblingPath(const fs::path &basePath, const std::string &suffix) {
  const auto seed = std::chrono::system_clock::now().time_since_epoch().count();
  return basePath.parent_path() /
         (basePath.filename().string() + suffix + "." + std::to_string(seed));
}

// Returns true when two existing files contain the same bytes.
bool FilesHaveSameContent(const fs::path &lhs, const fs::path &rhs) {
  std::error_code ec;
  if (!fs::exists(lhs, ec) || ec || !fs::exists(rhs, ec) || ec)
    return false;
  if (fs::file_size(lhs, ec) != fs::file_size(rhs, ec) || ec)
    return false;
  std::ifstream a(lhs, std::ios::binary);
  std::ifstream b(rhs, std::ios::binary);
  return std::equal(std::istreambuf_iterator<char>(a), {},
                    std::istreambuf_iterator<char>(b));
}

// Moves an existing file or directory aside for transactional rollback.
bool BackupPath(const fs::path &path, fs::path &backupPath) {
  std::error_code ec;
  if (!fs::exists(path, ec) || ec)
    return true;
  backupPath = path;
  backupPath += ".bundle-import.bak";
  RemoveIfExists(backupPath);
  fs::rename(path, backupPath, ec);
  if (!ec)
    return true;
  ec.clear();
  fs::copy(path, backupPath,
           fs::copy_options::recursive | fs::copy_options::overwrite_existing,
           ec);
  if (ec)
    return false;
  RemoveIfExists(path);
  return true;
}

// Restores a previously backed up path after a failed transaction.
void RestoreBackup(const fs::path &backupPath, const fs::path &targetPath) {
  if (backupPath.empty())
    return;
  RemoveIfExists(targetPath);
  std::error_code ec;
  fs::rename(backupPath, targetPath, ec);
}

bool ExtractArchive(const fs::path &zipPath, const fs::path &destination,
                    std::string &error) {
  using namespace perastage::archive;
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(zipPath));
  if (!input.IsOk()) {
    error = "Could not open ZIP file";
    return false;
  }

  zip::BoundedZip reader(input, MvrLimits);
  zip::DiskHeadroom disk(destination);
  while (auto entry = reader.Next()) {
    if (entry->IsDir()) continue;
    const auto entryName = entry->GetName(wxPATH_UNIX).ToStdString(wxConvUTF8);
    const fs::path outPath = destination / PathUtils::PathFromUtf8(entryName);
    if (!IsSafeArchivePath(entryName) || IsUnsafeNormalizedEntryPath(entryName) ||
        !IsContainedExtractionPath(destination, outPath)) {
      error = "ZIP entry uses an unsafe path: " + entryName;
      return false;
    }
    std::error_code ec;
    fs::create_directories(outPath.parent_path(), ec);
    if (ec || fs::exists(outPath, ec) || ec) {
      error = "Could not create ZIP destination: " + entryName;
      return false;
    }

    std::ofstream out(outPath, std::ios::binary);
    const auto limit = outPath.extension() == ".json" ? 64 * MiB : MvrLimits.entryBytes;
    if (!out || !zip::TransferFile(reader, out, disk, [](const char *, std::size_t) {}, limit)) {
      error = entryName + ": " + zip::TransferMessage(
          reader.Good() ? zip::TransferStatus::WriteError : reader.Status());
      return false;
    }
  }
  if (!reader.Good()) error = zip::TransferMessage(reader.Status());
  return reader.Good();
}

bool ReadJsonFile(const fs::path &path, nlohmann::json &outJson,
                  std::string &error) {
  std::ifstream in(path);
  if (!in.is_open()) {
    error = "Could not open JSON file: " + path.string();
    return false;
  }

  try {
    in >> outJson;
  } catch (const std::exception &ex) {
    error = "Could not parse JSON file '" + path.string() + "': " + ex.what();
    return false;
  }
  return true;
}

bool ResolveEntryFileField(nlohmann::json &entryJson, std::string &pathOut) {
  pathOut.clear();
  if (entryJson.is_string()) {
    pathOut = entryJson.get<std::string>();
    return !pathOut.empty();
  }
  if (!entryJson.is_object())
    return false;
  if (entryJson.contains("file") && entryJson["file"].is_string()) {
    pathOut = entryJson["file"].get<std::string>();
    return !pathOut.empty();
  }
  if (entryJson.contains("path") && entryJson["path"].is_string()) {
    pathOut = entryJson["path"].get<std::string>();
    return !pathOut.empty();
  }
  return false;
}

void RewriteEntryFileField(nlohmann::json &entryJson,
                           const std::string &rewrittenPath) {
  if (entryJson.is_string()) {
    entryJson = rewrittenPath;
    return;
  }
  if (!entryJson.is_object()) {
    entryJson = nlohmann::json{{"file", rewrittenPath}};
    return;
  }
  entryJson["file"] = rewrittenPath;
  if (entryJson.contains("path"))
    entryJson.erase("path");
}

} // namespace

bool ExportFixturesBundle(
    const std::unordered_map<std::string, GdtfDictionary::Entry> &dict,
    const std::string &outputZipPath, std::string &error) {
  std::vector<AssetPayload> assets;
  const nlohmann::json entries = BuildFixturesEntriesJson(dict, assets, error);
  if (!error.empty())
    return false;

  if (!WriteBundle(PathUtils::PathFromUtf8(outputZipPath), "fixtures",
                   entries, assets, error))
    return false;
  return ValidateBundleFile(outputZipPath, Type::Fixtures, error);
}

bool ExportTrussesBundle(
    const std::unordered_map<std::string, std::string> &dict,
    const std::string &outputZipPath, std::string &error) {
  std::vector<AssetPayload> assets;
  const nlohmann::json entries = BuildTrussEntriesJson(dict, assets, error);
  if (!error.empty())
    return false;

  if (!WriteBundle(PathUtils::PathFromUtf8(outputZipPath), "trusses", entries,
                   assets, error))
    return false;
  return ValidateBundleFile(outputZipPath, Type::Trusses, error);
}

PreparedImport PrepareBundleImport(const std::string &importPath,
                                   Type expectedType) {
  PreparedImport result;
  result.type = expectedType;

  const fs::path path = PathUtils::PathFromUtf8(importPath);
  if (!fs::exists(path))
    return result;

  const std::string lowerExt = ToLowerCopy(path.extension().string());
  if (lowerExt != ".zip" && !IsZipByHeader(path))
    return result;

  auto stagingWorkspace = MakeTempStagingWorkspace();
  fs::path stagingDir = stagingWorkspace.Path();
  if (stagingDir.empty()) {
    result.errors.push_back(
        "Could not create temporary staging directory for bundle import");
    return result;
  }

  result.staging_directory = stagingDir;
  result.staging_lease = stagingWorkspace.TransferToSceneLease();

  std::string extractError;
  if (!ExtractArchive(path, stagingDir, extractError)) {
    result.errors.push_back(extractError);
    return result;
  }

  const fs::path manifestPath = stagingDir / "manifest.json";
  if (!fs::exists(manifestPath)) {
    return result;
  }

  nlohmann::json manifest;
  std::string parseError;
  if (!ReadJsonFile(manifestPath, manifest, parseError)) {
    result.errors.push_back(parseError);
    result.is_bundle = true;
    return result;
  }

  if (!manifest.contains("kind") || !manifest["kind"].is_string() ||
      manifest["kind"].get<std::string>() != kBundleKind) {
    return result;
  }

  result.is_bundle = true;

  if (!manifest.contains("dictionary_type") ||
      !manifest["dictionary_type"].is_string()) {
    result.errors.push_back("Bundle manifest missing 'dictionary_type'");
    return result;
  }

  const std::string manifestType =
      manifest["dictionary_type"].get<std::string>();
  const std::string expectedTypeText = TypeToString(expectedType);
  if (manifestType != expectedTypeText) {
    result.errors.push_back("Bundle dictionary_type mismatch (expected '" +
                            expectedTypeText + "')");
    return result;
  }

  if (!manifest.contains("entries")) {
    result.errors.push_back("Bundle manifest missing 'entries'");
    return result;
  }

  std::unordered_map<std::string, std::string> importedAssetToLibraryPath;
  std::unordered_map<std::string, std::pair<std::string, uintmax_t>> seenAssets;
  if (!manifest.contains("assets") || !manifest["assets"].is_array()) {
    result.errors.push_back("Bundle manifest missing 'assets' array");
    return result;
  }

  for (const auto &assetJson : manifest["assets"]) {
    if (!assetJson.is_object()) {
      result.errors.push_back("Bundle manifest has invalid asset entry");
      continue;
    }
    if (!assetJson.contains("path") || !assetJson["path"].is_string() ||
        !assetJson.contains("checksum") || !assetJson["checksum"].is_string()) {
      result.errors.push_back("Bundle asset is missing required fields");
      continue;
    }

    const std::string archivePath = assetJson["path"].get<std::string>();
    if (!IsSafeArchivePath(archivePath)) {
      result.errors.push_back("Bundle asset uses an unsafe path: " + archivePath);
      continue;
    }
    const std::string expectedChecksum =
        assetJson["checksum"].get<std::string>();
    const uintmax_t expectedSize =
        assetJson.contains("size") && assetJson["size"].is_number_unsigned()
            ? assetJson["size"].get<uintmax_t>()
            : 0;
    auto seenIt = seenAssets.find(archivePath);
    if (seenIt != seenAssets.end() &&
        (seenIt->second.first != expectedChecksum ||
         seenIt->second.second != expectedSize)) {
      result.errors.push_back("Bundle asset has inconsistent duplicate metadata: " +
                              archivePath);
      continue;
    }
    seenAssets[archivePath] = {expectedChecksum, expectedSize};

    const fs::path extractedPath =
        stagingDir / PathUtils::PathFromUtf8(archivePath);
    if (!fs::exists(extractedPath)) {
      result.errors.push_back("Bundle asset not found: " + archivePath);
      continue;
    }

    uintmax_t size = 0;
    std::string actualChecksum;
    if (!InspectAsset(extractedPath, size, actualChecksum)) {
      result.errors.push_back("Could not read extracted bundle asset: " + archivePath);
      continue;
    }
    if (expectedSize != 0 && size != expectedSize) {
      result.errors.push_back("Size mismatch for asset: " + archivePath);
      continue;
    }
    if (actualChecksum != expectedChecksum) {
      result.errors.push_back("Checksum mismatch for asset: " + archivePath);
      continue;
    }

    importedAssetToLibraryPath[archivePath] = extractedPath.string();
  }

  if (!result.errors.empty())
    return result;

  nlohmann::json rewrittenEntries = manifest["entries"];
  auto rewriteSingle = [&](nlohmann::json &entryJson,
                           const std::string &entryName) {
    std::string fileField;
    if (!ResolveEntryFileField(entryJson, fileField))
      return;

    const auto importedIt = importedAssetToLibraryPath.find(fileField);
    if (importedIt == importedAssetToLibraryPath.end()) {
      result.errors.push_back(
          "Entry '" + entryName +
          "' references unknown bundle asset: " + fileField);
      return;
    }
    RewriteEntryFileField(entryJson, importedIt->second);
  };

  if (rewrittenEntries.is_object()) {
    for (auto it = rewrittenEntries.begin(); it != rewrittenEntries.end(); ++it)
      rewriteSingle(it.value(), it.key());
  } else if (rewrittenEntries.is_array()) {
    for (size_t i = 0; i < rewrittenEntries.size(); ++i) {
      nlohmann::json &entryJson = rewrittenEntries[i];
      if (!entryJson.is_object() || !entryJson.contains("name") ||
          !entryJson["name"].is_string()) {
        continue;
      }
      rewriteSingle(entryJson, entryJson["name"].get<std::string>());
    }
  } else {
    result.errors.push_back("Bundle 'entries' must be an object or array");
    return result;
  }

  if (!result.errors.empty())
    return result;

  const nlohmann::json rewrittenRoot =
      DictionaryJsonContract::MakeRoot(expectedTypeText, rewrittenEntries);
  const fs::path rewrittenPath = stagingDir / "dictionary_rewritten.json";
  std::ofstream out(rewrittenPath);
  if (!out.is_open()) {
    result.errors.push_back("Could not write rewritten dictionary snapshot");
    return result;
  }
  out << rewrittenRoot.dump(2);
  if (!perastage::archive::zip::FinishOutput(out)) {
    result.errors.push_back("Could not finalize rewritten dictionary snapshot.");
    return result;
  }
  result.rewritten_snapshot_path = rewrittenPath;

  return result;
}


// Validates a ZIP bundle without copying files into active dictionary storage.
bool ValidateBundleFile(const std::string &bundlePath, Type expectedType,
                        std::string &error) {
  error.clear();
  PreparedImport prepared = PrepareBundleImport(bundlePath, expectedType);
  const bool isValid = prepared.is_bundle && prepared.errors.empty() &&
                       !prepared.rewritten_snapshot_path.empty();
  if (!isValid) {
    if (!prepared.errors.empty())
      error = prepared.errors.front();
    else
      error = "File is not a valid Perastage dictionary ZIP bundle";
  }
  CleanupPreparedImport(prepared);
  return isValid;
}

// Applies a prepared bundle import after the user has confirmed the operation.
ApplyResult ApplyPreparedBundleImport(const PreparedImport &preparedImport,
                                      DictionaryImportPolicy policy) {
  ApplyResult result;
  if (!preparedImport.is_bundle || preparedImport.rewritten_snapshot_path.empty()) {
    result.summary.errors.push_back("No prepared bundle import is available");
    return result;
  }

  const bool isFixtures = preparedImport.type == Type::Fixtures;
  const fs::path activeDictionaryPath = PathUtils::PathFromUtf8(
      isFixtures ? GdtfDictionary::GetActiveDictionaryFilePath()
                 : TrussDictionary::GetActiveDictionaryFilePath());
  const fs::path defaultDictionaryPath =
      PathUtils::PathFromUtf8(ProjectUtils::GetWritableLibraryPath(
          isFixtures ? "fixtures" : "trusses")) /
      (isFixtures ? "gdtf_dictionary.json" : "truss_dictionary.json");
  const auto kind = isFixtures ? ActiveDictionaryStorage::DictionaryKind::Fixtures
                              : ActiveDictionaryStorage::DictionaryKind::Trusses;
  const auto layout = ActiveDictionaryStorage::BuildLayout(
      kind, activeDictionaryPath, defaultDictionaryPath);

  nlohmann::json root;
  std::string error;
  if (!ReadJsonFile(preparedImport.rewritten_snapshot_path, root, error)) {
    result.summary.errors.push_back(error);
    return result;
  }
  auto entriesPtr = DictionaryJsonContract::GetEntriesForType(
      root, isFixtures ? "fixtures" : "trusses", error);
  if (!entriesPtr || (!(*entriesPtr)->is_object() && !(*entriesPtr)->is_array())) {
    result.summary.errors.push_back(
        error.empty() ? "Prepared bundle entries are invalid" : error);
    return result;
  }

  fs::path stagingAssets =
      MakeUniqueSiblingPath(layout.ownedAssetDirectory, ".bundle-import-assets.tmp");
  fs::path stagedJson =
      MakeUniqueSiblingPath(activeDictionaryPath, ".bundle-import-json.tmp");
  RemoveIfExists(stagingAssets);
  RemoveIfExists(stagedJson);
  std::error_code ec;
  if (!layout.isDefaultManagedDictionary && fs::exists(layout.ownedAssetDirectory, ec) && !ec)
    fs::copy(layout.ownedAssetDirectory, stagingAssets,
             fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
  fs::create_directories(stagingAssets, ec);
  if (ec) {
    result.summary.errors.push_back("Could not create staged asset directory");
    RemoveIfExists(stagingAssets);
    return result;
  }
  nlohmann::json entries = **entriesPtr;
  ActiveDictionaryStorage::AssetStorageLayout stagingLayout = layout;
  stagingLayout.ownedAssetDirectory = stagingAssets;
  auto stageEntryAsset = [&](nlohmann::json &entryJson) {
    std::string stagedPathText;
    if (!ResolveEntryFileField(entryJson, stagedPathText))
      return true;
    const fs::path stagedSource = PathUtils::PathFromUtf8(stagedPathText);
    const auto copied = FileImportUtils::CopyWithConflictPolicy(
        stagedSource, stagingAssets / stagedSource.filename(),
        FileImportUtils::ConflictPolicy::Rename);
    if (!copied.success) {
      result.summary.errors.push_back("Could not stage bundle asset: " +
                                      stagedPathText);
      return false;
    }
    RewriteEntryFileField(
        entryJson, ActiveDictionaryStorage::MakeSerializedReference(
                       stagingLayout, copied.finalPath));
    return true;
  };
  if (entries.is_object()) {
    for (auto it = entries.begin(); it != entries.end(); ++it) {
      if (!stageEntryAsset(it.value())) {
        RemoveIfExists(stagingAssets);
        return result;
      }
    }
  } else {
    for (auto &entryJson : entries) {
      if (!stageEntryAsset(entryJson)) {
        RemoveIfExists(stagingAssets);
        return result;
      }
    }
  }

  const nlohmann::json stagedRoot = DictionaryJsonContract::MakeRoot(
      isFixtures ? "fixtures" : "trusses", entries);
  std::ofstream out(stagedJson, std::ios::binary | std::ios::trunc);
  if (!out.is_open()) {
    result.summary.errors.push_back("Could not write staged bundle dictionary JSON");
    RemoveIfExists(stagingAssets);
    return result;
  }
  out << stagedRoot.dump(2);
  out.close();
  result.staged_snapshot_path = stagedJson;

  result.summary = isFixtures
                       ? GdtfDictionary::PreviewImportFromFile(stagedJson.string(), policy)
                       : TrussDictionary::PreviewImportFromFile(stagedJson.string(), policy);
  if (result.summary.HasErrors()) {
    RemoveIfExists(stagingAssets);
    RemoveIfExists(stagedJson);
    return result;
  }

  fs::path jsonBackup;
  fs::path assetBackup;
  std::vector<std::pair<fs::path, fs::path>> fileBackups;
  if (!BackupPath(activeDictionaryPath, jsonBackup) ||
      (!layout.isDefaultManagedDictionary &&
       !BackupPath(layout.ownedAssetDirectory, assetBackup))) {
    result.summary.errors.push_back("Could not back up active dictionary files");
    RestoreBackup(jsonBackup, activeDictionaryPath);
    RestoreBackup(assetBackup, layout.ownedAssetDirectory);
    RemoveIfExists(stagingAssets);
    RemoveIfExists(stagedJson);
    return result;
  }

  if (!jsonBackup.empty()) {
    fs::copy_file(jsonBackup, activeDictionaryPath,
                  fs::copy_options::overwrite_existing, ec);
    if (ec) {
      result.summary.errors.push_back("Could not restore active dictionary JSON for import");
      RestoreBackup(jsonBackup, activeDictionaryPath);
      RestoreBackup(assetBackup, layout.ownedAssetDirectory);
      RemoveIfExists(stagingAssets);
      RemoveIfExists(stagedJson);
      return result;
    }
  }

  if (layout.isDefaultManagedDictionary) {
    fs::create_directories(layout.ownedAssetDirectory, ec);
    for (const auto &entry : fs::directory_iterator(stagingAssets)) {
      const fs::path destination = layout.ownedAssetDirectory / entry.path().filename();
      if (FilesHaveSameContent(entry.path(), destination))
        continue;
      fs::path backup;
      if (!BackupPath(destination, backup)) {
        ec = std::make_error_code(std::errc::io_error);
        break;
      }
      if (!backup.empty())
        fileBackups.push_back({backup, destination});
      fs::copy_file(entry.path(), destination, fs::copy_options::overwrite_existing, ec);
      if (ec)
        break;
    }
    RemoveIfExists(stagingAssets);
  } else {
    fs::rename(stagingAssets, layout.ownedAssetDirectory, ec);
  }
  if (ec) {
    result.summary.errors.push_back("Could not install bundled dictionary files");
    RestoreBackup(jsonBackup, activeDictionaryPath);
    RestoreBackup(assetBackup, layout.ownedAssetDirectory);
    for (auto it = fileBackups.rbegin(); it != fileBackups.rend(); ++it)
      RestoreBackup(it->first, it->second);
    RemoveIfExists(stagingAssets);
    RemoveIfExists(stagedJson);
    return result;
  }

  result.summary = isFixtures
                       ? GdtfDictionary::ApplyImportFromFile(stagedJson.string(), policy)
                       : TrussDictionary::ApplyImportFromFile(stagedJson.string(), policy);
  if (result.summary.HasErrors()) {
    RestoreBackup(jsonBackup, activeDictionaryPath);
    RestoreBackup(assetBackup, layout.ownedAssetDirectory);
    for (auto it = fileBackups.rbegin(); it != fileBackups.rend(); ++it)
      RestoreBackup(it->first, it->second);
    RemoveIfExists(stagedJson);
    return result;
  }

  RemoveIfExists(jsonBackup);
  RemoveIfExists(assetBackup);
  for (const auto &backup : fileBackups)
    RemoveIfExists(backup.first);
  RemoveIfExists(stagedJson);
  return result;
}

void CleanupPreparedImport(const PreparedImport &preparedImport) {
  runtime_storage::RemoveOwnedPath(preparedImport.staging_directory,
                                   "dictionary prepared import");
}

} // namespace DictionaryBundle
