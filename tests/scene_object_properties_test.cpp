// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layer_identity.h"
#include "matrixutils.h"
#include "organization/scene_organization.h"
#include "properties/object_properties.h"
#include "properties/scene_property_edits.h"

#include <cassert>
#include <chrono>
#include <iostream>

namespace {
using namespace perastage;
using namespace object_properties;
using scene_identity::ObjectKind;

const Field &Get(const Projection &projection, std::string_view id) {
  for (const auto &field : projection.fields)
    if (field.descriptor->id == id) return field;
  std::abort();
}

void CheckProperties() {
  MvrScene scene;
  layerdomain::EnsureDefaultLayer(scene);
  const auto layer = layerdomain::DefaultLayerUuid();
  const auto add = [&](auto &table, const std::string &id) -> auto & {
    auto &node = table[id];
    node.uuid = id;
    node.layerUuid = layer;
    node.transform = MatrixUtils::Identity();
    return node;
  };
  auto &f1 = add(scene.fixtures, "first");
  auto &f2 = add(scene.fixtures, "second");
  auto &group = add(scene.groupObjects, "parent");
  auto &truss = add(scene.trusses, "truss");
  auto &support = add(scene.supports, "support");
  auto &focus = add(scene.sceneObjects, "focus");
  auto &object = add(scene.sceneObjects, "object");
  focus.kind = SceneObjectKind::FocusPoint;
  f1.instanceName = f2.instanceName = "Luz \xe7\x8e\xaf";
  f1.address = "2.120";
  f1.transform.o[0] = 123.4567f;
  f1.transform.u = {2.0f, 0.0f, 0.0f};
  f1.transform.v = {0.25f, 3.0f, 0.0f};
  f1.transform.w = {0.0f, 0.0f, -0.5f};
  f1.parentGroupUuid = group.uuid;
  group.children.push_back({MvrNodeType::Fixture, f1.uuid});
  scene.classes["class-one"].name = scene.classes["class-two"].name = "Shared";
  f1.classing = "class-one";
  f2.classing = "class-two";
  const std::string left = "11111111-1111-4111-8111-111111111111";
  const std::string right = "22222222-2222-4222-8222-222222222222";
  scene.positions[left] = scene.positions[right] = "Rail";
  f2.positionName = "Rail";
  truss.position = "99999999-9999-4999-8999-999999999999";
  support.weightKg = 21.5f;

  const ObjectReference first{ObjectKind::Fixture, f1.uuid}, second{ObjectKind::Fixture, f2.uuid};
  const ObjectReference selected[] = {first, second, first, {ObjectKind::Fixture, "missing"}};
  scene_access::Index access(scene, {});
  assert(Inspect(scene, {}, access).fields.empty());
  const auto fixtures = Inspect(scene, selected, access);
  assert(fixtures.selection == std::vector<ObjectReference>({first, second}));
  assert(Get(fixtures, "object.name").availability == Availability::Value);
  assert(Get(fixtures, "class.reference").availability == Availability::Mixed);
  assert(Get(fixtures, "transform.position.x").editable);
  assert(!Get(fixtures, "transform.rotation.yaw").editable);
  const auto one = Inspect(scene, std::span(&first, 1), access);
  assert(Get(one, "dmx.footprint").availability == Availability::Unavailable);
  assert(std::get<std::int64_t>(Get(one, "fixture.id").value) == 0);
  assert(std::get<std::int64_t>(Get(one, "dmx.channel").value) == 120);
  assert(Get(one, "object.unit_number").availability == Availability::Missing);
  f1.identifierSource.emplace().unitNumberPresent = true;
  assert(std::get<std::int64_t>(Get(Inspect(scene, std::span(&first, 1), access), "object.unit_number").value) == 0);
  assert(Get(Inspect(scene, std::span(&second, 1), access), "position.reference").availability == Availability::Ambiguous);
  const ObjectReference trussRef{ObjectKind::Truss, truss.uuid};
  assert(Get(Inspect(scene, std::span(&trussRef, 1), access), "position.reference").availability == Availability::Missing);
  const ObjectReference supportRef{ObjectKind::Support, support.uuid};
  const auto supportSheet = Inspect(scene, std::span(&supportRef, 1), access);
  assert(std::get<double>(Get(supportSheet, "physical.weight").value) == 21.5);
  assert(std::get<std::int64_t>(Get(supportSheet, "support.id").value) == 1);
  const ObjectReference focusRef{ObjectKind::SceneObject, focus.uuid};
  const auto focusSheet = Inspect(scene, std::span(&focusRef, 1), access);
  for (const auto &field : focusSheet.fields)
    assert(field.descriptor->id != "resource.model" && !field.descriptor->id.starts_with("fixture."));
  const ObjectReference groupRef{ObjectKind::Group, group.uuid};
  const ObjectReference mixed[] = {groupRef, first, supportRef};
  const auto groupSheet = Inspect(scene, mixed, access);
  assert(groupSheet.selection.size() == 3 && !Get(groupSheet, "transform.position.x").editable);
  assert(!Get(groupSheet, "object.name").editable);

  scene_access::Flags flags;
  flags.locked.insert({query::OrganizationKind::Group, group.uuid});
  flags.hidden.insert({query::OrganizationKind::Class, "class-two"});
  const scene_access::Index restricted(scene, flags);
  const auto protectedSheet = Inspect(scene, selected, restricted);
  assert(protectedSheet.protectedCount == 1 && protectedSheet.hiddenCount == 1);
  assert(!Get(protectedSheet, "object.name").editable);
  const query::PropertyEdit batch[] = {{first, "object.name", std::string("Name")},
                                       {second, "object.name", std::string("Name")}};
  int history = 0;
  const auto snapshot = [&] { ++history; };
  assert(query::ApplyPropertyEdits(scene, batch, std::cref(restricted), snapshot).status == query::PropertyStatus::AccessDenied);
  assert(history == 0 && f2.instanceName != "Name");
  assert(query::ApplyPropertyEdits(scene, std::span(batch).subspan(1), std::cref(restricted), snapshot).nameChanged);

  const ObjectReference physical[] = {first, trussRef, supportRef, focusRef, {ObjectKind::SceneObject, object.uuid}};
  for (const auto &target : physical) {
    const query::PropertyEdit rename{target, "object.name", std::string("Edited")};
    const query::PropertyEdit translation{target, "transform.position.y", 100.125};
    const query::PropertyEdit rotation{target, "transform.rotation.yaw", 90.0};
    assert(query::ApplyPropertyEdits(scene, std::span(&rename, 1), std::cref(access), snapshot).nameChanged);
    assert(query::ApplyPropertyEdits(scene, std::span(&translation, 1), std::cref(access), snapshot).worldTransformChanged);
    assert(query::ApplyPropertyEdits(scene, std::span(&rotation, 1), std::cref(access), snapshot).worldTransformChanged);
    const auto selection = organization::MakeSelection(std::span(&target, 1));
    const auto targets = scene_grouping::BuildInteractiveTransformTargets(scene, selection, {false, false, false, false});
    const auto world = scene_grouping::GetTargetWorldTransform(scene, targets.front());
    const float expectedXScale = target == first ? 2.0f : 1.0f;
    assert(std::abs(world.u[1] - expectedXScale) < 1e-5f && world.o[1] == 100.125f);
    if (target == first) {
      assert(std::abs(world.v[0] + 3.0f) < 1e-5f && std::abs(world.v[1] - 0.25f) < 1e-5f);
      assert(world.w[2] == -0.5f && f1.hasLocalTransform);
      assert(f1.localTransform.u == world.u && f1.localTransform.v == world.v &&
             f1.localTransform.w == world.w && f1.localTransform.o == world.o);
    }
    const int before = history;
    assert(query::ApplyPropertyEdits(scene, std::span(&rotation, 1), std::cref(access), snapshot).affected.empty());
    assert(history == before);
  }
  assert(f1.transform.o[0] == 123.4567f && f1.parentGroupUuid == group.uuid);
  assert(organization::Assign(scene, {query::OrganizationKind::Position, right}, std::span(&first, 1), snapshot).status == organization::Status::Changed);
  assert(f1.position == right);
  assert(organization::Assign(scene, {query::OrganizationKind::Class, ""}, std::span(&first, 1), snapshot).status == organization::Status::Changed);
  assert(f1.classing.empty());
}

void CheckScaling() {
  for (const std::size_t count : {100, 1000, 10000}) {
    MvrScene scene;
    layerdomain::EnsureDefaultLayer(scene);
    std::vector<ObjectReference> selection;
    for (std::size_t i = 0; i < count; ++i) {
      auto uuid = std::to_string(i);
      auto &fixture = scene.fixtures[uuid];
      fixture.uuid = uuid;
      fixture.instanceName = i % 2 ? "First" : "Second";
      fixture.classing = i % 2 ? "locked" : "";
      fixture.layerUuid = layerdomain::DefaultLayerUuid();
      selection.push_back({ObjectKind::Fixture, uuid});
    }
    scene.classes["locked"].name = "Locked";
    scene_access::Flags flags;
    flags.locked.insert({query::OrganizationKind::Class, "locked"});
    const scene_access::Index index(scene, flags);
    std::size_t reads = 0;
    const auto start = std::chrono::steady_clock::now();
    const auto result = Inspect(scene, selection, index, [&](const Fixture &) {
      ++reads;
      return 42;
    });
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    assert(reads == count && result.selection.size() == count && result.protectedCount == count / 2);
    assert(Get(result, "object.name").availability == Availability::Mixed);
    assert(Get(result, "dmx.footprint").availability == Availability::Value);
    std::cout << "Projection " << count << ": " << elapsed.count() << " us, " << reads << " footprint lookups\n";
  }
}
} // namespace

int main() {
  CheckProperties();
  CheckScaling();
}
