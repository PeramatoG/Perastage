#include "organization/continuous_placement_scene.h"

#include "mvrscene.h"
#include "layer_identity.h"
#include "organization/allocate_scene_uuid.h"
#include "scene_grouping.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace continuous_placement {

// Reports whether the requested scene element exists.
bool Contains(const MvrScene &scene, ContinuousPlacementType type,
              const std::string &uuid) {
  switch (type) {
  case ContinuousPlacementType::Fixture:
    return scene.fixtures.contains(uuid);
  case ContinuousPlacementType::Truss:
    return scene.trusses.contains(uuid);
  case ContinuousPlacementType::Support:
    return scene.supports.contains(uuid);
  case ContinuousPlacementType::SceneObject:
    return scene.sceneObjects.contains(uuid);
  case ContinuousPlacementType::None:
    return false;
  }
  return false;
}

namespace {

template <typename Operation>
bool WithTypedElement(MvrScene &scene, ContinuousPlacementType type,
                      Operation operation) {
  switch (type) {
  case ContinuousPlacementType::Fixture:
    return operation(scene.fixtures, MvrNodeType::Fixture);
  case ContinuousPlacementType::Truss:
    return operation(scene.trusses, MvrNodeType::Truss);
  case ContinuousPlacementType::Support:
    return operation(scene.supports, MvrNodeType::Support);
  case ContinuousPlacementType::SceneObject:
    return operation(scene.sceneObjects, MvrNodeType::SceneObject);
  case ContinuousPlacementType::None:
    return false;
  }
  return false;
}

} // namespace

std::string CloneElement(MvrScene &scene, ContinuousPlacementType type,
                         const std::string &sourceUuid) {
  const auto nextUuid = perastage::organization::AllocateSceneUuid(scene);
  if (nextUuid.empty())
    return {};
  const bool inserted = WithTypedElement(scene, type, [&](auto &elements, MvrNodeType kind) {
    const auto source = elements.find(sourceUuid);
    if (source == elements.end())
      return false;
    auto clone = source->second;
    clone.uuid = nextUuid;
    if constexpr (requires { clone.fixtureId; }) {
      if (clone.fixtureId < std::numeric_limits<int>::max())
        ++clone.fixtureId;
    }
    if constexpr (requires { clone.sourceSymbolUuid; }) {
      if (!clone.sourceSymbolUuid.empty()) {
        clone.sourceSymbolUuid = perastage::organization::AllocateSceneUuid(scene, nextUuid);
        if (clone.sourceSymbolUuid.empty())
          return false;
      }
    }
    const auto parent = scene.groupObjects.find(clone.parentGroupUuid);
    if (parent == scene.groupObjects.end())
      clone.parentGroupUuid.clear();
    const auto layer = parent == scene.groupObjects.end() ? clone.layerUuid
                                                          : parent->second.layerUuid;
    layerdomain::AssignLayer(scene, clone, layer.empty() ? clone.layer : layer);
    const auto [element, added] = elements.emplace(nextUuid, std::move(clone));
    if (!added)
      return false;
    if (parent != scene.groupObjects.end())
      parent->second.children.push_back({kind, nextUuid});
    scene_grouping::SetTargetWorldTransform(scene, {kind, nextUuid},
                                           element->second.transform);
    return true;
  });
  return inserted ? nextUuid : std::string{};
}

void EraseElement(MvrScene &scene, ContinuousPlacementType type,
                  const std::string &uuid) {
  WithTypedElement(scene, type, [&](auto &elements, MvrNodeType kind) {
    const auto element = elements.find(uuid);
    if (element == elements.end())
      return false;
    const auto parent = scene.groupObjects.find(element->second.parentGroupUuid);
    if (parent != scene.groupObjects.end())
      std::erase_if(parent->second.children, [&](const auto &child) {
        return child.type == kind && child.uuid == uuid;
      });
    elements.erase(element);
    return true;
  });
}

// Returns the element origin in viewer world units.
std::array<float, 3> PositionMeters(const MvrScene &scene,
                                    ContinuousPlacementType type,
                                    const std::string &uuid) {
  switch (type) {
  case ContinuousPlacementType::Fixture: {
    const auto it = scene.fixtures.find(uuid);
    if (it != scene.fixtures.end())
      return {it->second.transform.o[0] / 1000.0f,
              it->second.transform.o[1] / 1000.0f,
              it->second.transform.o[2] / 1000.0f};
    break;
  }
  case ContinuousPlacementType::Truss: {
    const auto it = scene.trusses.find(uuid);
    if (it != scene.trusses.end())
      return {it->second.transform.o[0] / 1000.0f,
              it->second.transform.o[1] / 1000.0f,
              it->second.transform.o[2] / 1000.0f};
    break;
  }
  case ContinuousPlacementType::Support: {
    const auto it = scene.supports.find(uuid);
    if (it != scene.supports.end())
      return {it->second.transform.o[0] / 1000.0f,
              it->second.transform.o[1] / 1000.0f,
              it->second.transform.o[2] / 1000.0f};
    break;
  }
  case ContinuousPlacementType::SceneObject: {
    const auto it = scene.sceneObjects.find(uuid);
    if (it != scene.sceneObjects.end())
      return {it->second.transform.o[0] / 1000.0f,
              it->second.transform.o[1] / 1000.0f,
              it->second.transform.o[2] / 1000.0f};
    break;
  }
  case ContinuousPlacementType::None:
    break;
  }
  return {0.0f, 0.0f, 0.0f};
}

// Sets the element origin from viewer world units without changing orientation.
void SetPositionMeters(MvrScene &scene, ContinuousPlacementType type,
                       const std::string &uuid,
                       const std::array<float, 3> &positionMeters) {
  WithTypedElement(scene, type, [&](auto &elements, MvrNodeType kind) {
    const auto element = elements.find(uuid);
    if (element == elements.end())
      return false;
    auto world = element->second.transform;
    world.o = {positionMeters[0] * 1000.0f, positionMeters[1] * 1000.0f,
               positionMeters[2] * 1000.0f};
    scene_grouping::SetTargetWorldTransform(scene, {kind, uuid}, world);
    return true;
  });
}

// Returns a user-facing lowercase name for the placement element type.
const char *ElementName(ContinuousPlacementType type) {
  switch (type) {
  case ContinuousPlacementType::Fixture:
    return "fixture";
  case ContinuousPlacementType::Truss:
    return "truss";
  case ContinuousPlacementType::Support:
    return "support";
  case ContinuousPlacementType::SceneObject:
    return "scene object";
  case ContinuousPlacementType::None:
    return "element";
  }
  return "element";
}

} // namespace continuous_placement
