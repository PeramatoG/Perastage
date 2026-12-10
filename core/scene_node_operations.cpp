#include "scene_node_operations.h"
#include "fixture_support_conversion.h"
#include "fixture_identifier_values.h"

#include <algorithm>
#include <set>

namespace scene_node_operations {
namespace {

// Removes every matching typed child reference from all groups.
void RemoveChildReferences(MvrScene &scene, MvrNodeType type,
                           const std::string &uuid) {
  for (auto &[groupUuid, group] : scene.groupObjects) {
    std::erase_if(group.children, [&](const GroupObjectChildRef &child) {
      return child.type == type && child.uuid == uuid;
    });
  }
}

// Returns whether a typed scene node currently exists.
bool NodeExists(const MvrScene &scene, MvrNodeType type,
                const std::string &uuid) {
  switch (type) {
  case MvrNodeType::Fixture: return scene.fixtures.contains(uuid);
  case MvrNodeType::Truss: return scene.trusses.contains(uuid);
  case MvrNodeType::Support: return scene.supports.contains(uuid);
  case MvrNodeType::SceneObject: return scene.sceneObjects.contains(uuid);
  case MvrNodeType::GroupObject: return scene.groupObjects.contains(uuid);
  }
  return false;
}

// Removes a node map entry after its hierarchy references have been cleared.
bool EraseNode(MvrScene &scene, MvrNodeType type, const std::string &uuid) {
  RemoveChildReferences(scene, type, uuid);
  switch (type) {
  case MvrNodeType::Fixture:
    for (auto &[supportUuid, support] : scene.supports) {
      if (support.motorFixtureUuid == uuid)
        support.motorFixtureUuid.clear();
    }
    return scene.fixtures.erase(uuid) != 0;
  case MvrNodeType::Truss: return scene.trusses.erase(uuid) != 0;
  case MvrNodeType::Support: return scene.supports.erase(uuid) != 0;
  case MvrNodeType::SceneObject: return scene.sceneObjects.erase(uuid) != 0;
  case MvrNodeType::GroupObject: return scene.groupObjects.erase(uuid) != 0;
  }
  return false;
}

// Recursively collects a GroupObject subtree in child-first order.
void CollectGroupSubtree(const MvrScene &scene, const std::string &groupUuid,
                         std::vector<scene_grouping::SceneTransformTarget> &out,
                         std::set<std::string> &visited) {
  if (!visited.insert(groupUuid).second)
    return;
  const auto groupIt = scene.groupObjects.find(groupUuid);
  if (groupIt == scene.groupObjects.end())
    return;
  for (const auto &child : groupIt->second.children) {
    if (child.type == MvrNodeType::GroupObject)
      CollectGroupSubtree(scene, child.uuid, out, visited);
    else
      out.push_back({child.type, child.uuid});
  }
  out.push_back({MvrNodeType::GroupObject, groupUuid});
}

std::vector<scene_grouping::SceneTransformTarget> ExpandRemoval(
    const MvrScene &scene, std::span<const scene_grouping::SceneTransformTarget> targets) {
  std::vector<scene_grouping::SceneTransformTarget> expanded;
  std::set<std::pair<MvrNodeType, std::string>> requested;
  std::set<std::string> visitedGroups;
  for (const auto &target : targets) {
    if (!requested.insert({target.type, target.uuid}).second)
      continue;
    if (target.type == MvrNodeType::GroupObject)
      CollectGroupSubtree(scene, target.uuid, expanded, visitedGroups);
    else
      expanded.push_back(target);
  }
  return expanded;
}

// Returns the direct parent GroupObject UUID for a typed node.
std::string ParentGroupUuid(const MvrScene &scene, MvrNodeType type,
                            const std::string &uuid) {
  switch (type) {
  case MvrNodeType::Fixture: return scene.fixtures.at(uuid).parentGroupUuid;
  case MvrNodeType::Truss: return scene.trusses.at(uuid).parentGroupUuid;
  case MvrNodeType::Support: return scene.supports.at(uuid).parentGroupUuid;
  case MvrNodeType::SceneObject:
    return scene.sceneObjects.at(uuid).parentGroupUuid;
  case MvrNodeType::GroupObject:
    return scene.groupObjects.at(uuid).parentGroupUuid;
  }
  return {};
}

// Prunes only affected empty groups and newly empty ancestors.
void PruneAffectedEmptyGroups(MvrScene &scene,
                              std::set<std::string> affectedGroups,
                              RemovalResult &result) {
  while (!affectedGroups.empty()) {
    const std::string uuid = *affectedGroups.begin();
    affectedGroups.erase(affectedGroups.begin());
    const auto groupIt = scene.groupObjects.find(uuid);
    if (groupIt == scene.groupObjects.end() || !groupIt->second.children.empty())
      continue;
    const auto ownsRetainedChild = [&](const auto &source) {
      return source && std::ranges::any_of(source->nodes, [&](const auto &node) {
        return !node.modeled && node.valid &&
            (node.parentUuid == uuid || node.projectedParentUuid == uuid);
      });
    };
    if (std::ranges::any_of(scene.sourceStructures, ownsRetainedChild)) continue;
    const std::string parentUuid = groupIt->second.parentGroupUuid;
    RemoveChildReferences(scene, MvrNodeType::GroupObject, uuid);
    scene.groupObjects.erase(groupIt);
    result.removedEmptyGroups.push_back(uuid);
    result.changed = true;
    if (!parentUuid.empty())
      affectedGroups.insert(parentUuid);
  }
}

} // namespace

// Applies an exact world transform while preserving hierarchy-local metadata.
bool ApplyExactWorldTransform(MvrScene &scene, MvrNodeType type,
                              const std::string &uuid,
                              const Matrix &worldTransform) {
  if (!NodeExists(scene, type, uuid))
    return false;
  scene_grouping::SetTargetWorldTransform(scene, {type, uuid}, worldTransform);
  return true;
}

// Converts one Fixture to a Support atomically while preserving its identity.
ConversionResult ConvertFixtureToSupport(MvrScene &scene,
                                         const std::string &fixtureUuid) {
  const auto fixtureIt = scene.fixtures.find(fixtureUuid);
  if (fixtureIt == scene.fixtures.end())
    return {.error = "fixture not found"};
  if (scene.supports.contains(fixtureUuid))
    return {.error = "support UUID already exists"};

  const Fixture &fixture = fixtureIt->second;
  if (auto conflict = InspectFixtureToSupport(scene, fixture); !conflict.error.empty())
    return conflict;
  Support support;
  support.uuid = fixture.uuid;
  support.name = fixture.instanceName;
  support.classing = fixture.classing;
  support.identifierSource = fixture.identifierSource;
  const auto identity = fixture_identity::Resolve(fixture);
  support.fixtureIdText = identity.text;
  support.fixtureIdNumeric = identity.numeric;
  support.unitNumber = fixture.unitNumber;
  if (fixture.customId != 0 || (fixture.identifierSource && fixture.identifierSource->customIdPresent))
    support.customId = fixture.customId;
  if (fixture.customIdType != 0 || (fixture.identifierSource && fixture.identifierSource->customIdTypePresent))
    support.customIdType = fixture.customIdType;
  support.matrixSource = fixture.matrixSource;
  support.dmxAddresses = ConversionAddresses(fixture).addresses;
  support.gdtfSpec = fixture.gdtfSpec.empty() ? fixture.originalMvrGdtfSpec : fixture.gdtfSpec;
  support.gdtfMode = fixture.gdtfMode;
  support.function = fixture.function.empty() ? "Hoist" : fixture.function;
  support.position = fixture.position;
  support.positionName = fixture.positionName;
  support.layer = fixture.layer;
  support.layerUuid = fixture.layerUuid;
  support.loadKg = fixture.weightKg;
  support.motorName =
      fixture.instanceName.empty() ? fixture.typeName : fixture.instanceName;
  support.motorModel = fixture.gdtfMode;
  support.motorFixtureUuid.clear();
  support.hoistDataSource = "Manual";
  support.hoistFunction = NormalizeHoistFunction(support.function);
  support.transform = fixture.transform;
  support.localTransform = fixture.localTransform;
  support.hasLocalTransform = fixture.hasLocalTransform;
  support.parentGroupUuid = fixture.parentGroupUuid;

  std::vector<std::string> clearedReferences;
  for (auto &[supportUuid, existingSupport] : scene.supports) {
    if (existingSupport.motorFixtureUuid == fixtureUuid) {
      existingSupport.motorFixtureUuid.clear();
      clearedReferences.push_back(supportUuid);
    }
  }
  std::sort(clearedReferences.begin(), clearedReferences.end());

  for (auto &[groupUuid, group] : scene.groupObjects) {
    for (auto &child : group.children) {
      if (child.type == MvrNodeType::Fixture && child.uuid == fixtureUuid)
        child.type = MvrNodeType::Support;
    }
  }
  scene.supports.emplace(fixtureUuid, std::move(support));
  ConversionResult result{.changed = true, .uuid = fixtureUuid,
      .clearedMotorFixtureReferences = std::move(clearedReferences)};
  scene.fixtures.erase(fixtureIt);
  return result;
}

std::vector<std::string> SurvivingFocusDependents(
    const MvrScene &scene, std::span<const scene_grouping::SceneTransformTarget> targets) {
  std::set<std::string> points, fixtures;
  for (const auto &target : ExpandRemoval(scene, targets)) {
    if (target.type == MvrNodeType::SceneObject) {
      const auto point = scene.sceneObjects.find(target.uuid);
      if (point != scene.sceneObjects.end() && point->second.kind == SceneObjectKind::FocusPoint)
        points.insert(target.uuid);
    } else if (target.type == MvrNodeType::Fixture) {
      fixtures.insert(target.uuid);
    }
  }
  std::vector<std::string> dependents;
  if (!points.empty())
    for (const auto &[id, fixture] : scene.fixtures)
      if (points.contains(fixture.focus) && !fixtures.contains(id)) dependents.push_back(id);
  return dependents;
}

std::vector<scene_grouping::SceneTransformTarget> RemovalAffectedTargets(
    const MvrScene &scene, std::span<const scene_grouping::SceneTransformTarget> targets) {
  auto affected = ExpandRemoval(scene, targets);
  std::set<std::pair<MvrNodeType, std::string>> removed;
  for (const auto &target : affected)
    removed.emplace(target.type, target.uuid);
  for (const auto &[uuid, group] : scene.groupObjects) {
    if (std::ranges::any_of(group.children, [&](const auto &child) {
          return removed.contains({child.type, child.uuid});
        }))
      affected.push_back({MvrNodeType::GroupObject, uuid});
  }
  for (const auto &[uuid, support] : scene.supports) {
    if (removed.contains({MvrNodeType::Fixture, support.motorFixtureUuid}))
      affected.push_back({MvrNodeType::Support, uuid});
  }
  for (const auto &id : SurvivingFocusDependents(scene, targets))
    affected.push_back({MvrNodeType::Fixture, id});
  return affected;
}

// Removes typed nodes and recursively prunes empty ancestor groups.
RemovalResult RemoveNodes(
    MvrScene &scene,
    const std::vector<scene_grouping::SceneTransformTarget> &targets, bool clearConfirmedFocusLinks) {
  RemovalResult result;
  const auto dependents = SurvivingFocusDependents(scene, targets);
  if (!clearConfirmedFocusLinks && !dependents.empty()) {
    result.diagnostics.push_back("focus points have surviving fixture references");
    return result;
  }
  for (const auto &id : dependents) scene.fixtures.at(id).focus.clear();
  const auto expanded = ExpandRemoval(scene, targets);
  std::set<std::pair<MvrNodeType, std::string>> removed;
  std::set<std::string> affectedGroups;
  for (const auto &target : expanded) {
    if (!removed.insert({target.type, target.uuid}).second)
      continue;
    if (NodeExists(scene, target.type, target.uuid)) {
      const std::string parentUuid =
          ParentGroupUuid(scene, target.type, target.uuid);
      if (!parentUuid.empty())
        affectedGroups.insert(parentUuid);
    }
    if (EraseNode(scene, target.type, target.uuid)) {
      result.changed = true;
      result.removedNodes.push_back(target);
    } else {
      result.diagnostics.push_back("node not found: " + target.uuid);
    }
  }
  PruneAffectedEmptyGroups(scene, std::move(affectedGroups), result);
  return result;
}

} // namespace scene_node_operations
