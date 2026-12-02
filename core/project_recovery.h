/* This file is part of Perastage. */
#pragma once

#include "mvrscene.h"
#include "project_archive_resource.h"

#include <map>
#include <string_view>

namespace project_recovery {

inline constexpr std::string_view kConfigEntry = "recovery/preferences.json";
inline constexpr std::string_view kSceneEntry = "recovery/scene.cbor";
inline constexpr std::string_view kAssetRoot = "recovery/assets/";

struct Snapshot {
  std::string intendedPath;
  std::size_t revision = 0;
  std::string saveFailure;
  MvrScene scene;
  std::map<std::string, std::string> assetBindings;
  std::vector<std::string> assetFindings;
};

std::vector<std::uint8_t> Encode(const Snapshot &snapshot);
bool Decode(const std::vector<std::uint8_t> &bytes, Snapshot &snapshot,
            std::string &error);

// Collects project-owned files and readable external dependencies. Missing files
// leave their original references in the snapshot.
void CollectAssets(Snapshot &snapshot, std::vector<ProjectArchiveResource> &out);
void RebindAssets(Snapshot &snapshot, const std::string &extractedRoot);

} // namespace project_recovery
