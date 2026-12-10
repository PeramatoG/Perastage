// This file is part of Perastage. License: GPL-3.0-or-later.
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "layer_identity.h"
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
  assert(cfg.GetSelectedFixtures() == std::vector<std::string>{fixtureUuid});
  assert(cfg.SetSceneAccess(target, access::Action::Unlock) == access::ChangeResult::Changed);
  assert(cfg.CanTransformSceneTargets(drag, true));
  assert(!cfg.Undo().empty() && !cfg.CanTransformSceneTargets(drag, true));
  assert(!cfg.Undo().empty() && cfg.GetHiddenLayers().contains(layer));

  assert(cfg.SaveProject(PathUtils::PathToUtf8(path)));
  assert(tests::zip::ReadEntry(path, "scene.mvr", nullptr));
  std::string configBytes;
  assert(tests::zip::ReadEntry(path, "config.json", &configBytes));
  assert(configBytes.find("ui_object_properties_") == std::string::npos);
  cfg.Reset();
  assert(cfg.GetHiddenLayers().empty() && cfg.GetSceneAccessFlags().locked.empty());
  assert(cfg.GetValue(object_properties_preferences::kPaneLayout) == objectPane);
  assert(cfg.LoadProject(PathUtils::PathToUtf8(path)));
  assert(cfg.GetValue(object_properties_preferences::kVisible) == "1");
  assert(cfg.GetValue(object_properties_preferences::kPaneLayout) == objectPane);
  assert(cfg.GetValue(object_properties_preferences::kCollapsed) == "transform 1");
  assert(cfg.GetScene().fixtures.contains(fixtureUuid));
  assert(cfg.GetSceneAccessFlags().locked.contains(target));
  assert(cfg.GetHiddenLayers().contains(layer));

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
  fs::remove_all(dir);
  return 0;
}
