#include "scene_selection_policy.h"

#include "mvrscene.h"
#include "scene_grouping.h"

#include <algorithm>

namespace viewer3d::interaction {
namespace {

// Keep cross-type group traversal available before splitting table highlights.
void AppendTypedUuid(const MvrScene &scene, const std::string &uuid,
                     TypedSelection &selection,
                     std::vector<scene_grouping::SceneTransformTarget> *order = nullptr) {
  auto append = [&](MvrNodeType type, auto &bucket) {
    if (uuid.empty() || std::find(bucket.begin(), bucket.end(), uuid) != bucket.end()) return;
    bucket.push_back(uuid);
    if (order) order->push_back({type, uuid});
  };
  if (scene.fixtures.contains(uuid))
    append(MvrNodeType::Fixture, selection.fixtures);
  else if (scene.trusses.contains(uuid))
    append(MvrNodeType::Truss, selection.trusses);
  else if (scene.supports.contains(uuid))
    append(MvrNodeType::Support, selection.supports);
  else if (scene.sceneObjects.contains(uuid))
    append(MvrNodeType::SceneObject, selection.sceneObjects);
}

} // namespace

// Builds typed table highlights for an item and the members of its group.
TypedSelection BuildHoverSelection(const MvrScene &scene,
                                   const std::string &hoverUuid) {
  TypedSelection selection;
  for (const auto &uuid :
       scene_grouping::ExpandHoverForGroupHighlights(scene, hoverUuid)) {
    AppendTypedUuid(scene, uuid, selection);
  }
  return selection;
}

// Builds the typed selection represented by clicking an item or its group.
TypedSelection BuildClickSelection(const MvrScene &scene,
                                   const std::string &clickedUuid,
                                   const scene_grouping::InteractiveTransformPolicy &policy,
                                   std::vector<scene_grouping::SceneTransformTarget> *order) {
  TypedSelection selection;
  AppendTypedUuid(scene, clickedUuid, selection, order);
  for (const auto &uuid :
       scene_grouping::ExpandHoverForGroupHighlights(scene, clickedUuid, policy)) {
    AppendTypedUuid(scene, uuid, selection, order);
  }
  return selection;
}

} // namespace viewer3d::interaction
