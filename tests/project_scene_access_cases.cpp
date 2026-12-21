// This file is part of Perastage. License: GPL-3.0-or-later.
#include "dimension_project.h"
#include "dimension_properties.h"
#include "configmanager.h"
#include "fixture_replacement_target.h"
#include "creation_layer.h"
#include "filesystem_path_utils.h"
#include "layer_identity.h"
#include "layer_service.h"
#include "object_properties_preferences.h"
#include "organization/scene_access_persistence.h"
#include "organization/scene_motion_preview.h"
#include "support/gdtf_test_fixture_builder.h"
#include "support/zip_test_utils.h"
#include "uuidutils.h"

#include <cassert>
#include <filesystem>

int RunProjectSceneAccessCases() {
  namespace access = perastage::scene_access;
  namespace fs = std::filesystem;
  const auto dir = fs::temp_directory_path() / ("perastage-access-" + GenerateUuid());
  fs::create_directories(dir);
  const auto gdtf = dir / "Fixture.gdtf";
  const auto path = dir / "Access.pstg";
  tests::gdtf::BuildMinimalValidFixture().WithDmxMode("Mode", "Base").WriteArchive(gdtf);
  auto &cfg = ConfigManager::Get();
  cfg.Reset();
  const auto layer = layerdomain::DefaultLayerUuid();
  const auto fixtureUuid = GenerateUuid();
  Fixture fixture;
  fixture.uuid = fixtureUuid;
  fixture.instanceName = "Access test fixture";
  fixture.fixtureId = 1;
  fixture.layerUuid = layer;
  fixture.gdtfSpec = PathUtils::PathToUtf8(gdtf);
  fixture.gdtfMode = "Mode";
  cfg.GetScene().fixtures.emplace(fixtureUuid, fixture);
  cfg.MarkDirty();
  cfg.MarkSaved();
  const auto savedRender = cfg.GetRenderRevision();
  const std::string objectPane = "name=ObjectProperties;floatx=99;";
  cfg.SetValue(object_properties_preferences::kVisible, "1");
  cfg.SetValue(object_properties_preferences::kPaneLayout, objectPane);
  cfg.SetValue(object_properties_preferences::kCollapsed, "transform 1");
  assert(cfg.GetRenderRevision() == savedRender && !cfg.IsDirty());
  cfg.SetSelectedFixtures({fixtureUuid});
  const gui::FixtureReplacementTarget pending(cfg);
  assert(pending.Current(cfg, {fixtureUuid}));
  cfg.SetSelectedFixtures({});
  cfg.SetSelectedFixtures({fixtureUuid});
  assert(!pending.Current(cfg, {fixtureUuid}));
  const gui::FixtureReplacementTarget beforeLock(cfg);
  const scene_grouping::SceneTransformTarget dragTarget{MvrNodeType::Fixture, fixtureUuid};
  const auto drag = std::span(&dragTarget, 1);
  assert(cfg.CanTransformSceneTargets(drag, true));

  const auto initialRevision = cfg.GetRenderRevision();
  std::size_t notices = 0;
  const auto listener = cfg.SubscribeChanges([&](ConfigManager::Change change) {
    notices += change == ConfigManager::Change::SceneAccess;
  });
  const access::OrganizationReference target{access::OrganizationKind::Layer, layer};
  assert(cfg.SetSceneAccess(target, access::Action::Hide) == access::ChangeResult::Changed);
  assert(cfg.IsDirty() && cfg.GetRenderRevision() == initialRevision && notices == 1);
  assert(cfg.GetSelectedFixtures().empty());
  assert(!cfg.CanTransformSceneTargets(drag, true));
  assert(cfg.CanTransformSceneTargets(drag, false));
  auto hidden = cfg.GetSceneVisibility();
  assert(hidden && hidden->Contains(MvrNodeType::Fixture, fixtureUuid));
  assert(cfg.GetSceneVisibility() == hidden);
  assert(cfg.SetSceneAccess(target, access::Action::Hide) == access::ChangeResult::Unchanged);
  assert(notices == 1);
  assert(!cfg.Undo().empty() && cfg.GetSelectedFixtures() == std::vector<std::string>{fixtureUuid});
  assert(cfg.GetHiddenLayers().empty() && !cfg.CanUndo());
  assert(!cfg.Redo().empty() && cfg.GetHiddenLayers().contains(layer));
  hidden = cfg.GetSceneVisibility();
  assert(cfg.SetSceneAccess(target, access::Action::Lock) == access::ChangeResult::Changed);
  assert(cfg.GetSceneAccessFlags().locked.contains(target));
  assert(cfg.GetSceneVisibility() == hidden);
  assert(cfg.SetSceneAccess(target, access::Action::Show) == access::ChangeResult::Changed);
  cfg.SetSelectedFixtures({fixtureUuid});
  assert(!cfg.CanTransformSceneTargets(drag, true));
  assert(!cfg.CanTransformSceneTargets(drag, false));
  assert(!beforeLock.Current(cfg, {fixtureUuid}));
  assert(!gui::FixtureReplacementTarget(cfg).Current(cfg, {fixtureUuid}));
  assert(cfg.GetSelectedFixtures() == std::vector<std::string>{fixtureUuid});
  assert(cfg.SetSceneAccess(target, access::Action::Unlock) == access::ChangeResult::Changed);
  assert(cfg.CanTransformSceneTargets(drag, true));
  assert(!cfg.Undo().empty() && !cfg.CanTransformSceneTargets(drag, true));
  assert(!cfg.Undo().empty() && cfg.GetHiddenLayers().contains(layer));

  dimensions::Document drawing;
  dimensions::LinearDimension dimension;
  dimension.layerUuid = layerdomain::DefaultLayerUuid();
  dimension.id = "8cf8a85f-6a94-47ec-85c3-b334643b72de";
  dimension.second = {5.123456789, 0.0, 0.0};
  drawing.records.push_back(dimension);
  drawing.retained.push_back({{"id", "future-record"}, {"type", "unsupported"}});
  const auto drawingMetadata = dimensions::Write(drawing);
  const auto geometryRevision = cfg.GetRenderRevision();
  assert(cfg.CommitDimensionMutation({}, drawingMetadata, "Create dimension"));
  assert(cfg.GetRenderRevision() == geometryRevision);
  assert(!cfg.CommitDimensionMutation({}, drawingMetadata, "Stale edit"));
  assert(!cfg.CommitDimensionMutation(drawingMetadata, drawingMetadata, "No-op"));
  assert(cfg.Undo() == "Create dimension" && !cfg.HasKey(dimensions::kProjectKey));
  assert(cfg.Redo() == "Create dimension" && cfg.GetValue(dimensions::kProjectKey) == drawingMetadata);

  auto edited = drawing;
  edited.records.front().second[0] += 1;
  edited.records.front().offset = -0.75;
  edited.records.front().precision = 4;
  const auto editedMetadata = dimensions::Write(edited);
  assert(cfg.CommitDimensionMutation(drawingMetadata, editedMetadata, "Edit dimension"));
  auto deleted = edited;
  deleted.records.clear();
  const auto deletedMetadata = dimensions::Write(deleted);
  assert(cfg.CommitDimensionMutation(editedMetadata, deletedMetadata, "Delete dimension"));
  assert(dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records.empty());
  assert(cfg.Undo() == "Delete dimension");
  assert(cfg.GetValue(dimensions::kProjectKey) == editedMetadata);
  assert(cfg.Undo() == "Edit dimension");
  assert(cfg.GetValue(dimensions::kProjectKey) == drawingMetadata);

  cfg.SetValue("ui_recent_files", R"(["private.pstg"])");
  cfg.SetValue("viewer2d_invert_pan_vertical", "1");
  assert(cfg.SaveProject(PathUtils::PathToUtf8(path)));
  assert(tests::zip::ReadEntry(path, "scene.mvr", nullptr));
  std::string configBytes;
  assert(tests::zip::ReadEntry(path, "config.json", &configBytes));
  assert(configBytes.find("ui_recent_files") == std::string::npos);
  assert(configBytes.find("viewer2d_invert_pan_vertical") == std::string::npos);
  assert(configBytes.find("ui_object_properties_") == std::string::npos);
  cfg.Reset();
  assert(cfg.GetHiddenLayers().empty() && cfg.GetSceneAccessFlags().locked.empty());
  assert(cfg.GetValue(object_properties_preferences::kPaneLayout) == objectPane);
  assert(!cfg.HasKey(dimensions::kProjectKey));
  assert(cfg.LoadProject(PathUtils::PathToUtf8(path)));
  assert(!pending.Current(cfg, {fixtureUuid}));
  assert(cfg.GetValue("ui_recent_files") == R"(["private.pstg"])");
  assert(cfg.GetValue("viewer2d_invert_pan_vertical") == "1");
  const auto reopened = dimensions::Read(cfg.GetValue(dimensions::kProjectKey));
  assert(reopened.records == drawing.records && reopened.retained == drawing.retained);
  assert(!cfg.LoadProject(PathUtils::PathToUtf8(path.parent_path() / "missing.pstg")));
  assert(cfg.GetValue(dimensions::kProjectKey) == drawingMetadata);
  assert(cfg.GetValue(object_properties_preferences::kVisible) == "1");
  assert(cfg.GetValue(object_properties_preferences::kPaneLayout) == objectPane);
  assert(cfg.GetValue(object_properties_preferences::kCollapsed) == "transform 1");
  assert(cfg.GetScene().fixtures.contains(fixtureUuid));
  assert(cfg.GetSceneAccessFlags().locked.contains(target));
  assert(cfg.GetHiddenLayers().contains(layer));

  const std::array selectedDimension{dimension.id};
  cfg.SetSelectedDimensions({dimension.id});
  assert(cfg.GetSelectedDimensions() == std::vector<std::string>{dimension.id});
  assert(cfg.GetOrderedSelection().empty());
  const auto changeDistance = [](auto &annotation) { return dimensions::SetDistance(annotation, 12); };
  assert(!dimensions::EditProject(cfg, selectedDimension, changeDistance));
  assert(cfg.GetValue(dimensions::kProjectKey) == drawingMetadata);

  cfg.SetHiddenFixtureTypes({"Fixture type filter"});
  assert(cfg.SetSceneAccess(access::EntireScene{}, access::Action::Show) == access::ChangeResult::Changed);
  assert(cfg.GetHiddenLayers().empty() && cfg.GetHiddenFixtureTypes().empty());
  assert(cfg.GetSceneAccessFlags().locked.contains(target));
  assert(!cfg.Undo().empty() && cfg.GetHiddenLayers().contains(layer));
  assert(cfg.GetHiddenFixtureTypes().contains("Fixture type filter"));
  cfg.UnsubscribeChanges(listener);
  cfg.Reset();

  cfg.GetScene().fixtures.emplace(fixtureUuid, fixture);
  cfg.MarkDirty();
  cfg.MarkSaved();
  scene_motion::Preview preview;
  const std::vector<scene_grouping::SceneTransformTarget> movement{{MvrNodeType::Fixture, fixtureUuid}};
  preview.Capture(cfg.GetScene(), movement);
  auto &moved = cfg.GetScene().fixtures.at(fixtureUuid);
  moved.transform.o = {125.0f, 35.0f, 0.0f};
  moved.localTransform.o = moved.transform.o;
  moved.hasLocalTransform = true;
  preview.Record(cfg.GetScene());
  cfg.OwnScenePreview(&preview, [&] { preview.Restore(cfg.GetScene()); });
  moved.instanceName = "Independent change";
  assert(cfg.SetSceneAccess(target, access::Action::Lock) == access::ChangeResult::Changed);
  assert(moved.transform.o == fixture.transform.o && moved.localTransform.o == fixture.localTransform.o);
  assert(moved.hasLocalTransform == fixture.hasLocalTransform && moved.instanceName == "Independent change");
  assert(!cfg.Undo().empty() && !cfg.CanUndo());
  assert(cfg.GetScene().fixtures.at(fixtureUuid).transform.o == fixture.transform.o);

  scene_motion::Preview confirmed;
  cfg.SetSelectedFixtures({fixtureUuid});
  confirmed.Capture(cfg.GetScene(), movement);
  cfg.GetScene().fixtures.at(fixtureUuid).transform.o[0] = 50.125f;
  confirmed.Record(cfg.GetScene());
  auto before = cfg.GetScene();
  confirmed.Restore(before);
  cfg.PushUndoSnapshot(before, cfg.CaptureSceneSelection(), {}, "test drag");
  assert(cfg.Undo() == "test drag" && !cfg.CanUndo());
  assert(cfg.GetScene().fixtures.at(fixtureUuid).transform.o == fixture.transform.o);
  assert(cfg.Redo() == "test drag");
  assert(cfg.GetScene().fixtures.at(fixtureUuid).transform.o[0] == 50.125f);
  assert(cfg.GetSelectedFixtures() == std::vector<std::string>{fixtureUuid});
  assert(cfg.Undo() == "test drag");

  const auto groupUuid = GenerateUuid();
  const auto siblingUuid = GenerateUuid();
  auto &group = cfg.GetScene().groupObjects[groupUuid];
  group.uuid = groupUuid;
  group.children = {{MvrNodeType::Fixture, fixtureUuid}};
  auto &child = cfg.GetScene().fixtures.at(fixtureUuid);
  child.parentGroupUuid = groupUuid;
  child.hasLocalTransform = true;
  const auto originalLocal = child.localTransform;
  scene_motion::Preview attachment;
  attachment.CaptureParent(cfg.GetScene(), dragTarget);
  assert(scene_grouping::DetachChildFromGroup(cfg.GetScene(), dragTarget));
  attachment.Record(cfg.GetScene());
  auto &sibling = cfg.GetScene().fixtures[siblingUuid];
  sibling.uuid = siblingUuid;
  sibling.parentGroupUuid = groupUuid;
  group.children.push_back({MvrNodeType::Fixture, siblingUuid});
  assert(!attachment.StillOwned(cfg.GetScene()));
  attachment.Restore(cfg.GetScene());
  assert(group.children.size() == 2 && group.children[0].uuid == siblingUuid);
  assert(group.children[1].uuid == fixtureUuid && child.parentGroupUuid == groupUuid);
  assert(child.hasLocalTransform && child.localTransform.o == originalLocal.o);
  cfg.GetScene().groupObjects.clear();
  cfg.GetScene().fixtures.erase(siblingUuid);
  child.parentGroupUuid.clear();

  cfg.OwnScenePreview(&preview, [&] { cfg.GetScene().fixtures.erase(fixtureUuid); }, movement);
  assert(!cfg.CanTransformSceneTargets(movement, false));
  assert(cfg.CanTransformSceneTargets(movement, true));
  assert(cfg.SaveProject(PathUtils::PathToUtf8(dir / "CommittedOnly.pstg")));
  assert(!cfg.GetScene().fixtures.contains(fixtureUuid) && !cfg.CanUndo());
  const auto epoch = cfg.GetSceneEpoch();
  cfg.Reset();
  assert(cfg.GetSceneEpoch() != epoch);
  const auto annotationLayer = layerdomain::CreateLayer(cfg, "Technical");
  assert(annotationLayer.status == layerdomain::LayerStatus::Success);
  auto removedLayer = cfg.GetScene().layers.extract(annotationLayer.layerUuid);
  assert(cfg.GetCurrentLayer() == layerdomain::DefaultLayerUuid());
  cfg.GetScene().layers.insert(std::move(removedLayer));
  const access::OrganizationReference fallback{access::OrganizationKind::Layer, layerdomain::DefaultLayerUuid()};
  cfg.SetCurrentLayer(fallback.uuid);
  assert(cfg.SetSceneAccess(fallback, access::Action::Lock) == access::ChangeResult::Changed);
  assert(cfg.GetCurrentLayer() == fallback.uuid && layerdomain::CreationLayer(cfg).empty());
  assert(cfg.SetSceneAccess(fallback, access::Action::Unlock) == access::ChangeResult::Changed);
  {
    namespace field = dimensions::fields;
    using gui::dimension_properties::Apply;
    auto batch = drawing;
    auto vertical = dimension;
    vertical.id = "de74b543-e8b7-4e56-84ba-e8020d32d65c";
    vertical.kind = dimensions::Kind::Vertical;
    vertical.second = {1, -3, 0};
    batch.records.push_back(vertical);
    const std::array ids{dimension.id, vertical.id};
    assert(cfg.CommitDimensionMutation({}, dimensions::Write(batch), "Add dimensions"));
    cfg.SetValue("ui_distance_unit_system", "metric");
    assert(Apply(cfg, ids, field::Distance, wxString("4")));
    auto read = [&] { return dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records; };
    const auto moved = read();
    assert(std::abs(moved[0].second[0] - 4.0) < 1e-8);
    assert(moved[1].second[1] == -4 && moved[1].second[0] == 1);
    assert(cfg.Undo() == "Edit dimensions" && read() == batch.records);
    assert(cfg.Redo() == "Edit dimensions" && read() == moved);
    assert(!Apply(cfg, ids, field::Precision, wxString("1 thru 7")) && read() == moved);
    assert(Apply(cfg, ids, field::LineColor, wxColour(3, 7, 11)));
    assert(Apply(cfg, ids, field::Visible, false));
    assert(Apply(cfg, ids, field::Alignment, gui::properties::Choice{{}, 1}));
    assert(Apply(cfg, ids, field::Font, gui::properties::Font{"TestFamily", false, false}));
    assert(Apply(cfg, ids, field::TextSize, 17.0));
    assert(Apply(cfg, ids, field::TextColor, wxColour(21, 22, 23)));
    const auto styled = read();
    auto overrideUnits = styled.front();
    overrideUnits.units = dimensions::Units::Imperial;
    const auto metric = gui::dimension_properties::CellText(cfg, overrideUnits, field::Distance);
    assert(metric.Find("m") == wxNOT_FOUND && metric.Find("ft") == wxNOT_FOUND);
    cfg.SetValue("ui_distance_unit_system", "imperial");
    const auto imperial = gui::dimension_properties::CellText(cfg, overrideUnits, field::Distance);
    assert(imperial != metric && imperial.Find("ft") == wxNOT_FOUND);
    cfg.SetValue("ui_distance_unit_system", "metric");
    cfg.SetSelectedDimensions({dimension.id});
    const auto sheet = gui::dimension_properties::Read(cfg, cfg.GetSelectedDimensions());
    assert(!sheet.sections.empty());
    cfg.SetSelectedDimensions({});
    for (const auto &d : styled) {
      assert(d.font == "TestFamily" && d.textSize == 17);
      assert((d.textColor == dimensions::Color{21, 22, 23}));
      assert(!d.visible && d.textAlignment == dimensions::TextAlignment::Start);
      assert((d.lineColor == dimensions::Color{3, 7, 11}));
    }
    const access::OrganizationReference targetLayer{access::OrganizationKind::Layer, annotationLayer.layerUuid};
    cfg.SetCurrentLayer(annotationLayer.layerUuid);
    assert(layerdomain::CreationLayer(cfg) == annotationLayer.layerUuid);
    assert(cfg.SetSceneAccess(targetLayer, access::Action::Lock) == access::ChangeResult::Changed);
    assert(cfg.GetCurrentLayer() == layerdomain::DefaultLayerUuid());
    assert(!Apply(cfg, ids, field::Layer, gui::properties::ReferenceSelection{annotationLayer.layerUuid}));
    assert(read() == styled);
    assert(cfg.SetSceneAccess(targetLayer, access::Action::Unlock) == access::ChangeResult::Changed);
    assert(Apply(cfg, std::span(&vertical.id, 1), field::Layer, gui::properties::ReferenceSelection{annotationLayer.layerUuid}));
    assert(cfg.SetSceneAccess(targetLayer, access::Action::Lock) == access::ChangeResult::Changed);
    const auto locked = read();
    assert(!Apply(cfg, ids, field::Name, wxString("blocked")) && read() == locked);
    assert(cfg.SetSceneAccess(targetLayer, access::Action::Unlock) == access::ChangeResult::Changed);
    assert(cfg.CommitDimensionMutation(cfg.GetValue(dimensions::kProjectKey), {}, "Remove dimensions"));
  }
  auto legacy = nlohmann::json::parse(drawingMetadata);
  legacy["version"] = 1;
  legacy["records"][0].erase("layerUuid");
  assert(cfg.CommitDimensionMutation({}, legacy.dump(), "Import legacy drawing"));
  const auto legacyPath = dir / "LegacyDimensions.pstg";
  assert(cfg.SaveProject(PathUtils::PathToUtf8(legacyPath)));
  assert(cfg.LoadProject(PathUtils::PathToUtf8(legacyPath)));
  assert(!cfg.IsDirty());
  const auto restored = dimensions::Read(cfg.GetValue(dimensions::kProjectKey));
  assert(restored.records == drawing.records && restored.retained == drawing.retained);
  assert(dimensions::EditProject(cfg, selectedDimension, [&](auto &record) {
    record.layerUuid = annotationLayer.layerUuid;
    return true;
  }));
  const auto assigned = dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records.front();
  assert(assigned.first == dimension.first && assigned.second == dimension.second);
  const access::OrganizationReference newLayer{access::OrganizationKind::Layer, annotationLayer.layerUuid};
  assert(cfg.SetSceneAccess(newLayer, access::Action::Hide) == access::ChangeResult::Changed);
  assert(dimensions::LayerHidden(cfg.GetScene(), assigned, cfg.GetHiddenLayers()));
  assert(!dimensions::EditProject(cfg, selectedDimension, changeDistance));
  assert(cfg.SetSceneAccess(newLayer, access::Action::Show) == access::ChangeResult::Changed);
  assert(cfg.SetSceneAccess(newLayer, access::Action::Lock) == access::ChangeResult::Changed);
  assert(!dimensions::Editable(cfg, assigned));
  assert(!dimensions::DeleteProject(cfg, selectedDimension));
  assert(cfg.SetSceneAccess(newLayer, access::Action::Unlock) == access::ChangeResult::Changed);
  assert(layerdomain::DeleteLayer(cfg, annotationLayer.layerUuid).status == layerdomain::LayerStatus::Success);
  assert(dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records.empty());
  assert(cfg.Undo() == "delete layer");
  assert(dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records == std::vector{assigned});
  assert(layerdomain::FindLayer(cfg.GetScene(), annotationLayer.layerUuid));
  assert(cfg.Redo() == "delete layer");
  assert(dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).retained == drawing.retained);
  cfg.Reset();
  fs::remove_all(dir);
  return 0;
}
