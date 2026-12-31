/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "mvr_import_resource_resolver.h"

#include "filesystem_path_utils.h"
#include "gdtfloader.h"
#include "gdtf_archive_reader.h"
#include "gdtf_description_reader.h"
#include "mvr_import_package.h"
#include "primitive_model_resources.h"
#include "trussloader.h"
#include "uuidutils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <system_error>

namespace fs = std::filesystem;

namespace mvr {
namespace {

// Trims surrounding ASCII whitespace from imported identifiers.
std::string Trim(const std::string &text) {
  const size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos)
    return {};
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// Converts ASCII characters to lower case for compatibility comparisons.
std::string ToLowerAscii(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return text;
}

// Normalizes a GDTF filename for permissive archive lookup.
std::string NormalizeGdtfLookupKey(const std::string &value) {
  const std::string normalized = NormalizeImportArchivePath(value);
  if (normalized.empty())
    return {};
  const fs::path path = PathUtils::PathFromUtf8(normalized);
  std::string extension = ToLowerAscii(PathUtils::PathToUtf8(path.extension()));
  if (extension.empty())
    extension = ".gdtf";
  return ToLowerAscii(Trim(PathUtils::PathToUtf8(path.stem())) + extension);
}

// Normalizes fixture names used by canonical Perastage filenames.
std::string NormalizeFixtureName(std::string value) {
  value = ToLowerAscii(Trim(value));
  value.erase(std::remove_if(value.begin(), value.end(),
                             [](unsigned char c) {
                               return std::isspace(c) != 0 || c == '_' ||
                                      c == '-';
                             }),
              value.end());
  return value;
}

// Extracts the fixture segment from a canonical Perastage GDTF filename.
std::string PerastageFixtureName(const fs::path &path) {
  const std::string stem = PathUtils::PathToUtf8(path.stem());
  const size_t first = stem.find('@');
  const size_t second = first == std::string::npos ? std::string::npos
                                                   : stem.find('@', first + 1);
  if (second == std::string::npos ||
      NormalizeFixtureName(stem.substr(second + 1)) != "perastage")
    return {};
  return stem.substr(first + 1, second - first - 1);
}

// Returns the actual directory entry only for a lexically exact filename.
std::optional<fs::path>
FindLexicallyExactRegularFile(const fs::path &candidate) {
  const fs::path parent =
      candidate.has_parent_path() ? candidate.parent_path() : fs::path(".");
  std::error_code ec;
  for (const auto &entry : fs::directory_iterator(parent, ec)) {
    if (ec)
      break;
    std::error_code regularFileError;
    if (entry.is_regular_file(regularFileError) && !regularFileError &&
        entry.path().filename() == candidate.filename())
      return entry.path();
  }
  return std::nullopt;
}

// Resolves a GDTF spec with the existing permissive filename fallbacks.
std::string FindGdtfPath(const fs::path &basePath, const std::string &spec) {
  const std::string normalized = NormalizeImportArchivePath(spec);
  if (normalized.empty())
    return {};
  const fs::path relative = PathUtils::PathFromUtf8(normalized);
  fs::path candidate = PathUtils::ResolveSceneResourcePath(normalized, basePath);
  if (candidate.empty())
    return {};
  std::error_code ec;
  if (ToLowerAscii(PathUtils::PathToUtf8(candidate.extension())) == ".gdtf") {
    const std::optional<fs::path> exact =
        FindLexicallyExactRegularFile(candidate);
    if (exact)
      return PathUtils::PathToUtf8(*exact);
  }
  if (!candidate.has_extension()) {
    fs::path withExtension = candidate;
    withExtension += ".gdtf";
    const std::optional<fs::path> exact =
        FindLexicallyExactRegularFile(withExtension);
    if (exact)
      return PathUtils::PathToUtf8(*exact);
  }
#if defined(_WIN32)
  if (basePath.empty())
    return {};
  const fs::path lookupDir = basePath;
#else
  const fs::path lookupDir = basePath.empty() ? fs::current_path(ec) : basePath;
#endif
  if (ec || !fs::exists(lookupDir, ec) || ec)
    return {};
  if (relative.has_parent_path())
    return {};
  const std::string expectedStem =
      ToLowerAscii(Trim(PathUtils::PathToUtf8(relative.filename().stem())));
  const std::string expectedFixture = NormalizeFixtureName(expectedStem);
  const std::string expectedKey = NormalizeGdtfLookupKey(normalized);
  std::string unique;
  for (const auto &entry : fs::directory_iterator(lookupDir, ec)) {
    if (ec)
      break;
    if (entry.is_symlink(ec) || !entry.is_regular_file(ec) ||
        ToLowerAscii(PathUtils::PathToUtf8(entry.path().extension())) != ".gdtf")
      continue;
    const fs::path entryPath = entry.path();
    const std::string perastageFixtureName =
        PerastageFixtureName(entryPath.filename());
    if (ToLowerAscii(Trim(PathUtils::PathToUtf8(entryPath.stem()))) == expectedStem ||
        NormalizeGdtfLookupKey(PathUtils::PathToUtf8(entryPath.filename())) ==
            expectedKey ||
        (!perastageFixtureName.empty() &&
         NormalizeFixtureName(perastageFixtureName) == expectedFixture)) {
      if (!unique.empty()) return {};
      unique = PathUtils::PathToUtf8(entryPath);
    }
  }
  return unique;
}

// Compares path components with native platform case semantics.
bool SamePathComponent(const fs::path &lhs, const fs::path &rhs) {
#if defined(_WIN32)
  return ToLowerAscii(PathUtils::PathToUtf8(lhs)) == ToLowerAscii(PathUtils::PathToUtf8(rhs));
#else
  return lhs == rhs;
#endif
}

// Reports whether a normalized path stays within a normalized base path.
bool IsWithin(const fs::path &candidate, const fs::path &base) {
  auto candidateIt = candidate.begin();
  for (auto baseIt = base.begin(); baseIt != base.end();
       ++baseIt, ++candidateIt) {
    if (candidateIt == candidate.end() ||
        !SamePathComponent(*candidateIt, *baseIt))
      return false;
  }
  return true;
}

// Produces an absolute normalized path without throwing.
fs::path NormalizedAbsolute(const fs::path &path, std::error_code &ec) {
  fs::path absolute = path;
  if (!absolute.is_absolute()) {
    absolute = fs::absolute(path, ec);
    if (ec)
      return {};
  }
  std::error_code canonicalError;
  const fs::path canonical = fs::weakly_canonical(absolute, canonicalError);
  return canonicalError ? absolute.lexically_normal()
                        : canonical.lexically_normal();
}

} // namespace

// Creates a resolver scoped to one extracted scene workspace.
MvrImportResourceResolver::MvrImportResourceResolver(
    fs::path sceneBasePath, ArchivePathRemapper archivePathRemapper)
    : sceneBasePath_(std::move(sceneBasePath)),
      archivePathRemapper_(std::move(archivePathRemapper)) {}

// Applies package-provided archive entry remapping when available.
std::string
MvrImportResourceResolver::RemapArchivePath(const std::string &path) const {
  return archivePathRemapper_ ? archivePathRemapper_(path) : path;
}

// Resolves an imported scene reference at the native filesystem boundary.
fs::path
MvrImportResourceResolver::ResolveScenePath(const std::string &path) const {
  if (path.empty())
    return sceneBasePath_;
  return PathUtils::ResolveSceneResourcePath(path, sceneBasePath_);
}

// Makes a path scene-relative only when it remains inside the scene workspace.
std::string
MvrImportResourceResolver::MakeSceneRelative(const fs::path &path) const {
  if (path.empty())
    return {};
  if (sceneBasePath_.empty() || !path.is_absolute())
    return PathUtils::PortablePathToUtf8(path);
  std::error_code ec;
  const fs::path base = NormalizedAbsolute(sceneBasePath_, ec);
  if (ec)
    return PathUtils::PortablePathToUtf8(path);
  const fs::path candidate = NormalizedAbsolute(path, ec);
  if (ec || !IsWithin(candidate, base))
    return PathUtils::PortablePathToUtf8(path);
  const fs::path relative = fs::relative(candidate, base, ec);
  return ec || relative.empty() ? PathUtils::PortablePathToUtf8(path)
                                : PathUtils::PortablePathToUtf8(relative);
}

// Normalizes and resolves a fixture GDTF spec for scene storage.
std::string
MvrImportResourceResolver::NormalizeGdtfSpec(const std::string &spec) {
  const std::string normalized = NormalizeImportArchivePath(spec);
  return normalized.empty() ? std::string{}
                            : MakeSceneRelative(PathUtils::PathFromUtf8(
                                  ResolveGdtfPath(normalized)));
}

// Normalizes a support GDTF spec while preserving missing resources.
std::string MvrImportResourceResolver::NormalizeSupportGdtfSpec(
    const std::string &spec) const {
  const std::string normalized = NormalizeImportArchivePath(spec);
  if (normalized.empty())
    return {};
  const std::string resolved = FindGdtfPath(sceneBasePath_, normalized);
  return MakeSceneRelative(
      PathUtils::PathFromUtf8(resolved.empty() ? spec : resolved));
}

// Resolves and caches a GDTF spec for the lifetime of this resolver.
const std::string &
MvrImportResourceResolver::ResolveGdtfPath(const std::string &spec) {
  const std::string normalized = NormalizeImportArchivePath(spec);
  if (normalized.empty())
    return emptyPath_;
  const auto found = resolvedGdtfPaths_.find(normalized);
  if (found != resolvedGdtfPaths_.end())
    return found->second;
  std::string resolved = FindGdtfPath(sceneBasePath_, normalized);
  if (resolved.empty())
    resolved = PathUtils::PathToUtf8(ResolveScenePath(normalized));
  return resolvedGdtfPaths_.emplace(normalized, std::move(resolved))
      .first->second;
}

// Reports whether a resolved GDTF path names a regular file.
bool MvrImportResourceResolver::GdtfFileExists(const std::string &path) const {
  std::error_code ec;
  return !path.empty() &&
         fs::is_regular_file(PathUtils::PathFromUtf8(path), ec) && !ec;
}

// Builds a stable native-filesystem identity key for a resolved GDTF.
std::string
MvrImportResourceResolver::GdtfIdentityKey(const std::string &path) const {
  return path.empty() ? std::string{}
                      : PathUtils::BuildFilesystemIdentityKey(
                            PathUtils::PathFromUtf8(path));
}

// Loads and caches the mode list for a GDTF resource.
const std::vector<std::string> &
MvrImportResourceResolver::GdtfModes(const std::string &path) {
  const std::string key = GdtfIdentityKey(path);
  const auto found = gdtfModes_.find(key);
  if (found != gdtfModes_.end())
    return found->second;
  return gdtfModes_
      .emplace(key, GdtfFileExists(path) ? GetGdtfModes(path)
                                         : std::vector<std::string>{})
      .first->second;
}

// Loads and caches one GDTF mode channel count.
int MvrImportResourceResolver::GdtfModeChannelCount(const std::string &path,
                                                    const std::string &mode) {
  if (path.empty()) return -1;
  auto &counts = gdtfModeChannelCounts_[GdtfIdentityKey(path)];
  const auto found = counts.find(mode);
  if (found != counts.end())
    return found->second;
  return counts.emplace(mode, GdtfFileExists(path) ? GetGdtfModeChannelCount(path, mode) : -1)
      .first->second;
}

// Preserve unresolved names rather than assigning a different mode by position.
std::string MvrImportResourceResolver::SelectMode(
    const std::vector<std::string> &modes, const std::string &requestedMode,
    std::optional<int> channelCountHint,
    const ModeChannelCountLookup &channelCount) {
  if (modes.empty())
    return requestedMode;
  const auto requested = ToLowerAscii(Trim(requestedMode));
  std::string matched;
  for (const auto &mode : modes) {
    if (mode == requestedMode) return mode;
    if (!requested.empty() && ToLowerAscii(Trim(mode)) == requested) {
      if (!matched.empty()) return requestedMode;
      matched = mode;
    }
  }
  if (!matched.empty()) return matched;
  if (channelCountHint && *channelCountHint > 0) {
    for (const auto &mode : modes) {
      if (channelCount(mode) != *channelCountHint) continue;
      if (!matched.empty()) return requestedMode;
      matched = mode;
    }
  }
  return matched.empty() ? requestedMode : matched;
}

// Resolves a requested mode using cached GDTF mode information.
std::string MvrImportResourceResolver::ResolveGdtfMode(
    const std::string &path, const std::string &requestedMode,
    std::optional<int> channelCountHint) {
  return SelectMode(GdtfModes(path), requestedMode, channelCountHint,
                    [&](const std::string &mode) {
                      return GdtfModeChannelCount(path, mode);
                    });
}

// Loads and caches fixture metadata exposed by a GDTF resource.
const ImportGdtfMetadata &
MvrImportResourceResolver::FixtureMetadata(const std::string &path) {
  if (path.empty()) return emptyMetadata_;
  const std::string key = GdtfIdentityKey(path);
  const auto found = fixtureMetadata_.find(key);
  if (found != fixtureMetadata_.end())
    return found->second;
  if (!GdtfFileExists(path))
    return fixtureMetadata_.emplace(key, ImportGdtfMetadata{}).first->second;
  ImportGdtfMetadata metadata;
  const auto archive = gdtf::ReadGdtfArchive(path);
  const auto description = gdtf::ReadGdtfDescription(archive.descriptionXml);
  metadata.fixtureName = Trim(description.fixtureTypeName);
  metadata.manufacturer = Trim(description.manufacturer);
  const std::string rawId = Trim(description.fixtureTypeId);
  metadata.fixtureTypeId = CanonicalizeUuid(rawId);
  if (metadata.fixtureTypeId.empty())
    metadata.fixtureTypeId = rawId;
  metadata.hasProperties = archive.Success() && description.Success();
  metadata.modeNames = description.dmxModeNames;
  metadata.provisional = recovery::Recognize(archive.descriptionXml);
  metadata.weightKg = description.weightKg;
  metadata.powerW = description.powerConsumptionW;
  metadata.powerPresent = description.powerConsumptionWPresent;
  return fixtureMetadata_.emplace(key, std::move(metadata)).first->second;
}

// Loads and caches either the successful or failed truss definition result.
bool MvrImportResourceResolver::LoadTrussDefinition(const std::string &path,
                                                    Truss &out) {
  if (path.empty())
    return false;
  const std::string key = GdtfIdentityKey(path);
  auto found = trussDefinitions_.find(key);
  if (found == trussDefinitions_.end()) {
    Truss loaded;
    found = trussDefinitions_
                .emplace(key, ::LoadTrussDefinition(path, loaded)
                                  ? std::optional<Truss>(std::move(loaded))
                                  : std::nullopt)
                .first;
  }
  if (!found->second)
    return false;
  out = *found->second;
  return true;
}

// Loads and caches a dictionary entry for a fixture type.
const std::optional<GdtfDictionary::Entry> &
MvrImportResourceResolver::DictionaryEntry(const std::string &typeName) {
  static const std::optional<GdtfDictionary::Entry> empty;
  if (typeName.empty())
    return empty;
  const auto found = dictionaryEntries_.find(typeName);
  if (found != dictionaryEntries_.end())
    return found->second;
  return dictionaryEntries_.emplace(typeName, GdtfDictionary::Get(typeName))
      .first->second;
}

// Normalizes and resolves a scene geometry resource filename.
std::string MvrImportResourceResolver::NormalizeGeometryFile(
    const std::string &fileName) const {
  const std::string trimmed = Trim(fileName);
  if (trimmed.empty())
    return {};
  std::string normalized =
      PathUtils::PathToUtf8(PathUtils::PathFromUtf8(trimmed));
  std::string primitive;
  if (ResolvePrimitiveTokenFromModelRef(normalized, primitive))
    return primitive;
  normalized = RemapArchivePath(normalized);
  if (ResolvePrimitiveTokenFromModelRef(normalized, primitive))
    return primitive;
  fs::path resolved = ResolveScenePath(normalized);
  if (!PathUtils::PathFromUtf8(normalized).has_extension()) {
    const std::array<std::string, 3> extensions = {".gltf", ".glb", ".3ds"};
    for (const std::string &extension : extensions) {
      fs::path candidate = resolved;
      candidate += extension;
      std::error_code ec;
      if (fs::exists(candidate, ec) && !ec) {
        resolved = std::move(candidate);
        break;
      }
    }
    if (!resolved.has_extension())
      resolved += ".3ds";
  }
  return MakeSceneRelative(resolved);
}

} // namespace mvr
