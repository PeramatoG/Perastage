// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mvrscene.h"
#include "layer_identity.h"
#include "properties/scene_property_edits.h"
#include "tables/table_schema.h"

#include <array>
#include <cassert>
#include <chrono>
#include <iostream>
#include <limits>
#include <unordered_set>

using namespace perastage;
using namespace perastage::query;
using scene_identity::ObjectKind;
using scene_identity::ObjectReference;

namespace {
void CheckSchemas() {
  constexpr std::array<std::size_t, 10> sizes{27, 20, 20, 11, 5, 5, 5, 13, 19, 22};
  assert(tables::Registry().size() == sizes.size());
  std::unordered_set<std::string_view> tableIds;
  std::size_t i = 0;
  for (const auto &schema : tables::Registry()) {
    assert(tableIds.insert(schema.key).second);
    assert(tables::FindSchema(schema.key) == &schema);
    assert(schema.columns.size() == sizes[i++]);
    const auto defaults = tables::ResolvePresentation(schema);
    assert(defaults.size() == schema.columns.size());
    std::unordered_set<std::string_view> columnIds;
    for (std::size_t index = 0; index < defaults.size(); ++index) {
      const auto &column = *defaults[index].column;
      assert(columnIds.insert(column.id).second);
      assert(tables::FindModelColumn(schema, column.modelIndex) == &column);
      assert(defaults[index].width == column.width && defaults[index].visible == column.visible);
      if (schema.row == tables::Row::Dimension) {
        assert(column.source == tables::Source::Session);
        continue;
      }
      const auto *property = FindProperty(column.property);
      assert(property);
      if (column.property == "electrical.power") {
        assert(column.edit == tables::Edit::ReadOnly);
        assert(property->access == Access::ReadOnly && !property->multiEdit);
      }
      if (column.edit == tables::Edit::Direct) {
        assert(property->access == Access::Direct && property->multiEdit);
        assert(property->readSource == ReadSource::Scene);
      }
    }
  }
  const auto &fixtures = tables::GetSchema(tables::Id::Fixtures);
  for (const auto index : {25, 26}) {
    const auto &field = fixtures.columns[index];
    assert(!field.visible && field.edit == tables::Edit::ReadOnly);
    assert(std::string_view(field.label) == (index == 25 ? "FixtureID" : "FixtureIDNumeric"));
  }
  const auto &supports = tables::GetSchema(tables::Id::Supports);
  const std::array preferences{
      tables::ColumnPreference{"hoist.motor", false, 7000},
      tables::ColumnPreference{"missing", true, 123},
      tables::ColumnPreference{"support.id", true, -2},
      tables::ColumnPreference{"hoist.motor", true, 60}};
  const auto arranged = tables::ResolvePresentation(supports, preferences);
  assert(std::string_view(arranged[0].column->id) == "hoist.motor");
  assert(arranged[0].width == tables::kMaxWidth && !arranged[0].visible);
  assert(arranged[1].column->modelIndex == 0 && arranged[1].width == 70);
  assert(arranged[2].visible && arranged[2].column->modelIndex == 1);

  std::vector<tables::ColumnPreference> hidden;
  for (const auto &column : supports.columns)
    hidden.push_back({column.id, false, {}});
  const auto fallback = tables::ResolvePresentation(supports, hidden);
  assert(fallback.front().visible && fallback.front().column->modelIndex == 0);
  const tables::Column added{"test.column", "object.name", "Synthetic", 71, 80,
      tables::Sort::Default, tables::Suffix::None, tables::Role::Text,
      tables::Edit::ReadOnly, tables::Source::Property, false};
  std::vector<tables::Column> extended(supports.columns.begin(), supports.columns.end());
  extended.push_back(added);
  auto synthetic = supports;
  synthetic.columns = extended;
  const auto evolved = tables::ResolvePresentation(synthetic, preferences);
  assert(evolved.back().column->modelIndex == 71 && evolved.back().visible);
}

void CheckReadAndEdit() {
  MvrScene scene;
  scene.fixtures["fixture"].uuid = "fixture";
  scene.trusses["truss"].uuid = "truss";
  scene.supports["support"].uuid = "support";
  scene.sceneObjects["object"].uuid = "object";
  scene.fixtures["fixture"].transform.o = {123.456f, 18, 19};
  scene.fixtures["fixture"].transform.u = {2, 0, 0};
  scene.groupObjects["parent"].transform.o = {100, 5, 6};
  scene.fixtures["fixture"].parentGroupUuid = "parent";
  scene.layers["layer1"].name = "Duplicate";
  scene.layers["layer2"].name = "Duplicate";
  scene.positions["position1"] = "Same";
  scene.positions["position2"] = "Same";
  scene.fixtures["fixture"].layerUuid = "layer1";
  scene.supports["support"].layerUuid = "layer2";
  scene.fixtures["fixture"].position = "position1";
  scene.supports["support"].position = "position2";
  const ObjectReference fixture{ObjectKind::Fixture, "fixture"};
  const ObjectReference truss{ObjectKind::Truss, "truss"};
  const ObjectReference support{ObjectKind::Support, "support"};
  const ObjectReference object{ObjectKind::SceneObject, "object"};
  scene.trusses.at("truss").transform = {
      {0.0f, -2.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 4.0f}, {}};
  const auto yaw = ReadProperty(scene, truss, "transform.rotation.yaw");
  assert(yaw.status == PropertyStatus::Value);
  assert(std::get<double>(yaw.value) == -90.0);
  const auto layer = [&](const auto &row) {
    return std::get<ReferenceValue>(ReadProperty(scene, row, "layer.reference").value);
  };
  assert(layer(fixture).name == layer(support).name);
  assert(layer(fixture).reference != layer(support).reference);
  assert(std::get<ReferenceValue>(ReadProperty(scene, support, "position.reference").value)
             .reference.uuid == "position2");
  assert(std::get<ReferenceValue>(ReadProperty(scene, fixture, "group.reference").value)
             .reference.uuid == "parent");
  const OrganizationReference layer1{OrganizationKind::Layer, "layer1"};
  assert(std::get<std::string>(ReadProperty(scene, layer1, "layer.name").value) == "Duplicate");
  assert(ReadProperty(scene, layer1, "layer.color").status == PropertyStatus::Missing);
  assert(FindProperty("layer.visible")->readSource == ReadSource::Provider);
  assert(FindProperty("layer.editable")->readSource == ReadSource::Provider);
  assert(FindProperty("layer.active")->readSource == ReadSource::Provider);
  assert(ReadProperty(scene, layer1, "layer.active").status == PropertyStatus::Unsupported);
  assert(ReadProperty(scene, layer1, "layer.editable").status == PropertyStatus::Unsupported);
  assert(FindProperty("hoist.motor")->readSource == ReadSource::Provider);
  assert(ReadProperty(scene, support, "hoist.motor").status == PropertyStatus::Unsupported);
  scene.trusses["truss"].positionName = "Retained legacy position";
  const auto unresolved = ReadProperty(scene, truss, "position.reference");
  assert(unresolved.status == PropertyStatus::Missing);
  assert(std::holds_alternative<std::monostate>(unresolved.value));
  assert(unresolved.legacyLabel == "Retained legacy position");
  assert(ReadProperty(scene, object, "position.reference").status ==
         PropertyStatus::NotApplicable);
  assert(ReadProperty(scene, support, "support.id").status == PropertyStatus::Unsupported);
  assert(std::get<double>(ReadProperty(scene, support, "support.chain_length").value) == 0);
  assert(ReadProperty(scene, ObjectReference{ObjectKind::Support, "fixture"}, "object.name")
             .status == PropertyStatus::KindMismatch);
  assert(ReadProperty(scene, fixture, "bad").status == PropertyStatus::UnknownProperty);
  assert(ReadProperty(scene, OrganizationReference{OrganizationKind::Layer, "layer1"},
                      "layer.visible").status == PropertyStatus::Unsupported);
  assert(scene.fixtures.at("fixture").positionName.empty());
  int undoCount = 0;
  const auto undo = [&] { ++undoCount; };
  const std::array failing{PropertyEdit{fixture, "object.name", std::string("Changed")},
                          PropertyEdit{object, "transform.position.z",
                                       std::numeric_limits<double>::infinity()}};
  assert(ApplyPropertyEdits(scene, failing, StandalonePropertyDocument{}, undo).rejectedEdit == 1);
  assert(scene.fixtures.at("fixture").instanceName.empty() && undoCount == 0);
  const ObjectReference removed{ObjectKind::Fixture, "removed"};
  const std::array stale{failing.front(), PropertyEdit{removed, "object.name", std::string("Stale")}};
  assert(ApplyPropertyEdits(scene, stale, StandalonePropertyDocument{}, undo).status == PropertyStatus::EntityNotFound);
  const std::array duplicate{failing.front(), failing.front()};
  assert(ApplyPropertyEdits(scene, duplicate, StandalonePropertyDocument{}, undo).status == PropertyStatus::Invalid);
  assert(scene.fixtures.at("fixture").instanceName.empty() && undoCount == 0);
  const std::array powerBatch{
      failing.front(), PropertyEdit{fixture, "electrical.power", 500.0}};
  const auto rejected = ApplyPropertyEdits(scene, powerBatch, StandalonePropertyDocument{}, undo);
  assert(rejected.status == PropertyStatus::Unsupported && undoCount == 0);
  assert(scene.fixtures.at("fixture").instanceName.empty() && !scene.fixtures.at("fixture").HasPlanningPower());
  const std::array valid{PropertyEdit{fixture, "transform.position.x", 601.125},
      PropertyEdit{truss, "object.name", std::string("Truss")},
      PropertyEdit{support, "object.name", std::string("Support")},
      PropertyEdit{object, "transform.position.z", 42.0}};
  const auto result = ApplyPropertyEdits(scene, valid, StandalonePropertyDocument{}, undo);
  assert(undoCount == 1 && result.affected.size() == 4);
  assert(result.nameChanged && result.worldTransformChanged);
  assert(scene.fixtures.at("fixture").transform.u[0] == 2);
  assert(scene.fixtures.at("fixture").transform.o == (std::array{601.125f, 18.f, 19.f}));
  assert(scene.fixtures.at("fixture").localTransform.o == (std::array{501.125f, 13.f, 13.f}));
  assert(scene.fixtures.at("fixture").parentGroupUuid == "parent");
  assert(scene.groupObjects.at("parent").transform.o == (std::array{100.f, 5.f, 6.f}));
  assert(ApplyPropertyEdits(scene, valid, StandalonePropertyDocument{}, undo).affected.empty() && undoCount == 1);
  const auto classification = scene.supports.at("support").hoistFunction;
  const std::array purposes{PropertyEdit{support, "support.type", std::string(" ++2 ")},
                            PropertyEdit{truss, "truss.function", std::string("Roof")}};
  assert(ApplyPropertyEdits(scene, purposes, StandalonePropertyDocument{}, undo).affected.size() == 2);
  assert(scene.supports.at("support").function == " ++2 " &&
         scene.supports.at("support").hoistFunction == classification);
  assert(scene.trusses.at("truss").function == "Roof" && undoCount == 2);

  scene.sceneObjects["object"].kind = SceneObjectKind::FocusPoint;
  scene.sceneObjects["video"].kind = SceneObjectKind::Projector;
  scene.sceneObjects["video"].uuid = "video";
  const ObjectReference video{ObjectKind::SceneObject, "video"};
  std::array rotations{PropertyEdit{object, "transform.rotation.pitch", 30.0},
                       PropertyEdit{video, "transform.rotation.pitch", 91.0}};
  const auto before = scene.sceneObjects.at("object").transform;
  assert(ApplyPropertyEdits(scene, rotations, StandalonePropertyDocument{}, undo).status == PropertyStatus::Invalid);
  assert(scene.sceneObjects.at("object").transform.u == before.u && undoCount == 2);
  rotations[1].value = -30.0;
  assert(ApplyPropertyEdits(scene, rotations, StandalonePropertyDocument{}, undo).affected.size() == 2);
  assert(undoCount == 3);
  const PropertyEdit retained{{ObjectKind::SceneObject, "retained"}, "object.name", std::string("Forbidden")};
  assert(ApplyPropertyEdits(scene, std::span(&retained, 1), StandalonePropertyDocument{}, undo).status ==
         PropertyStatus::EntityNotFound);
  assert(!scene.sceneObjects.contains("retained") && undoCount == 3);
}

void CheckProtectedPropertyBatch() {
  MvrScene scene;
  const auto layer = layerdomain::EnsureDefaultLayer(scene).uuid;
  scene.classes["locked-class"] = {};
  scene.fixtures["unlocked"] = {.uuid = "unlocked", .layerUuid = layer};
  scene.fixtures["locked"] = {
      .uuid = "locked", .classing = "locked-class", .layerUuid = layer};
  const scene_access::OrganizationReference scope{OrganizationKind::Class, "locked-class"};
  scene_access::Flags flags;
  flags.locked.insert(scope);
  const scene_access::Index protectedProject(scene, flags);
  const std::array batch{
      PropertyEdit{{ObjectKind::Fixture, "unlocked"}, "object.name", std::string("First")},
      PropertyEdit{{ObjectKind::Fixture, "locked"}, "transform.position.x", 123.45}};
  int undoCount = 0;
  const auto snapshot = [&] { ++undoCount; };
  const std::array purposes{
      PropertyEdit{{ObjectKind::Fixture, "unlocked"}, "fixture.function", std::string("Key")},
      PropertyEdit{{ObjectKind::Fixture, "locked"}, "fixture.function", std::string("Fill")}};
  assert(ApplyPropertyEdits(scene, purposes, std::cref(protectedProject), snapshot).status == PropertyStatus::AccessDenied);
  assert(scene.fixtures.at("unlocked").function.empty() && undoCount == 0);
  assert(ApplyPropertyEdits(scene, purposes, StandalonePropertyDocument{}, snapshot).affected.size() == 2);
  assert(scene.fixtures.at("locked").function == "Fill" && undoCount == 1);
  assert(ApplyPropertyEdits(scene, purposes, StandalonePropertyDocument{}, snapshot).affected.empty());
  assert(undoCount == 1);
  undoCount = 0;
  const auto rejection = ApplyPropertyEdits(scene, batch, std::cref(protectedProject), snapshot);
  assert(rejection.status == PropertyStatus::AccessDenied);
  assert(rejection.rejectedEdit == 1 && rejection.accessRejection->scope == scope);
  assert(rejection.accessRejection->reason == scene_access::Denial::Locked);
  assert(rejection.affected.empty() && undoCount == 0);
  assert(scene.fixtures.at("unlocked").instanceName.empty());
  assert(scene.fixtures.at("locked").transform.o[0] == 0.0f);

  flags.hidden = std::move(flags.locked);
  flags.locked.clear();
  const scene_access::Index hiddenProject(scene, flags);
  const auto accepted = ApplyPropertyEdits(scene, batch, std::cref(hiddenProject), snapshot);
  assert(accepted.status == PropertyStatus::Value);
  assert(undoCount == 1 && accepted.affected.size() == 2);
  assert(scene.fixtures.at("unlocked").instanceName == "First");
  assert(scene.fixtures.at("locked").transform.o[0] == 123.45f);
}

void CheckProjectionScale() {
  Fixture fixture;
  fixture.instanceName = "Fixture";
  fixture.transform.o = {1.125f, 2.25f, 3.5f};
  for (std::size_t count : {100, 1000, 10000}) {
    const std::vector<Fixture> rows(count, fixture);
    std::size_t projections = 0;
    double total = 0;
    const auto start = std::chrono::steady_clock::now();
    for (const auto &row : rows) {
      const auto projected = ProjectRow(row);
      assert(projected.name == "Fixture");
      assert(&projected.worldTransform == &row.transform);
      total += projected.worldTransform.o[0];
      ++projections;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - start);
    assert(projections == count && total == count * 1.125);
    std::cout << count << " row projections: " << elapsed.count() << " us\n";
  }
}
} // namespace

int main() {
  CheckSchemas();
  CheckReadAndEdit();
  CheckProjectionScale();
  CheckProtectedPropertyBatch();
}
