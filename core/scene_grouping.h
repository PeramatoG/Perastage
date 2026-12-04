/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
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
#pragma once

#include "interactive_transform_policy.h"
#include "mvrscene.h"
#include "transform_space.h"

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace scene_grouping {

struct ObjectSelection {
  std::vector<std::string> fixtures;
  std::vector<std::string> trusses;
  std::vector<std::string> supports;
  std::vector<std::string> sceneObjects;
  std::vector<std::string> groupObjects;
};

struct SceneTransformTarget {
  MvrNodeType type = MvrNodeType::Fixture;
  std::string uuid;
};

struct OperationResult {
  bool changed = false;
  std::string groupUuid;
  std::vector<std::string> affectedFixtures;
  std::vector<std::string> affectedTrusses;
  std::vector<std::string> affectedSupports;
  std::vector<std::string> affectedSceneObjects;
};

struct SelectionFeedback {
  std::vector<std::string> selectedUuids;
  std::vector<SceneTransformTarget> effectiveTargets;
  std::vector<std::string> highlightedUuids;
};

// Synchronizes GroupObject children to the layer owned by their parent group.
using GroupLayerRepair = std::function<void(const GroupObjectChildRef &child,
                                           const std::string &previousLayer,
                                           const std::string &owningLayer)>;
std::size_t SynchronizeGroupObjectLayerOwnership(
    MvrScene &scene, const GroupLayerRepair &onRepair = {});

// Creates one MVR-compatible GroupObject from the selected scene entities.
OperationResult GroupSelection(MvrScene &scene,
                               const ObjectSelection &selection);

// Adds selected scene entities to an existing MVR-compatible GroupObject.
OperationResult AddSelectionToGroup(MvrScene &scene,
                                    const ObjectSelection &selection,
                                    const std::string &groupUuid);

// Removes selected scene entities from their direct parent groups without
// deleting or flattening those groups.
OperationResult RemoveSelectionFromGroup(MvrScene &scene,
                                         const ObjectSelection &selection);

bool DetachChildFromGroup(MvrScene &scene, const SceneTransformTarget &target);

// Removes selected scene entities from their direct parent groups.
OperationResult UngroupSelection(MvrScene &scene,
                                 const ObjectSelection &selection);

// Removes the exact group, promoting its children to its parent.
OperationResult UngroupExact(MvrScene &scene, const std::string &groupUuid);

// Builds structural group roots for grouping, ungrouping, and highlighting.
std::vector<SceneTransformTarget>
BuildTransformTargets(const MvrScene &scene, const ObjectSelection &selection);

// Builds exact node targets without promoting grouped children.
std::vector<SceneTransformTarget>
BuildExactTransformTargets(const MvrScene &scene,
                           const ObjectSelection &selection);

// Builds interactive targets using an explicit leaf-promotion policy.
std::vector<SceneTransformTarget>
BuildInteractiveTransformTargets(const MvrScene &scene,
                                 const ObjectSelection &selection,
                                 const InteractiveTransformPolicy &policy = {});

// Builds selection-preserving feedback for interactive transform scope.
SelectionFeedback BuildInteractiveSelectionFeedback(
    const MvrScene &scene, const ObjectSelection &selection,
    const InteractiveTransformPolicy &policy = {});

// Returns the current world transform for one transform target.
Matrix GetTargetWorldTransform(const MvrScene &scene,
                               const SceneTransformTarget &target);

// Applies a world transform to a target and recursively synchronizes group
// children.
void SetTargetWorldTransform(MvrScene &scene,
                             const SceneTransformTarget &target,
                             const Matrix &worldTransform);

// Translates effective selection targets by a millimeter delta.
void TranslateSelection(MvrScene &scene, const ObjectSelection &selection,
                        const std::array<float, 3> &deltaMm,
                        transform_space::TransformSpace space =
                            transform_space::TransformSpace::World,
                        const InteractiveTransformPolicy &policy = {});

// Translates a previously resolved set of effective transform targets.
void TranslateTargets(MvrScene &scene,
                      const std::vector<SceneTransformTarget> &targets,
                      const std::array<float, 3> &deltaMm,
                      transform_space::TransformSpace space =
                          transform_space::TransformSpace::World);

// Rotates effective selection targets around a millimeter pivot.
void RotateSelectionAroundPivot(MvrScene &scene,
                                const ObjectSelection &selection, int axis,
                                double angleDeg,
                                const std::array<float, 3> &pivotMm,
                                transform_space::TransformSpace space =
                                    transform_space::TransformSpace::World,
                                const InteractiveTransformPolicy &policy = {});

// Expands UUID highlights so selecting one group member highlights its full
// root group.
std::vector<std::string> ExpandSelectionForGroupHighlights(
    const MvrScene &scene, const ObjectSelection &selection,
    const InteractiveTransformPolicy &policy = {});

// Returns sibling UUIDs that share the hovered object's effective root group.
std::vector<std::string>
ExpandHoverForGroupHighlights(const MvrScene &scene, const std::string &uuid,
                              const InteractiveTransformPolicy &policy = {});

} // namespace scene_grouping
