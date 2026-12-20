/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "scene_grouping.h"
#include <algorithm>
#include <set>

namespace dmx_patch {
// Expand explicit groups at their chronological position. Missing chronology
// falls back to stable UUID order, independently of table sorting.
inline std::vector<std::string> OrderedFixtures(const MvrScene &scene,
    const scene_grouping::ObjectSelection &selection,
    const std::vector<scene_grouping::SceneTransformTarget> &chronology) {
  std::set<std::string> fixtures(selection.fixtures.begin(), selection.fixtures.end());
  std::set<std::string> groups(selection.groupObjects.begin(), selection.groupObjects.end());
  std::vector<std::string> result;
  std::set<std::string> seen;
  const auto add = [&](const std::string &id) {
    if (scene.fixtures.contains(id) && seen.insert(id).second) result.push_back(id);
  };
  const auto expand = [&](const std::string &id) {
    scene_grouping::ObjectSelection group;
    group.groupObjects.push_back(id);
    for (const auto &child : scene_grouping::ExpandSelectionForGroupHighlights(scene, group))
      add(child);
  };
  for (const auto &entry : chronology) {
    if (entry.type == MvrNodeType::Fixture && fixtures.erase(entry.uuid)) add(entry.uuid);
    if (entry.type == MvrNodeType::GroupObject && groups.erase(entry.uuid)) expand(entry.uuid);
  }
  for (const auto &id : fixtures) add(id);
  for (const auto &id : groups) expand(id);
  return result;
}
} // namespace dmx_patch
