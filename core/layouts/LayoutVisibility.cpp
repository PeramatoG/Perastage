#include "LayoutVisibility.h"
#include "layer_identity.h"
#include "organization/position_identity.h"
#include "organization/scene_access.h"

namespace layouts {
using namespace perastage;
std::unordered_set<std::string> ResolveContentLayers(
    const MvrScene &scene, const LayoutContentFilter &filter) {
  // A missing UUID must never match an unrelated layer with that name.
  std::unordered_set<std::string> refs;
  for (const auto &ref : filter.hiddenLayers) {
    auto id = CanonicalizeUuid(ref);
    if (id.empty()) refs.insert(ref);
    else if (scene.layers.contains(id)) refs.insert(id);
  }
  return layerdomain::ResolveLayerStateReferences(scene, refs);
}

scene_access::VisibilitySnapshot ResolveContent(
    const MvrScene &scene, const LayoutContentFilter &filter) {
  if (filter == LayoutContentFilter{}) return {};
  using query::OrganizationKind;
  scene_access::Flags flags;
  const auto layers = ResolveContentLayers(scene, filter);
  for (const auto &id : layers)
    if (scene.layers.contains(id) || id == layerdomain::DefaultLayerUuid())
      flags.hidden.insert({OrganizationKind::Layer, id});
  for (const auto &id : filter.classes)
    if (scene.classes.contains(id)) flags.hidden.insert({OrganizationKind::Class, id});
  for (const auto &id : filter.groups)
    if (scene.groupObjects.contains(id)) flags.hidden.insert({OrganizationKind::Group, id});
  for (const auto &id : filter.positions)
    if (scene.positions.contains(id)) flags.hidden.insert({OrganizationKind::Position, id});

  auto result = std::make_shared<scene_access::HiddenObjects>();
  if (!flags.hidden.empty()) *result = scene_access::Index(scene, flags).Hidden();
  const organization::PositionIndex positions(scene);
  const auto unassigned = [](const auto &values) {
    return std::ranges::find(values, "") != values.end();
  };
  const bool noGroup = unassigned(filter.groups), noClass = unassigned(filter.classes);
  const bool noPosition = unassigned(filter.positions);
  std::unordered_set<std::string> types(filter.hiddenFixtureTypes.begin(), filter.hiddenFixtureTypes.end());
  std::unordered_set<std::string> legacy(filter.legacyPositions.begin(), filter.legacyPositions.end());
  auto apply = [&](const auto &objects, MvrNodeType type, const char *category) {
    for (const auto &[id, object] : objects) {
      bool exclude = (noGroup && object.parentGroupUuid.empty()) ||
                     (noClass && object.classing.empty());
      if constexpr (requires { object.positionName; }) {
        const auto key = positions.For(object);
        exclude |= (noPosition && key.state == organization::PositionState::Unassigned) ||
            (key.state == organization::PositionState::LegacyLabel && legacy.contains(key.value));
      }
      if constexpr (requires { object.kind; })
        exclude |= filter.Hides(MvrSceneObjectType(object.kind));
      else
        exclude |= filter.Hides(category);
      if constexpr (std::is_same_v<std::decay_t<decltype(object)>, Fixture>)
        exclude |= types.contains(object.typeName);
      if (exclude) result->Exclude(type, id);
    }
  };
  apply(scene.fixtures, MvrNodeType::Fixture, "Fixture");
  apply(scene.trusses, MvrNodeType::Truss, "Truss");
  apply(scene.supports, MvrNodeType::Support, "Support");
  apply(scene.sceneObjects, MvrNodeType::SceneObject, "SceneObject");
  return result;
}
} // namespace layouts
