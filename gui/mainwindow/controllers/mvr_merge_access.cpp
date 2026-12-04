// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mvr_merge_access.h"

#include "mvr_merge_applier.h"
#include "mvrscenemerger.h"
#include "mvr_source_structure_service.h"
#include "organization/position_identity.h"

namespace mvr {
namespace {
namespace access = perastage::scene_access;
using perastage::scene_identity::ObjectKind;
using access::ObjectReference;
using access::OrganizationKind;
using access::OrganizationReference;

std::optional<access::Rejection> CheckPlan(
    const MvrScene &current, const MvrScene &incoming, const MvrScene &projected,
    const MvrMergeAnalysis &analysis, const access::Flags &flags,
    const access::Index &before) {
  const access::Index after(projected, flags);
  const perastage::organization::PositionIndex oldPositions(current);
  const perastage::organization::PositionIndex newPositions(projected);
  const auto validate = [](const access::Index &index, const ObjectReference &target) {
    return index.Validate(std::span(&target, 1), target.kind == ObjectKind::Group, false);
  };
  const auto checkObjects = [&](const auto &existing, const auto &imported,
                                const auto &result, ObjectKind kind) -> std::optional<access::Rejection> {
    for (const auto &[id, node] : imported) {
      if (ShouldSkipImportedUuid(id, analysis))
        continue;
      const auto resolved = RemapImportedUuidReference(id, analysis);
      const ObjectReference reference{kind, resolved};
      if (existing.contains(resolved))
        if (auto denied = validate(before, reference))
          return denied;
      if (auto denied = after.Validate(std::span(&reference, 1),
                                       kind == ObjectKind::Group && existing.contains(resolved), false))
        return denied;
    }
    for (const auto &[id, node] : existing) {
      const auto &updated = result.at(id);
      bool changed = node.layerUuid != updated.layerUuid || node.parentGroupUuid != updated.parentGroupUuid || node.classing != updated.classing;
      if constexpr (requires { node.positionName; })
        changed |= oldPositions.For(node) != newPositions.For(updated);
      if (changed) {
        if (auto denied = validate(before, {kind, id}))
          return denied;
        if (auto denied = validate(after, {kind, id}))
          return denied;
      }
    }
    return {};
  };
  for (const auto &scope : flags.locked) {
    if (scope.kind == OrganizationKind::Layer) {
      for (const auto &[uuid, layer] : incoming.layers) {
        const auto mapped = analysis.layerUuidMap.find(uuid);
        if (!analysis.skippedIncomingLayerUuids.contains(uuid) &&
            (mapped == analysis.layerUuidMap.end() ? uuid : mapped->second) == scope.uuid)
          return access::Rejection{access::Denial::Locked, {}, scope};
      }
    } else if (scope.kind == OrganizationKind::Position && incoming.positions.contains(scope.uuid) &&
               !ShouldSkipImportedUuid(scope.uuid, analysis) &&
               RemapImportedUuidReference(scope.uuid, analysis) == scope.uuid) {
      return access::Rejection{access::Denial::Locked, {}, scope};
    }
  }
  for (const auto &structure : projected.sourceStructures) {
    if (!structure)
      continue;
    for (const auto &node : structure->nodes) {
      const auto &parent = node.projectedParentUuid.empty() ? node.parentUuid : node.projectedParentUuid;
      if (!node.modeled && current.groupObjects.contains(parent) && !FindSourceNode(current, node.uuid))
        return access::Rejection{access::Denial::RetainedDescendant, ObjectReference{ObjectKind::Group, parent}, {}};
    }
  }
  if (auto denied = checkObjects(current.fixtures, incoming.fixtures, projected.fixtures, ObjectKind::Fixture))
    return denied;
  if (auto denied = checkObjects(current.trusses, incoming.trusses, projected.trusses, ObjectKind::Truss))
    return denied;
  if (auto denied = checkObjects(current.supports, incoming.supports, projected.supports, ObjectKind::Support))
    return denied;
  if (auto denied = checkObjects(current.sceneObjects, incoming.sceneObjects, projected.sceneObjects, ObjectKind::SceneObject))
    return denied;
  return checkObjects(current.groupObjects, incoming.groupObjects, projected.groupObjects, ObjectKind::Group);
}
} // namespace

ProjectMergeResult ApplyProjectMerge(MvrScene &target, const MvrScene &incoming,
                                     const MvrMergeAnalysis &analysis,
                                     const access::Flags &flags,
                                     const access::Index &accessIndex) {
  auto projected = target;
  auto preview = ProjectImportedSceneMerge(projected, incoming, analysis);
  if (preview.fixtureTypeConflictsBlocked)
    return {std::move(preview), {}};
  if (auto denied = CheckPlan(target, incoming, projected, analysis, flags, accessIndex))
    return {{}, std::move(denied)};
  return {ApplyImportedSceneMergeAtomically(target, incoming, analysis), {}};
}
} // namespace mvr
