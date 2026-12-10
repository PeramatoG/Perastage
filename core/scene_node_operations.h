#pragma once

#include "scene_grouping.h"

#include <span>
#include <string>
#include <vector>

namespace scene_node_operations {

struct RemovalResult {
  bool changed = false;
  std::vector<scene_grouping::SceneTransformTarget> removedNodes;
  std::vector<std::string> removedEmptyGroups;
  std::vector<std::string> diagnostics;
};

struct ConversionResult {
  bool changed = false;
  std::string uuid;
  std::vector<std::string> clearedMotorFixtureReferences;
  std::string error;
  std::string conflictField; // Stable source field identifying a refused conversion.
};

// Applies an exact world transform while preserving hierarchy-local metadata.
bool ApplyExactWorldTransform(MvrScene &scene, MvrNodeType type,
                              const std::string &uuid,
                              const Matrix &worldTransform);

// Converts one Fixture to a Support atomically while preserving its identity.
ConversionResult ConvertFixtureToSupport(MvrScene &scene,
                                         const std::string &fixtureUuid);

// Includes removed nodes, owner groups, and supports losing fixture references.
std::vector<scene_grouping::SceneTransformTarget> RemovalAffectedTargets(
    const MvrScene &scene,
    std::span<const scene_grouping::SceneTransformTarget> targets);

std::vector<std::string> SurvivingFocusDependents(
    const MvrScene &scene, std::span<const scene_grouping::SceneTransformTarget> targets);

// Removes typed nodes and recursively prunes empty ancestor groups.
RemovalResult RemoveNodes(
    MvrScene &scene,
    const std::vector<scene_grouping::SceneTransformTarget> &targets,
    bool clearConfirmedFocusLinks = false);

} // namespace scene_node_operations
