/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "gdtf_resolution_resources.h"
#include <unordered_set>
#include "gdtf_archive_reader.h"
#include "gdtf_description_reader.h"
#include "gdtf/gdtf_mode_channel_browser.h"
#include "uuidutils.h"
#include "filesystem_path_utils.h"
#include <algorithm>
#include <array>
#include <fstream>

namespace gdtf_resolution {
Profile ReadProfile(const std::filesystem::path &path, const std::function<bool()> &canceled) {
  Profile result;
  const auto archive = gdtf::ReadGdtfArchive(path, canceled);
  for (const auto &diagnostic : archive.diagnostics)
    result.diagnostics.push_back(diagnostic.message);
  if ((canceled && canceled()) || !archive.Success())
    return result;
  std::vector<std::string> paths;
  for (const auto &entry : archive.entries)
    paths.push_back(entry.path);
  const auto description = gdtf::ReadGdtfDescription(archive.descriptionXml, paths);
  for (const auto &diagnostic : description.diagnostics)
    result.diagnostics.push_back(diagnostic.message);
  if ((canceled && canceled()) || !description.Success())
    return result;
  result.manufacturer = description.manufacturer;
  result.model = description.fixtureTypeName;
  result.shortName = description.shortName;
  result.fixtureTypeId = description.fixtureTypeId;
  const auto modes = gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml);
  if (canceled && canceled()) return {};
  for (const auto &diagnostic : modes.diagnostics) {
    result.diagnostics.push_back(diagnostic.message);
    if (diagnostic.severity == gdtf::GdtfDiagnosticSeverity::Error)
      return result;
  }
  for (const auto &mode : modes.modes)
    if (!mode.name.empty())
      result.modes.push_back({mode.name, mode.calculatedFootprint,
          std::any_of(mode.footprintsByBreak.begin(), mode.footprintsByBreak.end(),
                      [](const auto &item) { return item.first != 1; }) ||
          std::any_of(mode.channels.begin(), mode.channels.end(), [](const auto &channel) {
            return !channel.virtualChannel && (channel.offsets.empty() ||
                   channel.effectiveDmxBreak.value_or(1) != 1 || channel.rawDmxBreak == "Overwrite");
          })});
  std::unordered_set<std::string> names;
  for (const auto &mode : result.modes) {
    if (canceled && canceled()) return {};
    if (!names.insert(mode.name).second) {
      result.diagnostics.push_back("Duplicate DMX mode names cannot identify a unique mode.");
      return result;
    }
  }
  result.usable = !result.model.empty() && !result.modes.empty();
  if (!result.usable)
    result.diagnostics.push_back("Profile requires a fixture identity and a usable DMX mode.");
  return result;
}

bool ProfileIdentityCompatible(
    const Profile &profile,
    const mvr::gdtf_catalog_matcher::GdtfDownloadRequest &request) {
  using namespace mvr::gdtf_catalog_matcher;
  if (!profile.usable || request.internalComponent ||
      (request.genericColour && NormalizeForGdtfMatch(profile.manufacturer) != "generic"))
    return false;
  if (!IsUnknownManufacturer(request.manufacturer) &&
      NormalizeForGdtfMatch(request.manufacturer) != NormalizeForGdtfMatch(profile.manufacturer))
    return false;
  const auto actual = BuildCanonicalFixtureModel(profile.model, profile.manufacturer);
  bool identityCompatible = false;
  const auto &names = request.authoritativeIdentityIsPlaceholder
      ? request.secondaryAliases : request.authoritativeFixtureNames;
  for (const auto &name : names) {
    const auto expected = BuildCanonicalFixtureModel(name,
        IsUnknownManufacturer(request.manufacturer) ? profile.manufacturer : request.manufacturer);
    identityCompatible |= !actual.canonicalText.empty() &&
        actual.canonicalText == expected.canonicalText;
  }
  return identityCompatible;
}

bool SameProfileBytes(const std::filesystem::path &left, const std::filesystem::path &right, const std::function<bool()> &canceled) {
  std::error_code error;
  const auto size = std::filesystem::file_size(left, error);
  if (error)
    return false;
  const auto otherSize = std::filesystem::file_size(right, error);
  if (error || size != otherSize)
    return false;
  std::ifstream first(left, std::ios::binary), second(right, std::ios::binary);
  if (!first || !second)
    return false;
  std::array<char, 65536> a{}, b{};
  while (first && second) {
    if (canceled && canceled()) return false;
    first.read(a.data(), a.size());
    second.read(b.data(), b.size());
    if (first.gcount() != second.gcount() ||
        !std::equal(a.begin(), a.begin() + first.gcount(), b.begin()))
      return false;
  }
  return first.eof() && second.eof() && !first.bad() && !second.bad();
}

bool AutomaticProfileCompatible(
    const Profile &profile,
    const mvr::gdtf_catalog_matcher::GdtfDownloadRequest &request,
    const std::string &mode) {
  if (!HasMode(profile, mode) || !ProfileIdentityCompatible(profile, request))
    return false;
  const auto selected = std::find_if(profile.modes.begin(), profile.modes.end(),
      [&](const auto &item) { return item.name == mode; });
  if (selected->unsupportedBreaks || request.patchCapacity < 0)
    return false;
  return request.requestedFootprint <= 0 ||
      selected->footprint == request.requestedFootprint;
}

bool HasMode(const Profile &profile, const std::string &mode) {
  return profile.usable && std::any_of(profile.modes.begin(), profile.modes.end(),
      [&](const auto &item) { return item.name == mode; });
}

std::filesystem::path CopyIntoScene(const std::filesystem::path &source,
                                   const std::filesystem::path &sceneRoot,
                                   std::string &diagnostic) {
  std::error_code error;
  if (sceneRoot.empty() || !std::filesystem::is_directory(sceneRoot, error)) {
    diagnostic = error ? error.message() : "An existing scene resource workspace is required.";
    return {};
  }
  const auto directory = PathUtils::ResolveSceneResourcePath("resolved-gdtf", sceneRoot);
  if (directory.empty()) {
    diagnostic = "The selected resource directory escapes the scene workspace.";
    return {};
  }
  std::filesystem::create_directories(directory, error);
  if (error) {
    diagnostic = error.message();
    return {};
  }
  const auto destination = directory / (GenerateUuid() + ".gdtf");
  if (!std::filesystem::copy_file(source, destination,
                                 std::filesystem::copy_options::none, error)) {
    diagnostic = error.message();
    std::error_code cleanupError;
    std::filesystem::remove(destination, cleanupError);
    return {};
  }
  return destination;
}
} // namespace gdtf_resolution
