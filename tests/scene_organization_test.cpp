// This file is part of Perastage. License: GPL-3.0-or-later.
#include "hoist_weight_distribution.h"
#include "organization/scene_organization.h"
#include "rigging_extra_weight_settings.h"
#include "uuidutils.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace perastage::organization;
using perastage::scene_identity::ObjectKind;

namespace {
const std::string classOne = "a0000000-0000-4000-8000-000000000001";
const std::string classTwo = "a0000000-0000-4000-8000-000000000002";
const std::string positionOne = "b0000000-0000-4000-8000-000000000001";
const std::string positionTwo = "b0000000-0000-4000-8000-000000000002";

const Definition &Find(const std::vector<Definition> &definitions,
                       const std::string &key,
                       Membership membership = Membership::Definition) {
  const auto found = std::ranges::find_if(definitions, [&](const auto &row) {
    return row.reference.uuid == key && row.membership == membership;
  });
  assert(found != definitions.end());
  return *found;
}

void CheckMembershipAndMutations() {
  MvrScene scene;
  scene.classes[classOne] = MvrClass{"Lumière & 灯"};
  scene.classes[classTwo] = MvrClass{"Lumière & 灯"};
  scene.classes["unnamed"] = MvrClass{};
  scene.positions[positionOne] = "LX";
  scene.positions[positionTwo] = "LX";
  auto &fixture = scene.fixtures["fixture"];
  fixture.uuid = "fixture";
  fixture.position = positionOne;
  fixture.positionName = "LX";
  fixture.classing = classOne;
  auto &focus = scene.sceneObjects["focus"];
  focus.uuid = "focus";
  focus.kind = SceneObjectKind::FocusPoint;
  auto &truss = scene.trusses["truss"];
  truss.uuid = "truss";
  truss.positionName = "Legacy";
  truss.classing = "missing";
  auto source = std::make_shared<MvrSourceStructure>();
  source->nodes.push_back({.uuid = "source-only", .kind = "VideoScreen",
      .xml = "<VideoScreen><Classing>" + classTwo + "</Classing></VideoScreen>",
      .valid = true});
  scene.sourceStructures.push_back(source);

  const auto model = BuildMembership(scene);
  assert(Find(model.classes, classOne).duplicateName);
  assert(Find(model.classes, classOne).disambiguator != Find(model.classes, classTwo).disambiguator);
  const PositionIndex positions(scene);
  assert(positions.Label({PositionState::Resolved, positionOne}) !=
         positions.Label({PositionState::Resolved, positionTwo}));
  assert(Find(model.classes, classOne).members.size() == 1);
  assert(Find(model.classes, classTwo).retainedMembers == 1);
  assert(!Find(model.classes, "unnamed").name.has_value());
  assert(Find(model.classes, "missing", Membership::Missing).members.size() == 1);
  assert(Find(model.classes, "", Membership::Unassigned).members.size() == 1);
  assert(Find(model.positions, "Legacy", Membership::Legacy).members.size() == 1);
  assert(Find(model.positions, positionTwo).members.empty());

  DefinitionIdentityLabels collision;
  const std::string first = "a0000000-0000-4000-8000-000000000003";
  const std::string second = "a0000000-0000-4000-9000-000000000003";
  collision.Add(first, "Same");
  collision.Add(second, "Same");
  assert(collision.Disambiguator(first) == first && collision.Disambiguator(second) == second);

  int history = 0;
  auto before = [&] { ++history; };
  const std::vector targets{ObjectReference{ObjectKind::Fixture, "fixture"},
                            ObjectReference{ObjectKind::SceneObject, "focus"}};
  assert(Assign(scene, {OrganizationKind::Position, positionTwo}, targets, before).status == Status::Unsupported);
  assert(CreateAndAssign(scene, OrganizationKind::Position, "New", targets, before).status == Status::Unsupported);
  assert(scene.positions.size() == 2);
  assert(history == 0 && fixture.position == positionOne);
  assert(Assign(scene, {OrganizationKind::Class, classTwo}, targets, before).status == Status::Changed);
  assert(history == 1 && fixture.classing == classTwo && focus.classing == classTwo);
  assert(Assign(scene, {OrganizationKind::Class, classTwo}, targets, before).status == Status::Unchanged);
  assert(EraseUnused(scene, {OrganizationKind::Class, classTwo}, before).status == Status::Retained);
  assert(Rename(scene, {OrganizationKind::Class, classTwo}, "Nouveau", before).status == Status::Changed);
  assert(scene.classes.at(classOne).name == "Lumière & 灯" && fixture.classing == classTwo);
  assert(Assign(scene, {OrganizationKind::Class, {}}, targets, before).status == Status::Changed);
  assert(fixture.classing.empty() && focus.classing.empty());
  assert(EraseUnused(scene, {OrganizationKind::Class, classOne}, before).status == Status::Changed);
  const auto created = Create(scene, OrganizationKind::Class, "新しい", before);
  assert(created.status == Status::Changed && IsValidUuid(created.uuid));
  assert(history == 5);
}

void CheckHierarchy() {
  MvrScene scene;
  constexpr auto layer = "c0000000-0000-4000-8000-000000000001";
  constexpr auto anotherLayer = "c0000000-0000-4000-8000-000000000002";
  scene.layers[layer].uuid = layer;
  scene.layers[anotherLayer].uuid = anotherLayer;
  auto &fixture = scene.fixtures["fixture"];
  fixture.uuid = "fixture";
  fixture.layerUuid = layer;
  fixture.transform.o = {150, 200, 300};
  auto &truss = scene.trusses["truss"];
  truss.uuid = "truss";
  truss.layerUuid = anotherLayer;
  truss.transform.o = {-120, 400, 180};
  auto &outer = scene.groupObjects["outer"];
  outer.uuid = "outer";
  outer.layerUuid = layer;
  int history = 0;
  auto before = [&] { ++history; };
  const std::vector targets{ObjectReference{ObjectKind::Fixture, "fixture"},
                            ObjectReference{ObjectKind::Truss, "truss"}};
  assert(EditHierarchy(scene, GroupAction::Create, targets, {}, before).status == Status::DifferentLayer);
  assert(history == 0);
  truss.layerUuid = layer;
  const auto world = fixture.transform.o;
  const auto created = EditHierarchy(scene, GroupAction::Create, targets, {}, before);
  assert(created.status == Status::Changed && fixture.parentGroupUuid == created.uuid);
  assert(fixture.transform.o == world && fixture.layerUuid == layer);
  const std::vector onlyGroup{ObjectReference{ObjectKind::Group, created.uuid}};
  assert(EditHierarchy(scene, GroupAction::Add, onlyGroup, "outer", before).status == Status::Changed);
  const std::vector outerOnly{ObjectReference{ObjectKind::Group, "outer"}};
  assert(EditHierarchy(scene, GroupAction::Add, outerOnly, created.uuid, before).status == Status::Hierarchy);
  assert(EditHierarchy(scene, GroupAction::Ungroup, {}, created.uuid, before).status == Status::Changed);
  assert(scene.groupObjects.contains("outer") && !scene.groupObjects.contains(created.uuid));
  assert(fixture.parentGroupUuid == "outer" && fixture.transform.o == world);
  auto source = std::make_shared<MvrSourceStructure>();
  source->nodes.push_back({.uuid = "retained", .kind = "Projector", .parentUuid = "outer"});
  scene.sourceStructures.push_back(source);
  assert(EditHierarchy(scene, GroupAction::Ungroup, {}, "outer", before).status == Status::Retained);
  assert(history == 3);
}

void CheckRigging() {
  MvrScene scene;
  scene.positions[positionOne] = "LX";
  scene.positions[positionTwo] = "LX";
  scene.fixtures["a"] = {.uuid = "a", .position = positionOne, .positionName = "LX", .weightKg = 100};
  scene.fixtures["b"] = {.uuid = "b", .position = positionTwo, .positionName = "LX", .weightKg = 200};
  scene.supports["one"].uuid = "one";
  scene.supports["one"].position = positionOne;
  scene.supports["two"].uuid = "two";
  scene.supports["two"].position = positionTwo;
  scene.supports["manual"] = scene.supports["one"];
  scene.supports["manual"].uuid = "manual";
  scene.supports["manual"].loadSource = "Manual";
  scene.supports["manual"].loadKg = 300;
  const PositionKey one{PositionState::Resolved, positionOne};
  const PositionKey two{PositionState::Resolved, positionTwo};
  const auto totals = HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(scene);
  assert(totals.at(one) == 105 && totals.at(two) == 210);
  HoistWeightDistribution::ApplyForImportedSupports(scene, {"one", "two", "manual"}, totals);
  assert(scene.supports.at("one").loadKg == 105 && scene.supports.at("two").loadKg == 210);
  assert(scene.supports.at("manual").loadKg == 300 && scene.supports.at("manual").loadSource == "Manual");

  using namespace RiggingExtraWeightSettings;
  auto entries = ParseEntries(R"({"LX":{"valueKg":30,"source":"manual"}})");
  auto extra = ResolveEntries(scene, entries);
  assert(extra.kilograms.empty() && extra.blocked.contains(one) && extra.blocked.contains(two));
  assert(HoistWeightDistribution::BuildRoundedRiggingTotalByHangPosition(scene, extra.kilograms, extra.blocked).empty());
  assert(Rename(scene, {OrganizationKind::Position, positionOne}, "Front", [] {}).status == Status::Changed);
  assert(scene.fixtures.at("a").positionName == "Front" && scene.fixtures.at("b").positionName == "LX");
  assert(BindLegacyEntry(scene, entries, positionTwo));
  assert(Rename(scene, {OrganizationKind::Position, positionTwo}, "Upstage", [] {}).status == Status::Changed);
  extra = ResolveEntries(scene, ParseEntries(SerializeEntries(entries)));
  assert(extra.kilograms.at(two) == 30 && !extra.kilograms.contains(one));
  const std::vector targets{ObjectReference{ObjectKind::Fixture, "a"}};
  assert(Assign(scene, {OrganizationKind::Position, positionTwo}, targets, [] {}).status == Status::Changed);
  assert(EraseUnused(scene, {OrganizationKind::Position, positionTwo}, [] {}).status == Status::Referenced);
  assert(Assign(scene, {OrganizationKind::Position, {}}, targets, [] {}).status == Status::Changed);
  assert(scene.fixtures.at("a").positionName.empty() && scene.fixtures.at("a").position.empty());
}

void CheckProjectionScale() {
  for (int count : {100, 1000, 10000}) {
    MvrScene scene;
    for (int index = 0; index < count / 10; ++index)
      scene.positions[std::to_string(index)] = "Duplicate";
    for (int index = 0; index < count; ++index) {
      auto id = std::to_string(index);
      scene.fixtures[id] = {.uuid = id, .position = std::to_string(index % (count / 10))};
    }
    const auto start = std::chrono::steady_clock::now();
    const auto projection = BuildMembership(scene);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    std::size_t members = 0;
    for (const auto &row : projection.positions)
      members += row.members.size();
    assert(members == static_cast<std::size_t>(count));
    assert(projection.positions.size() == static_cast<std::size_t>(count / 10 + 1));
    assert(Find(projection.classes, "", Membership::Unassigned).members.size() == members);
    std::cout << count << " fixtures, " << count / 10 << " positions, one membership projection: "
              << std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count() << " us\n";
  }
}
} // namespace

int main() {
  CheckMembershipAndMutations();
  CheckHierarchy();
  CheckRigging();
  CheckProjectionScale();
}
