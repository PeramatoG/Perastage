// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layouts/LayoutVisibility.h"
#include "layer_identity.h"
#include "organization/scene_access.h"
#include "organization/scene_access_persistence.h"
#include "uuidutils.h"

#include <array>
#include <cassert>
#include <chrono>
#include <iostream>

namespace {
using namespace perastage::scene_access;
using perastage::scene_identity::ObjectKind;

std::string Id(const std::string &name) {
  return DeriveDeterministicUuid("scene-access:" + name);
}

void CheckPolicy() {
  MvrScene scene;
  const auto layer = layerdomain::EnsureDefaultLayer(scene).uuid;
  const auto family = Id("class");
  scene.classes.emplace(family, MvrClass{});
  const auto position = Id("position");
  scene.positions[position] = "Rig";
  const auto root = Id("root");
  const auto nested = Id("nested");
  const auto support = Id("support");
  const auto fixture = Id("fixture");

  scene.groupObjects[root] = {.uuid = root, .classing = family, .layerUuid = layer,
                              .children = {{MvrNodeType::GroupObject, nested},
                                           {MvrNodeType::Fixture, fixture}}};
  scene.groupObjects[nested] = {.uuid = nested, .layerUuid = layer, .parentGroupUuid = root,
                                .children = {{MvrNodeType::Support, support}}};
  auto &member = scene.supports[support];
  member.uuid = support;
  member.layerUuid = layer;
  member.parentGroupUuid = nested;
  member.position = position;
  auto &sibling = scene.fixtures[fixture];
  sibling.uuid = fixture;
  sibling.layerUuid = layer;
  sibling.parentGroupUuid = root;

  {
    layouts::LayoutContentFilter filters;
    assert(!layouts::ResolveContent(scene, filters));
    filters.groups = {root};
    auto hidden = layouts::ResolveContent(scene, filters);
    assert(hidden->Contains(MvrNodeType::Support, support));
    assert(hidden->Contains(MvrNodeType::Fixture, fixture));
    filters.groups.clear();
    filters.positions = {position};
    filters.classes = {Id("missing")};
    hidden = layouts::ResolveContent(scene, filters);
    assert(hidden->Contains(MvrNodeType::Support, support));
    assert(!hidden->Contains(MvrNodeType::Fixture, fixture));
    filters.positions.clear();
    filters.classes = {family};
    assert(layouts::ResolveContent(scene, filters)->Contains(MvrNodeType::Fixture, fixture));
    filters.classes.clear();
    filters.hiddenLayers = {layer};
    assert(layouts::ResolveContent(scene, filters)->Contains(MvrNodeType::Support, support));
    filters.hiddenLayers.clear();
    filters.positions = {""};
    filters.categories = {"Dimension", "VideoScreen"};
    auto copy = scene;
    copy.positions[Id("other")] = "Rig";
    copy.sceneObjects["video"].kind = SceneObjectKind::VideoScreen;
    copy.sceneObjects["focus"].kind = SceneObjectKind::FocusPoint;
    copy.fixtures["other"].position = Id("other");
    copy.fixtures["legacy"].positionName = "Old";
    filters.legacyPositions = {"Old"};
    hidden = layouts::ResolveContent(copy, filters);
    assert(hidden->Contains(MvrNodeType::Fixture, fixture));
    assert(hidden->Contains(MvrNodeType::Fixture, "legacy"));
    assert(!hidden->Contains(MvrNodeType::Fixture, "other"));
    assert(hidden->Contains(MvrNodeType::SceneObject, "video"));
    assert(!hidden->Contains(MvrNodeType::SceneObject, "focus"));
    assert(filters.Hides("Dimension"));
    filters.positions = {position};
    hidden = layouts::ResolveContent(copy, filters);
    assert(hidden->Contains(MvrNodeType::Support, support));
    assert(!hidden->Contains(MvrNodeType::Fixture, "other"));
  }

  const OrganizationReference classScope{OrganizationKind::Class, family};
  const OrganizationReference positionScope{OrganizationKind::Position, position};
  const OrganizationReference layerScope{OrganizationKind::Layer, layer};
  const OrganizationReference groupScope{OrganizationKind::Group, nested};
  const std::array supportTarget{ObjectReference{ObjectKind::Support, support}};
  const std::array fixtureTarget{ObjectReference{ObjectKind::Fixture, fixture}};
  const std::array rootTarget{ObjectReference{ObjectKind::Group, root}};
  Flags flags;
  assert(SetScopes(scene, flags, std::array{classScope}, Action::Hide) == ChangeResult::Changed);
  assert(SetScopes(scene, flags, std::array{positionScope}, Action::Lock) == ChangeResult::Changed);
  assert(SetScopes(scene, flags, std::array{positionScope}, Action::Lock) == ChangeResult::Unchanged);
  const auto before = flags;
  assert(SetScopes(scene, flags, std::array{layerScope, OrganizationReference{
                       OrganizationKind::Group, Id("missing")}}, Action::Lock) == ChangeResult::InvalidScope);
  assert(flags == before);
  const Index index(scene, flags);
  assert(index.Hidden().Contains(MvrNodeType::Support, support));
  assert(index.Hidden().Contains(MvrNodeType::Fixture, fixture));
  assert(index.Hidden().Contains(MvrNodeType::GroupObject, nested));
  assert(!index.Hidden().Contains(MvrNodeType::Truss, fixture));
  assert(!index.Hidden().Contains(MvrNodeType::Fixture, Id("unrelated")));
  assert(index.Find(supportTarget.front())->hiddenBy == classScope);
  assert(index.Find(supportTarget.front())->lockedBy == positionScope);
  assert(index.Find(fixtureTarget.front())->hiddenBy == classScope);
  assert(!index.Find(fixtureTarget.front())->lockedBy);
  assert(index.Validate(rootTarget, true, false)->scope == positionScope);
  assert(index.Validate(rootTarget, true, false)->reason == Denial::Locked);
  assert(index.Validate(fixtureTarget, false, true)->reason == Denial::Hidden);
  assert(!index.Validate(fixtureTarget, false, false));

  Flags onlyPosition;
  assert(SetDimension(scene, onlyPosition, OrganizationKind::Position, Action::Hide) ==
         ChangeResult::Changed);
  const Index positionHidden(scene, onlyPosition);
  assert(positionHidden.Hidden().Contains(MvrNodeType::Support, support));
  assert(!positionHidden.Hidden().Contains(MvrNodeType::Fixture, fixture));
  assert(!positionHidden.Hidden().Contains(MvrNodeType::GroupObject, nested));
  assert(!positionHidden.IsVisibleForGesture(MvrNodeType::GroupObject, nested));

  assert(SetScopes(scene, flags, std::array{groupScope}, Action::Hide) == ChangeResult::Changed);
  std::unordered_set<std::string> fixtureTypes{"Example"};
  assert(SetEntireScene(scene, flags, fixtureTypes, Action::Show) == ChangeResult::Changed);
  assert(flags.hidden.empty() && fixtureTypes.empty() && flags.locked.contains(positionScope));
  assert(SetEntireScene(scene, flags, fixtureTypes, Action::Hide) == ChangeResult::Changed);
  assert(flags.hidden == Scopes{layerScope});
  assert(SetEntireScene(scene, flags, fixtureTypes, Action::Unlock) == ChangeResult::Changed);
  assert(flags.locked.empty() && flags.hidden.contains(layerScope));
  assert(SetDimension(scene, flags, OrganizationKind::Group, Action::Lock) == ChangeResult::Changed);
  assert(flags.locked.size() == 2 && flags.locked.contains(groupScope));
  assert(SetDimension(scene, flags, OrganizationKind::Group, Action::Lock) == ChangeResult::Unchanged);

  auto retained = std::make_shared<MvrSourceStructure>();
  retained->nodes.push_back({.uuid = Id("retained"), .parentUuid = nested});
  scene.sourceStructures.push_back(retained);
  assert(Index(scene, {}).Validate(rootTarget, true, false)->reason == Denial::RetainedDescendant);
  scene.groupObjects.at(root).parentGroupUuid = nested;
  scene.groupObjects.at(nested).children.push_back({MvrNodeType::GroupObject, root});
  const Index cycle(scene, {});
  assert(cycle.Validate(rootTarget, true, false)->reason == Denial::UnresolvedOwnership);
  assert(cycle.Validate(supportTarget, false, false)->reason == Denial::UnresolvedOwnership);
}

void MeasureIndex(std::size_t count) {
  MvrScene scene;
  const auto layer = layerdomain::EnsureDefaultLayer(scene).uuid;
  const auto classUuid = Id("benchmark-class");
  const auto position = Id("benchmark-position");
  scene.classes.emplace(classUuid, MvrClass{});
  scene.positions[position] = "Bench";
  std::vector<ObjectReference> fixtures;
  std::string parent;
  for (std::size_t i = 0; i < count; ++i) {
    const auto suffix = std::to_string(i);
    const auto group = Id("bench-group-" + suffix);
    auto &entry = scene.groupObjects[group];
    entry.uuid = group;
    entry.layerUuid = layer;
    entry.parentGroupUuid = parent;
    if (!parent.empty())
      scene.groupObjects.at(parent).children.push_back({MvrNodeType::GroupObject, group});
    auto &fixture = scene.fixtures[Id("bench-fixture-" + suffix)];
    fixture.uuid = Id("bench-fixture-" + suffix);
    fixture.layerUuid = layer;
    fixture.parentGroupUuid = group;
    if (i % 3 == 0) fixture.position = position;
    if (i % 2 == 0) fixture.classing = classUuid;
    entry.children.push_back({MvrNodeType::Fixture, fixture.uuid});
    fixtures.push_back({ObjectKind::Fixture, fixture.uuid});
    parent = group;
  }
  Flags flags;
  flags.hidden.insert({OrganizationKind::Class, classUuid});
  flags.locked.insert({OrganizationKind::Position, position});
  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  const Index index(scene, flags);
  const auto built = Clock::now();
  std::size_t hidden = 0, locked = 0;
  for (const auto &fixture : fixtures) {
    const auto *access = index.Find(fixture);
    assert(access && !access->unresolvedOwnership);
    hidden += access->hiddenBy.has_value();
    locked += access->lockedBy.has_value();
  }
  const auto queried = Clock::now();
  assert(hidden == (count + 1) / 2 && locked == (count + 2) / 3);
  std::cout << count << " fixtures and " << count << " nested groups: index "
            << std::chrono::duration_cast<std::chrono::microseconds>(built - start).count()
            << " us, queries "
            << std::chrono::duration_cast<std::chrono::microseconds>(queried - built).count()
            << " us\n";
}

void CheckMetadata() {
  const OrganizationReference layer{OrganizationKind::Layer, layerdomain::DefaultLayerUuid()};
  const OrganizationReference group{OrganizationKind::Group, Id("archived-group")};
  Flags flags{{layer, group}, {layer}};
  const auto encoded = EncodeProjectFlags(flags);
  const auto decoded = DecodeProjectFlags(encoded);
  assert(decoded.status == MetadataStatus::Ok);
  assert(decoded.flags == (Flags{{group}, {layer}}));
  assert(EncodeProjectFlags(decoded.flags) == encoded);
  assert(DecodeProjectFlags(R"({"version":4,"locked":[],"hidden":[]})").status ==
         MetadataStatus::Unsupported);
  assert(DecodeProjectFlags(R"({"version":1,"locked":[],"hidden":{}})").status ==
         MetadataStatus::Malformed);
  assert(DecodeProjectFlags("{invalid").status == MetadataStatus::Malformed);
}
} // namespace

int main() {
  CheckPolicy();
  CheckMetadata();
  for (std::size_t count : {100, 1000, 10000})
    MeasureIndex(count);
}
