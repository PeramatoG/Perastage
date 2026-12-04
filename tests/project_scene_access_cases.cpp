// This file is part of Perastage. License: GPL-3.0-or-later.
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "layer_identity.h"
#include "organization/scene_access_persistence.h"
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
  cfg.Reset();
  assert(cfg.GetHiddenLayers().empty() && cfg.GetSceneAccessFlags().locked.empty());
  assert(cfg.LoadProject(PathUtils::PathToUtf8(path)));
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
  fs::remove_all(dir);
  return 0;
}
