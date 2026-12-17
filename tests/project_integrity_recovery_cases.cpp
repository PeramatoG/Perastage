/* This file is part of Perastage. */
#include "LayoutManager.h"
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "layer_identity.h"
#include "mvrexporter.h"
#include "project_recovery.h"
#include "dimensions/DimensionDocument.h"
#include "scene_transform_integrity.h"
#include "support/gdtf_test_fixture_builder.h"
#include "support/zip_test_utils.h"
#include "uuidutils.h"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>

namespace {
namespace fs = std::filesystem;
using PathUtils::PathToUtf8;

std::string Read(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>{input}, {}};
}

void CheckRecordedFixture(const Fixture &fixture, int index, const std::string &parent,
                          const std::string &layer) {
  assert(IsValidUuid(fixture.uuid));
  assert(fixture.parentGroupUuid == parent && fixture.layerUuid == layer);
  assert(fixture.transform.o == (std::array<float, 3>{400.0f + index, -470.0f, 2300.0f}));
  assert(fixture.dmxAddresses && fixture.dmxAddresses->entries.size() == 2);
  assert(fixture.dmxAddresses->entries[0].value == std::to_string(10 + index * 8));
  assert(fixture.dmxAddresses->entries[1].breakId == "2");
  assert(fixture.dmxAddresses->entries[1].value == std::to_string(650 + index));
}

void CheckNormalRepair(ConfigManager &cfg, const fs::path &gdtf, const fs::path &target) {
  cfg.Reset();
  auto &scene = cfg.GetScene();
  const auto groupId = DeriveDeterministicUuid("integrity:group");
  const auto nestedId = DeriveDeterministicUuid("integrity:nested");
  const auto layerId = DeriveDeterministicUuid("integrity:layer");
  const auto otherLayerId = layerdomain::DefaultLayerUuid();
  scene.layers.emplace(layerId, Layer{layerId, "Rig", {}, {}});
  GroupObject root;
  root.uuid = groupId;
  root.layerUuid = layerId;
  root.name = "Primary group";
  root.transform.o = {105.0f, 510.0f, -250.0f};
  root.children.push_back({MvrNodeType::GroupObject, nestedId});
  scene.groupObjects.emplace(groupId, root);
  GroupObject nested = root;
  nested.uuid = nestedId;
  nested.parentGroupUuid = groupId;
  nested.layerUuid = otherLayerId;
  nested.name = "Nested group";
  nested.children.clear();

  for (int i = 0; i < 8; ++i) {
    Fixture fixture;
    fixture.uuid = i == 0 ? DeriveDeterministicUuid("integrity:first")
                          : "uuid_" + std::to_string(900 + i);
    fixture.instanceName = "Fixture " + std::to_string(i + 1);
    fixture.fixtureId = i + 1;
    fixture.function = "  Front light ++12  ";
    fixture.layerUuid = otherLayerId;
    fixture.parentGroupUuid = nestedId;
    fixture.gdtfSpec = PathToUtf8(gdtf);
    fixture.gdtfMode = "Mode";
    fixture.transform.o = {400.0f + i, -470.0f, 2300.0f};
    fixture.address = "1." + std::to_string(10 + i * 8);
    fixture.dmxAddresses = FixtureDmxAddresses{
        {{"0", std::to_string(10 + i * 8)}, {"2", std::to_string(650 + i)}}};
    if (i != 7)
      nested.children.push_back({MvrNodeType::Fixture, fixture.uuid});
    scene.fixtures.emplace(fixture.uuid, fixture);
  }
  scene.groupObjects.emplace(nestedId, nested);
  SceneObject unrelated;
  unrelated.uuid = DeriveDeterministicUuid("integrity:unrelated");
  unrelated.kind = SceneObjectKind::FocusPoint;
  unrelated.name = "Unrelated focus";
  unrelated.layerUuid = otherLayerId;
  unrelated.transform.o = {-100.0f, 40.0f, 0.0f};
  scene.sceneObjects.emplace(unrelated.uuid, unrelated);
  // The strict validator still rejects the original inconsistent state.
  auto invalid = scene;
  assert(!scene_transform_integrity::ValidateAndRepair(invalid).success);
  cfg.MarkDirty();

  const auto labelId = DeriveDeterministicUuid("integrity:first");
  const auto label = R"({"presentation":{"version":5,"fields":[{"function":{"visible":true}},{},{}]}})";
  cfg.SetValue("label_fixture_overrides", "{\"" + labelId + "\":" + label + "}");
  assert(cfg.SaveProject(PathToUtf8(target)));
  assert(cfg.GetLastProjectSaveOutcome().status == ProjectSaveStatus::SavedWithRepairs);
  assert(scene.fixtures.contains("uuid_907"));
  assert(scene.groupObjects.at(nestedId).layerUuid == otherLayerId);
  assert(!cfg.IsDirty());

  assert(cfg.LoadProject(PathToUtf8(target)));
  assert(cfg.GetValue("label_fixture_overrides").value_or("").find("function") != std::string::npos);
  assert(scene.fixtures.at(labelId).function == "  Front light ++12  ");
  assert(scene.fixtures.size() == 8);
  assert(scene.groupObjects.at(nestedId).children.size() == 8);
  assert(scene.groupObjects.at(nestedId).layerUuid == layerId);
  assert(scene.sceneObjects.at(unrelated.uuid).transform.o == unrelated.transform.o);
  for (const auto &[id, fixture] : scene.fixtures) {
    const auto index = std::stoi(fixture.instanceName.substr(8)) - 1;
    assert(id == fixture.uuid);
    CheckRecordedFixture(fixture, index, nestedId, layerId);
  }
  assert(scene_transform_integrity::ValidateAndRepair(scene).success);
}

void CheckEmergencyRecovery(ConfigManager &cfg, const fs::path &dir,
                            const fs::path &target) {
  const auto previous = Read(target);
  const auto originalId = cfg.GetScene().fixtures.begin()->first;
  const auto readableGdtf = cfg.GetScene().fixtures.at(originalId).gdtfSpec;
  const auto sourceGdtf = PathUtils::ResolveSceneResourcePath(
      readableGdtf, PathUtils::PathFromUtf8(cfg.GetScene().basePath));
  const auto originalGdtfBytes = Read(sourceGdtf);
  assert(!originalGdtfBytes.empty());

  auto &scene = cfg.GetScene();
  Fixture edit = scene.fixtures.at(originalId);
  edit.uuid = "uuid_legacy_recovery";
  edit.instanceName = "Latest editable work";
  edit.transform.o[1] = -137.125f;
  edit.gdtfSpec = PathToUtf8(dir / "missing-authored.gdtf");
  edit.originalMvrGdtfSpec = edit.gdtfSpec;
  edit.dmxAddresses->networks.push_back({"Unresolved wire", "192.0.2.1"});
  scene.fixtures.emplace(edit.uuid, edit);
  scene.groupObjects.at(edit.parentGroupUuid).children.push_back({MvrNodeType::Fixture, edit.uuid});
  layouts::LayoutDefinition layout;
  layout.name = "Recovery draft";
  assert(layouts::LayoutManager::Get().AddLayout(layout));
  dimensions::Document drawing;
  dimensions::LinearDimension d;
  d.layerUuid = layerdomain::DefaultLayerUuid();
  d.id = "8086e232-efc7-466a-b28e-76e25fa284c3";
  d.second = {2, 1, 0};
  drawing.records.push_back(d);
  assert(cfg.CommitDimensionMutation({}, dimensions::Write(drawing), "Create dimension"));
  cfg.SetValue("integrity_test_metadata", "Preserve newest metadata");
  cfg.MarkDirty();
  const auto dirty = cfg.CaptureDirtyState();

  assert(!cfg.SaveProject(PathToUtf8(target)));
  const auto outcome = cfg.GetLastProjectSaveOutcome();
  assert(outcome.status == ProjectSaveStatus::RecoverySaved && !outcome.recoveryPath.empty());
  const auto recovery = PathUtils::PathFromUtf8(outcome.recoveryPath);
  assert(recovery != target && Read(target) == previous && cfg.IsDirty());
  assert(cfg.CaptureDirtyState().revision == dirty.revision);
  assert(scene.fixtures.at(edit.uuid).transform.o == edit.transform.o);
  std::string recoveryBytes;
  assert(tests::zip::ReadEntry(recovery, std::string(project_recovery::kSceneEntry), &recoveryBytes));
  assert(!tests::zip::ReadEntry(recovery, "scene.mvr", nullptr));
  assert(!tests::zip::ReadEntry(recovery, "config.json", nullptr));
  project_recovery::Snapshot snapshot;
  std::string error;
  assert(project_recovery::Decode({recoveryBytes.begin(), recoveryBytes.end()}, snapshot, error));
  assert(snapshot.revision == dirty.revision && snapshot.intendedPath == PathToUtf8(target));
  assert(snapshot.scene.sourceStructures.size() == scene.sourceStructures.size());
  assert(!snapshot.assetFindings.empty() && !snapshot.saveFailure.empty());

  // A fresh load must use the packaged resource bytes rather than the old
  // extraction root or the external library.
  cfg.Reset();
  assert(cfg.LoadProject(outcome.recoveryPath));
  assert(cfg.IsOpenedRecoveryProject() && cfg.IsDirty());
  assert(cfg.GetValue("label_fixture_overrides").value_or("").find("function") != std::string::npos);
  const auto &restored = cfg.GetScene();
  const auto &newest = restored.fixtures.at(edit.uuid);
  assert(newest.instanceName == edit.instanceName && newest.transform.o == edit.transform.o);
  assert(newest.gdtfSpec == edit.gdtfSpec && newest.dmxAddresses == edit.dmxAddresses);
  assert(newest.parentGroupUuid == edit.parentGroupUuid);
  assert(cfg.GetValue("integrity_test_metadata") == "Preserve newest metadata");
  assert(dimensions::Read(cfg.GetValue(dimensions::kProjectKey)).records == drawing.records);
  assert(std::ranges::any_of(layouts::LayoutManager::Get().GetLayouts().Items(),
      [&](const auto &restoredLayout) { return restoredLayout.name == layout.name; }));
  const auto recoveredGdtf = PathUtils::ResolveSceneResourcePath(
      restored.fixtures.at(originalId).gdtfSpec,
      PathUtils::PathFromUtf8(restored.basePath));
  assert(recoveredGdtf != sourceGdtf && Read(recoveredGdtf) == originalGdtfBytes);

  // The target directory does not exist. Recovery still publishes to a
  // writable independent location and leaves the original bytes intact.
  assert(!cfg.SaveProject(PathToUtf8(dir / "missing-folder" / "new.pstg")));
  assert(cfg.GetLastProjectSaveFailure().stage == "OpenOutput");
  const auto fallback = cfg.GetLastProjectSaveOutcome();
  assert(fallback.status == ProjectSaveStatus::RecoverySaved && cfg.IsDirty());
  assert(Read(target) == previous);
  assert(cfg.LoadProject(fallback.recoveryPath));
  assert(cfg.GetScene().fixtures.at(edit.uuid).transform.o == edit.transform.o);
  fs::remove(PathUtils::PathFromUtf8(fallback.recoveryPath));
}

} // namespace

int RunProjectIntegrityRecoveryCases() {
  const auto dir = fs::temp_directory_path() /
      ("perastage-integrity-recovery-" + GenerateUuid());
  fs::create_directories(dir);
  const auto gdtf = dir / "fixture.gdtf";
  const auto target = dir / "original.pstg";
  tests::gdtf::BuildMinimalValidFixture().WithDmxMode("Mode", "Base").WriteArchive(gdtf);

  auto &cfg = ConfigManager::Get();
  CheckNormalRepair(cfg, gdtf, target);
  CheckEmergencyRecovery(cfg, dir, target);
  cfg.Reset();
  fs::remove_all(dir);
  return 0;
}
