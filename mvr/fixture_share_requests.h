/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "filesystem_path_utils.h"
#include "fixture_patch_service.h"
#include "gdtf_import_matching.h"
#include "gdtf_patch_evidence.h"
#include "mvr_scene_node_reader.h"
#include "mvrscene.h"
#include <map>
#include <tuple>

namespace mvr {
struct FixtureShareRequests {
  std::vector<SceneReadGdtfConflict> rows;
  std::unordered_map<std::string, std::string> rowByUuid;
};

// Use the queue's display key only for routing. Never match against its
// disambiguating suffix or assign one imported mode to a different group.
inline FixtureShareRequests BuildFixtureShareRequests(
    const MvrScene &scene, const std::vector<std::string> &ids) {
  FixtureShareRequests batch;
  using Key = std::tuple<std::string, std::string, std::string, std::string>;
  std::map<Key, size_t> groups;
  std::unordered_set<std::string> used;
  const auto base = PathUtils::PathFromUtf8(scene.basePath);
  for (const auto &uuid : ids) {
    const auto &fixture = scene.fixtures.at(uuid);
    const auto alias = gdtf_import_matching::ExtractFixtureNameFromGdtfSpec(
        fixture.originalMvrGdtfSpec.empty() ? fixture.ModelFileName() : fixture.originalMvrGdtfSpec);
    auto [group, inserted] = groups.emplace(
        Key{fixture.typeName, fixture.gdtfSpec, fixture.gdtfMode, alias}, batch.rows.size());
    if (inserted) {
      auto &row = batch.rows.emplace_back();
      row.requestedFixtureName = alias;
      row.fixtureName = fixture.typeName.empty() ? alias : fixture.typeName;
      row.modeName = fixture.gdtfMode;
      row.manufacturer = gdtf_import_matching::BuildDownloadRequest(
          {}, alias, fixture.gdtfMode, {}, 0).manufacturer;
      row.mvrPath = PathUtils::PathToUtf8(PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec, base));
      const auto label = (row.fixtureName.empty() ? uuid : row.fixtureName) +
          (row.modeName.empty() ? "" : " / " + row.modeName);
      row.type = label;
      for (int n = 2; !used.insert(row.type).second; ++n)
        row.type = label + " (" + std::to_string(n) + ")";
    }
    batch.rowByUuid.emplace(uuid, batch.rows[group->second].type);
  }
  std::vector<gdtf_patch_evidence::Entry> patch;
  for (const auto &[uuid, fixture] : scene.fixtures) {
    const auto found = batch.rowByUuid.find(uuid);
    const auto type = found == batch.rowByUuid.end() ? std::string{} : found->second;
    const auto &addresses = fixture.dmxAddresses;
    if (!addresses || addresses->entries.empty())
      patch.push_back({type, fixture.gdtfMode, fixture.address});
    else for (const auto &entry : addresses->entries)
      patch.push_back({type, fixture.gdtfMode, perastage::patch::DmxPrimaryProjection(entry.value),
          addresses->entries.size() != 1 ||
          perastage::patch::DmxInteger(entry.breakId.value_or("0"), true) != "0"});
  }
  auto hints = gdtf_patch_evidence::RepeatedSpacing(patch);
  for (auto &row : batch.rows)
    row.patchSpacingHint = hints[row.type];
  return batch;
}
} // namespace mvr
