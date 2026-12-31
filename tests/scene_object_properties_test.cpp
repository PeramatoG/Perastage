// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layer_identity.h"
#include "properties/screen_geometry.h"
#include "scene_creation.h"
#include "fixture_identifier_values.h"
#include "properties/object_property_values.h"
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
  assert(Get(fixtures, "fixture.function").editable);
  assert(Get(fixtures, "transform.position.x").editable);
  assert(!Get(fixtures, "transform.rotation.yaw").editable);
  const auto one = Inspect(scene, std::span(&first, 1), access);
  assert(Get(one, "electrical.power").availability == Availability::Missing);
  f1.SetSourcePlanningPower(0);
  const auto zero = Inspect(scene, std::span(&first, 1), access);
  assert(std::get<double>(Get(zero, "electrical.power").value) == 0);
  assert(!Get(zero, "electrical.power").editable);
  assert(Get(one, "dmx.footprint").availability == Availability::Unavailable);
  assert(Get(one, "fixture.focus.reference").availability == Availability::Unassigned);
  f1.focus = "missing-focus";
  const auto unresolvedFocus = Inspect(scene, std::span(&first, 1), access);
  assert(Get(unresolvedFocus, "fixture.focus.reference").availability == Availability::Missing);
  assert(Get(unresolvedFocus, "fixture.focus.reference").detail == "missing-focus");
  f1.focus.clear();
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
    assert(field.descriptor->id != "object.unit_number" && !field.descriptor->id.starts_with("fixture."));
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
  assert(!Get(protectedSheet, "fixture.function").editable);
  const query::PropertyEdit batch[] = {{first, "object.name", std::string("Name")},
                                       {second, "object.name", std::string("Name")}};
  int history = 0;
  const auto snapshot = [&] { ++history; };
  assert(query::ApplyPropertyEdits(scene, batch, std::cref(restricted), snapshot).status == query::PropertyStatus::AccessDenied);
  assert(history == 0 && f2.instanceName != "Name");
  assert(query::ApplyPropertyEdits(scene, std::span(batch).subspan(1), std::cref(restricted), snapshot).nameChanged);

  const ObjectReference pair[] = {first, second};
  const auto *x = query::FindProperty("transform.position.x");
  const auto *yaw = query::FindProperty("transform.rotation.yaw");
  const auto previous = f1.transform.o;
  const auto step = StepTransform(scene, pair, *x, 3.048);
  assert(step.size() == 2 && StepTransform(scene, pair, *yaw, 1.0).empty());
  const auto historyBeforeStep = history;
  assert(query::ApplyPropertyEdits(scene, step, std::cref(restricted), snapshot).status == query::PropertyStatus::AccessDenied);
  assert(history == historyBeforeStep && f1.transform.o == previous && f2.transform.o[0] == 0.0f);
  assert(query::ApplyPropertyEdits(scene, step, std::cref(access), snapshot).worldTransformChanged);
  assert(history == historyBeforeStep + 1);
  assert(f1.transform.o[0] == static_cast<float>(double(previous[0]) + 3.048) && f2.transform.o[0] == 3.048f);
  assert(f1.transform.o[1] == previous[1] && f1.transform.o[2] == previous[2]);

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
  assert(f1.transform.o[0] == static_cast<float>(double(previous[0]) + 3.048) && f1.parentGroupUuid == group.uuid);
  const auto wrapped = StepTransform(scene, std::span(&first, 1), *yaw, 91.0);
  assert(wrapped.size() == 1 && std::abs(std::get<double>(wrapped.front().value) + 179.0) < 1e-5);
  const auto *pitch = query::FindProperty("transform.rotation.pitch");
  const auto clamped = StepTransform(scene, std::span(&first, 1), *pitch, 100.0);
  assert(clamped.size() == 1 && std::get<double>(clamped.front().value) == 90.0);
  assert(organization::Assign(scene, {query::OrganizationKind::Position, right}, std::span(&first, 1), snapshot).status == organization::Status::Changed);
  assert(f1.position == right);
  assert(organization::Assign(scene, {query::OrganizationKind::Class, ""}, std::span(&first, 1), snapshot).status == organization::Status::Changed);
  assert(f1.classing.empty());
}

void CheckValueEdits() {
  MvrScene scene;
  auto &root = layerdomain::EnsureDefaultLayer(scene);
  const auto rootId = root.uuid;
  scene.layers["raised"] = Layer{.uuid = "raised", .name = "Raised", .transform = MatrixUtils::Identity()};
  scene.layers.at("raised").transform.o[2] = 100.0f;
  for (const auto *id : {"source", "same", "other-mode", "unrelated"}) {
    auto &fixture = scene.fixtures[id];
    fixture.uuid = id;
    fixture.layerUuid = rootId;
    fixture.transform = MatrixUtils::Identity();
    fixture.typeName = "Spot";
    fixture.gdtfMode = "Standard";
  }
  auto &source = scene.fixtures.at("source");
  auto &same = scene.fixtures.at("same");
  auto &other = scene.fixtures.at("other-mode");
  auto &unrelated = scene.fixtures.at("unrelated");
  other.gdtfMode = "Extended";
  unrelated.typeName = "Wash";
  source.fixtureId = 24;
  source.fixtureIdText = "S-24";
  source.fixtureIdNumeric = 24;
  source.address = "3.20";
  same.classing = "protected";
  scene.classes["protected"].name = "Protected";
  const ObjectReference ref{ObjectKind::Fixture, source.uuid};
  scene_access::Index access(scene, {});
  const auto sheet = Inspect(scene, std::span(&ref, 1), access);
  assert(Get(sheet, "fixture.id").editable && Get(sheet, "object.unit_number").editable);
  assert(Get(sheet, "layer.reference").editable && !Get(sheet, "electrical.power").editable);

  int writes = 0;
  const auto snapshot = [&] { ++writes; };
  assert(EditUnitNumber(scene, access, ref, 0, snapshot));
  assert(source.identifierSource && source.identifierSource->unitNumberPresent);
  assert(fixture_identity::Resolve(source).text == "S-24");
  assert(std::get<std::string>(Get(sheet, "fixture.id_text").value) == "S-24");
  assert(std::get<std::int64_t>(Get(sheet, "fixture.id_numeric").value) == 24);
  assert(EditUnitNumber(scene, access, ref, 0, snapshot) && writes == 1);
  assert(EditUnitNumber(scene, access, ref, 42, snapshot) && source.unitNumber == 42);
  assert(EditFixtureId(scene, access, ref, 25, snapshot) && source.fixtureId == 25);
  assert(source.address == "3.20" && source.unitNumber == 42 && writes == 3);
  assert(fixture_identity::Resolve(source).numeric == 25);
  assert(fixture_identity::Resolve(source).text == "S-24");

  const auto weights = FixtureAttributeTargets(scene, ref, FixtureAttribute::Weight);
  const auto colors = FixtureAttributeTargets(scene, ref, FixtureAttribute::TypeColor);
  const auto filters = FixtureAttributeTargets(scene, ref, FixtureAttribute::ColorFilter);
  assert(weights.size() == 3 && colors.size() == 2 && filters.size() == 1);
  scene_access::Flags flags;
  flags.locked.insert({query::OrganizationKind::Class, "protected"});
  flags.locked.insert({query::OrganizationKind::Layer, "raised"});
  scene_access::Index restricted(scene, flags);
  assert(!ApplyFixtureAttribute(scene, restricted, weights, FixtureAttribute::Weight, 16.25, snapshot));
  assert(source.weightKg == 0.0f && same.weightKg == 0.0f && writes == 3);
  assert(!ApplyFixtureAttribute(scene, access, weights, FixtureAttribute::Weight, -1.0, snapshot));
  assert(ApplyFixtureAttribute(scene, access, weights, FixtureAttribute::Weight, 16.25, snapshot));
  assert(source.weightKg == 16.25f && other.weightKg == 16.25f && unrelated.weightKg == 0.0f);
  assert(ApplyFixtureAttribute(scene, access, weights, FixtureAttribute::Weight, 16.25, snapshot) && writes == 4);
  assert(!GetFixtureAttribute("electrical.power"));
  assert(!same.HasPlanningPower() && !unrelated.HasPlanningPower());
  assert(ApplyFixtureAttribute(scene, access, colors, FixtureAttribute::TypeColor, std::string("#3456AB"), snapshot));
  assert(same.visualColorHex == "#3456AB" && other.visualColorHex.empty());
  assert(ApplyFixtureAttribute(scene, access, filters, FixtureAttribute::ColorFilter, std::string("#FFC010"), snapshot));
  assert(source.mvrFixtureColorHex == "#FFC010" && same.mvrFixtureColorHex.empty());

  assert(!MoveToLayer(scene, restricted, flags, ref, "raised", snapshot));
  auto &parent = scene.groupObjects["parent"];
  parent.uuid = "parent";
  parent.layerUuid = rootId;
  parent.children.push_back({MvrNodeType::Fixture, source.uuid});
  source.parentGroupUuid = parent.uuid;
  source.transform.o[2] = 600.0f;
  const scene_access::Index grouped(scene, {});
  assert(MoveToLayer(scene, grouped, {}, ref, "raised", snapshot));
  assert(source.parentGroupUuid.empty() && parent.children.empty());
  assert(source.transform.o[2] == 600.0f && source.localTransform.o[2] == 500.0f);
  assert(source.layerUuid == "raised" && scene.layers.at("raised").childUUIDs == std::vector<std::string>{source.uuid});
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
void CheckEntityLayerBatch() {
  MvrScene scene;
  const auto layer = layerdomain::EnsureDefaultLayer(scene).uuid;
  scene.layers["raised"] = Layer{.uuid = "raised", .name = "Raised"};
  std::vector<ObjectReference> targets;
  for (const auto &id : {"point", "screen"}) {
    auto &node = scene.sceneObjects[id];
    node.uuid = id;
    node.layerUuid = layer;
    node.kind = node.uuid == "point" ? SceneObjectKind::FocusPoint : SceneObjectKind::VideoScreen;
    targets.push_back({ObjectKind::SceneObject, id});
  }
  int writes = 0;
  auto before = [&] { ++writes; };
  const scene_access::Index access(scene, {});
  targets.push_back({ObjectKind::SceneObject, "source-only"});
  assert(!MoveBatchToLayer(scene, access, {}, targets, "raised", before));
  assert(writes == 0 && scene.sceneObjects.at("point").layerUuid == layer);
  targets.pop_back();
  assert(MoveBatchToLayer(scene, access, {}, targets, "raised", before));
  assert(writes == 1 && scene.layers.at("raised").childUUIDs.size() == 2);
}

void CheckFocusIndexing() {
  for (const std::size_t count : {100, 1000, 10000}) {
    MvrScene scene;
    const auto layer = layerdomain::EnsureDefaultLayer(scene).uuid;
    auto &focus = scene.sceneObjects["focus"];
    focus.uuid = "focus";
    focus.kind = SceneObjectKind::FocusPoint;
    focus.layerUuid = layer;
    auto &video = scene.sceneObjects["video"];
    video.uuid = "video";
    video.kind = SceneObjectKind::VideoScreen;
    video.layerUuid = layer;
    video.video.emplace();
    for (std::size_t i = 0; i < count; ++i) {
      auto id = std::to_string(i);
      auto &fixture = scene.fixtures[id];
      fixture.uuid = id;
      fixture.layerUuid = layer;
      if (i % 2 == 0) fixture.focus = focus.uuid;
    }
    const scene_access::Index access(scene, {});
    const auto start = std::chrono::steady_clock::now();
    const auto links = organization::IndexFixtureFocus(scene);
    const ObjectReference point{ObjectKind::SceneObject, focus.uuid};
    const auto projection = Inspect(scene, std::span(&point, 1), access, {}, &links);
    assert(links.size() == 1 && links.at(focus.uuid).size() == count / 2);
    assert(std::get<std::int64_t>(Get(projection, "focus.link_count").value) ==
           static_cast<std::int64_t>(count / 2));
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    std::cout << "Focus index " << count << " fixture visits: " << elapsed.count() << " us\n";
  }
}
} // namespace

int main() {
  auto native = perastage::creation::Screen("video", "Video", {}, 2000, 1125, 50);
  screen::Sizes expected{2, 1.125, 0.05};
  for (size_t axis = 0; axis < expected.size(); ++axis) {
    expected[axis] += 0.125;
    const auto resized = screen::Resize(native, expected);
    assert(resized);
    native.geometries.front().localTransform = *resized;
    const auto measured = screen::Measure(native);
    assert(measured);
    for (size_t i = 0; i < expected.size(); ++i)
      assert(std::abs((*measured)[i] - expected[i]) < 1e-6);
  }

  SceneObject panel;
  panel.kind = SceneObjectKind::VideoScreen;
  panel.geometries.emplace_back("primitive:cube", Matrix{});
  panel.transform.u = {0, 2, 0};
  panel.transform.v = {-3, 0, 0};
  panel.transform.o = {9, 8, 7};
  auto &g = panel.geometries.front();
  g.localTransform.w = {0, 0, 1.23456f};
  auto sizes = screen::Measure(panel);
  assert(sizes && (*sizes)[0] == 2 && (*sizes)[2] == 3);
  assert(!screen::Resize(panel, *sizes));
  (*sizes)[0] = 5;
  auto changed = screen::Resize(panel, *sizes);
  assert(changed && changed->u[0] == 2.5f && changed->w == g.localTransform.w &&
         changed->v == g.localTransform.v && panel.transform.o[0] == 9);
  for (double invalid : {0.0, -1.0, 0.009, 1001.0, std::numeric_limits<double>::infinity()}) {
    (*sizes)[0] = invalid;
    assert(!screen::Resize(panel, *sizes));
  }
  g.sourceSymdefUuid = "symbol";
  assert(!screen::Measure(panel));
  g.sourceSymdefUuid.clear();
  panel.video.emplace().gdtfSpec = "model.gdtf";
  assert(!screen::Measure(panel));
  panel.video.reset();
  MvrScene scene;
  panel.uuid = "screen";
  panel.layerUuid = layerdomain::EnsureDefaultLayer(scene).uuid;
  scene.sceneObjects.emplace(panel.uuid, panel);
  scene_access::Flags flags;
  flags.locked.insert({query::OrganizationKind::Layer, panel.layerUuid});
  const scene_access::Index access(scene, flags);
  const ObjectReference target{ObjectKind::SceneObject, panel.uuid};
  assert(Inspect(scene, std::span(&target, 1), access).protectedCount == 1);
  panel.geometries.emplace_back("primitive:cube", Matrix{});
  assert(!screen::Measure(panel));
  panel.geometries.pop_back();
  panel.kind = SceneObjectKind::Projector;
  assert(!screen::Measure(panel));
  panel.kind = SceneObjectKind::VideoScreen;
  panel.transform.w = panel.transform.u;
  assert(!screen::Measure(panel));
  CheckProperties();
  CheckValueEdits();
  CheckScaling();
  CheckEntityLayerBatch();
  CheckFocusIndexing();
}
