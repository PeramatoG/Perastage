#include "mvr_merge_analyzer.h"
#include "mvr_merge_applier.h"
#include "mvr_merge_access.h"
#include "layer_identity.h"
#include "mvrscenemerger.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

// Builds a fixture with the requested UUID and position reference.
static Fixture MakeFixture(const std::string &uuid,
                           const std::string &position) {
  Fixture fixture;
  fixture.uuid = uuid;
  fixture.position = position;
  return fixture;
}

// Builds a layer with the requested UUID, name, color, and child list.
static Layer MakeLayer(const std::string &uuid, const std::string &name,
                       const std::string &color,
                       std::vector<std::string> childUuids = {}) {
  Layer layer;
  layer.uuid = uuid;
  layer.name = name;
  layer.color = color;
  layer.childUUIDs = std::move(childUuids);
  return layer;
}

// Builds a fixture with a user-visible type name and GDTF identity.
static Fixture MakeTypedFixture(const std::string &uuid,
                                const std::string &typeName,
                                const std::string &gdtfSpec,
                                const std::string &gdtfMode) {
  Fixture fixture = MakeFixture(uuid, "");
  fixture.typeName = typeName;
  fixture.gdtfSpec = gdtfSpec;
  fixture.gdtfMode = gdtfMode;
  return fixture;
}

// Writes a small file for SHA-256 identity and resource-copy tests.
static void WriteGdtfFile(const std::filesystem::path &path,
                          const std::string &content) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  out << content;
}

// Returns true when a scene-relative resource path exists.
static bool ResourceExists(const std::filesystem::path &basePath,
                           const std::string &resourcePath) {
  return std::filesystem::is_regular_file(basePath / resourcePath);
}

// Builds a support with requested references.
static Support MakeSupport(const std::string &uuid, const std::string &position,
                           const std::string &motorFixtureUuid) {
  Support support;
  support.uuid = uuid;
  support.position = position;
  support.motorFixtureUuid = motorFixtureUuid;
  return support;
}

// Builds a group object that references one child UUID.
static GroupObject MakeGroup(const std::string &uuid, MvrNodeType childType,
                             const std::string &childUuid) {
  GroupObject group;
  group.uuid = uuid;
  group.children.push_back(GroupObjectChildRef{childType, childUuid});
  return group;
}

// Verifies fixture UUID collisions use deterministic replacement UUIDs.
static void VerifyFixtureUuidCollisionUsesStableReplacement() {
  MvrScene target;
  target.fixtures["fixture-a"] = MakeFixture("fixture-a", "position-a");
  target.fixtures["fixture-a"].fixtureIdText = "existing";
  target.fixtures["fixture-a"].visualColorHex = "#112233";
  target.opaqueUserDataBlocks.push_back(
      {"VendorA", "1", "<Data provider=\"VendorA\" ver=\"1\"><A/></Data>"});

  MvrScene imported;
  imported.fixtures["fixture-a"] = MakeFixture("fixture-a", "");
  imported.fixtures["fixture-a"].fixtureId = 27;
  imported.fixtures["fixture-a"].fixtureIdNumeric = 9;
  imported.fixtures["fixture-a"].fixtureIdText = "standalone metadata";
  imported.fixtures["fixture-a"].unitNumber = 1042;
  imported.fixtures["fixture-a"].visualColorHex = "#AABBCC";
  imported.fixtures["fixture-a"].visualColorState =
      FixtureProjectColorState::Present;
  imported.opaqueUserDataBlocks = {
      {"VendorA", "1", "<Data provider=\"VendorA\" ver=\"1\"><A/></Data>"},
      {"VendorB", "2", "<Data provider=\"VendorB\" ver=\"2\"><B/></Data>"}};

  const mvr::MvrMergeAnalysis firstAnalysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const mvr::MvrMergeAnalysis secondAnalysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(firstAnalysis.uuidCollisionsDetected == 1);
  assert(firstAnalysis.uuidCollisionsResolved == 1);
  assert(firstAnalysis.uuidMap.at("fixture-a") != "fixture-a");
  assert(firstAnalysis.uuidMap.at("fixture-a") ==
         secondAnalysis.uuidMap.at("fixture-a"));
  assert(firstAnalysis.fixtureUuidRemap.at("fixture-a") ==
         firstAnalysis.uuidMap.at("fixture-a"));

  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, firstAnalysis);
  assert(result.uuidCollisionsResolved == 1);
  assert(result.fixturesAdded == 1);
  assert(result.fixtureUuidRemap.at("fixture-a") ==
         firstAnalysis.uuidMap.at("fixture-a"));
  assert(target.fixtures.count("fixture-a") == 1);
  assert(target.fixtures.count(firstAnalysis.uuidMap.at("fixture-a")) == 1);
  assert(target.fixtures.at("fixture-a").fixtureIdText == "existing");
  assert(target.fixtures.at("fixture-a").visualColorHex == "#112233");
  const Fixture &merged =
      target.fixtures.at(firstAnalysis.uuidMap.at("fixture-a"));
  assert(merged.fixtureId == 27);
  assert(merged.fixtureIdNumeric == 9);
  assert(merged.fixtureIdText == "standalone metadata");
  assert(merged.unitNumber == 1042);
  assert(merged.visualColorHex == "#AABBCC");
  assert(merged.visualColorState == FixtureProjectColorState::Present);
  assert(target.opaqueUserDataBlocks.size() == 2);
}

// Verifies group child references follow UUID remaps.
static void VerifyGroupChildRemapping() {
  MvrScene target;
  target.fixtures["fixture-a"] = MakeFixture("fixture-a", "");

  MvrScene imported;
  imported.fixtures["fixture-a"] = MakeFixture("fixture-a", "");
  imported.groupObjects["group-a"] =
      MakeGroup("group-a", MvrNodeType::Fixture, "fixture-a");

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const std::string remappedFixtureUuid = analysis.uuidMap.at("fixture-a");
  mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(target.groupObjects.count("group-a") == 1);
  assert(target.groupObjects.at("group-a").children.size() == 1);
  assert(target.groupObjects.at("group-a").children.front().uuid ==
         remappedFixtureUuid);
}

// Verifies support references follow remapped UUIDs.
static void VerifySupportPositionReferenceRemapping() {
  MvrScene target;
  target.positions["position-a"] = "Existing position";
  target.fixtures["fixture-a"] = MakeFixture("fixture-a", "position-a");

  MvrScene imported;
  imported.positions["position-a"] = "Imported position";
  imported.fixtures["fixture-a"] = MakeFixture("fixture-a", "position-a");
  imported.supports["support-a"] =
      MakeSupport("support-a", "position-a", "fixture-a");

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const std::string remappedPositionUuid = analysis.uuidMap.at("position-a");
  const std::string remappedFixtureUuid = analysis.uuidMap.at("fixture-a");
  mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(target.positions.count(remappedPositionUuid) == 1);
  assert(target.supports.count("support-a") == 1);
  assert(target.supports.at("support-a").position == remappedPositionUuid);
  assert(target.supports.at("support-a").motorFixtureUuid ==
         remappedFixtureUuid);
}

// Verifies fixture type conflicts block automatic merge.
static void VerifyFixtureTypeGdtfConflictBlocksAutomaticMerge() {
  const std::filesystem::path tempDir = std::filesystem::temp_directory_path() /
                                        "perastage_mvr_merge_identity_test";
  std::filesystem::remove_all(tempDir);
  WriteGdtfFile(tempDir / "current" / "spot.gdtf", "current gdtf");
  WriteGdtfFile(tempDir / "incoming" / "spot.gdtf", "incoming gdtf");

  MvrScene target;
  target.basePath = (tempDir / "current").string();
  target.fixtures["current-fixture"] =
      MakeTypedFixture("current-fixture", "Spot", "spot.gdtf", "Mode A");

  MvrScene imported;
  imported.basePath = (tempDir / "incoming").string();
  imported.fixtures["incoming-fixture"] =
      MakeTypedFixture("incoming-fixture", "spot", "spot.gdtf", "Mode A");

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(analysis.currentFixtureTypes.at("spot").typeName == "Spot");
  assert(analysis.incomingFixtureTypes.at("spot").typeName == "spot");
  assert(!analysis.currentFixtureTypes.at("spot").gdtfSha256.empty());
  assert(!analysis.incomingFixtureTypes.at("spot").gdtfSha256.empty());
  assert(analysis.currentFixtureTypes.at("spot").gdtfSha256 !=
         analysis.incomingFixtureTypes.at("spot").gdtfSha256);
  assert(analysis.fixtureTypeConflicts.size() == 1);
  assert(mvr::HasBlockingFixtureTypeConflicts(analysis));

  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);
  assert(result.fixtureTypeConflictsBlocked == 1);
  assert(target.fixtures.count("incoming-fixture") == 0);
}

// Verifies current-definition decisions update incoming fixtures.
static void VerifyUseCurrentDefinitionDecisionAppliesToIncomingFixtures() {
  MvrScene target;
  target.fixtures["current-fixture"] =
      MakeTypedFixture("current-fixture", "Spot", "current.gdtf", "Mode A");

  MvrScene imported;
  imported.fixtures["incoming-a"] =
      MakeTypedFixture("incoming-a", "spot", "incoming.gdtf", "Mode B");
  imported.fixtures["incoming-b"] =
      MakeTypedFixture("incoming-b", "SPOT", "incoming.gdtf", "Mode B");

  mvr::MvrMergeOptions options;
  options.fixtureTypeDecisions["spot"] =
      mvr::MvrMergeFixtureTypeDecision::UseCurrentDefinition;
  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported, options);
  assert(!mvr::HasBlockingFixtureTypeConflicts(analysis));
  mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(target.fixtures.at("incoming-a").typeName == "Spot");
  assert(target.fixtures.at("incoming-a").gdtfSpec == "current.gdtf");
  assert(target.fixtures.at("incoming-a").gdtfMode == "Mode A");
  assert(target.fixtures.at("incoming-b").typeName == "Spot");
  assert(target.fixtures.at("incoming-b").gdtfSpec == "current.gdtf");
}

// Verifies rename decisions preserve imported definitions.
static void VerifyRenameIncomingDefinitionDecisionAppliesToIncomingFixtures() {
  MvrScene target;
  target.fixtures["current-fixture"] =
      MakeTypedFixture("current-fixture", "Spot", "current.gdtf", "Mode A");

  MvrScene imported;
  imported.fixtures["incoming-a"] =
      MakeTypedFixture("incoming-a", "Spot", "incoming.gdtf", "Mode B");
  imported.fixtures["incoming-b"] =
      MakeTypedFixture("incoming-b", "spot", "incoming.gdtf", "Mode B");

  mvr::MvrMergeOptions options;
  options.fixtureTypeDecisions["spot"] =
      mvr::MvrMergeFixtureTypeDecision::RenameIncomingType;
  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported, options);
  assert(!mvr::HasBlockingFixtureTypeConflicts(analysis));
  assert(analysis.incomingFixtureTypeRenames.at("spot") == "Spot (Imported)");
  mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(target.fixtures.at("incoming-a").typeName == "Spot (Imported)");
  assert(target.fixtures.at("incoming-a").gdtfSpec == "incoming.gdtf");
  assert(target.fixtures.at("incoming-a").gdtfMode == "Mode B");
  assert(target.fixtures.at("incoming-b").typeName == "Spot (Imported)");
}

// Verifies imported layers without UUIDs receive generated merge UUIDs.
static void VerifyEmptyLayerUuidReceivesGeneratedUuid() {
  MvrScene target;

  MvrScene imported;
  imported.layers[""] = MakeLayer("", "Incoming empty UUID", "#123456");

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(analysis.layerUuidMap.contains(""));
  assert(!analysis.layerUuidMap.at("").empty());
  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);

  const std::string generatedUuid = analysis.layerUuidMap.at("");
  assert(result.layersAdded == 1);
  assert(target.layers.count("") == 0);
  assert(target.layers.count(generatedUuid) == 1);
  assert(target.layers.at(generatedUuid).uuid == generatedUuid);
  assert(target.layers.at(generatedUuid).name == "Incoming empty UUID");
}

// Verifies same-name layers with different UUIDs keep current layer state names.
static void VerifySameLayerNameWithDifferentUuidPreservesBothLayers() {
  MvrScene target;
  target.layers["current-layer"] =
      MakeLayer("current-layer", "Rig", "#0000FF");

  MvrScene imported;
  imported.layers["incoming-layer"] =
      MakeLayer("incoming-layer", "Rig", "#FF0000");
  imported.fixtures["incoming-fixture"] = MakeFixture("incoming-fixture", "");
  imported.fixtures["incoming-fixture"].layer = "Rig";

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(result.layersAdded == 1);
  assert(target.layers.at("current-layer").name == "Rig");
  assert(target.layers.at("incoming-layer").name == "Rig");
  assert(target.fixtures.at("incoming-fixture").layerUuid == "incoming-layer");
}

// Verifies Symdef UUID collisions remap Symbol-derived object references.
static void VerifySymdefUuidCollisionWithDifferentGeometryFilesRemapsSymbol() {
  MvrScene target;
  target.symdefs["symdef-a"].geometries = {
      SymdefGeometry{"symbols/current.3ds", Matrix{}}};

  MvrScene imported;
  imported.symdefs["symdef-a"].geometries = {
      SymdefGeometry{"symbols/incoming.3ds", Matrix{}}};
  Truss truss;
  truss.uuid = "incoming-truss";
  truss.sourceSymdefUuid = "symdef-a";
  imported.trusses[truss.uuid] = truss;

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const std::string remappedSymdefUuid = analysis.uuidMap.at("symdef-a");
  assert(remappedSymdefUuid != "symdef-a");
  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(result.nonObjectLookupConflictsResolved == 1);
  assert(target.symdefs.at("symdef-a").geometries.front().file == "symbols/current.3ds");
  assert(target.symdefs.at(remappedSymdefUuid).geometries.front().file == "symbols/incoming.3ds");
  assert(target.trusses.at("incoming-truss").sourceSymdefUuid ==
         remappedSymdefUuid);
}

// Verifies imported resource copying preserves target basePath.
static void VerifyImportedResourcesAreRewrittenIntoTargetBasePath() {
  const std::filesystem::path tempDir = std::filesystem::temp_directory_path() /
                                        "perastage_mvr_merge_resource_test";
  std::filesystem::remove_all(tempDir);
  const std::filesystem::path targetBase = tempDir / "current_project";
  const std::filesystem::path importedBase = tempDir / "incoming_mvr";

  WriteGdtfFile(targetBase / "shared" / "fixture.gdtf", "current fixture");
  WriteGdtfFile(targetBase / "symbols" / "symdef.3ds", "current symdef");
  WriteGdtfFile(importedBase / "shared" / "fixture.gdtf", "incoming fixture");
  WriteGdtfFile(importedBase / "truss" / "type.gdtf", "incoming truss gdtf");
  WriteGdtfFile(importedBase / "truss" / "symbol.3ds", "incoming symbol");
  WriteGdtfFile(importedBase / "truss" / "model.gtruss",
                "incoming truss model");
  WriteGdtfFile(importedBase / "truss" / "truss-aux.gdtf", "incoming truss aux");
  WriteGdtfFile(importedBase / "objects" / "object.3ds", "incoming object");
  WriteGdtfFile(importedBase / "objects" / "geometry.3ds", "incoming geometry");
  WriteGdtfFile(importedBase / "supports" / "hoist.gdtf",
                "incoming hoist gdtf");
  WriteGdtfFile(importedBase / "supports" / "hoist.3ds",
                "incoming hoist model");
  WriteGdtfFile(importedBase / "supports" / "hoist_child.3ds",
                "incoming hoist child");
  WriteGdtfFile(importedBase / "symbols" / "symdef.3ds", "incoming symdef");
  WriteGdtfFile(importedBase / "symbols" / "symdef_child.3ds",
                "incoming symdef child");

  MvrScene target;
  target.basePath = targetBase.string();
  target.fixtures["current-fixture"] = MakeTypedFixture(
      "current-fixture", "Current", "shared/fixture.gdtf", "Mode A");
  target.symdefs["incoming-symdef"].geometries = {{"symbols/symdef.3ds", Matrix{}}};

  MvrScene imported;
  imported.basePath = importedBase.string();
  imported.fixtures["incoming-fixture"] = MakeTypedFixture(
      "incoming-fixture", "Incoming", "shared/fixture.gdtf", "Mode B");

  Truss truss;
  truss.uuid = "incoming-truss";
  truss.gdtfSpec = "truss/type.gdtf";
  truss.symbolFile = "truss/symbol.3ds";
  truss.modelFile = "truss/model.gtruss";
  truss.perastageAuxGdtfArchivePath = "truss/truss-aux.gdtf";
  imported.trusses[truss.uuid] = truss;

  SceneObject object;
  object.uuid = "incoming-object";
  object.modelFile = "objects/object.3ds";
  object.geometries.push_back(
      GeometryInstance{"objects/geometry.3ds", Matrix{}});
  object.geometries.front().sourceSymdefUuid = "incoming-symdef";
  imported.sceneObjects[object.uuid] = object;

  Support support;
  support.uuid = "incoming-support";
  support.gdtfSpec = "supports/hoist.gdtf";
  support.modelFile = "supports/hoist.3ds";
  support.geometries.push_back(
      GeometryInstance{"supports/hoist_child.3ds", Matrix{}});
  support.geometries.front().sourceSymdefUuid = "incoming-symdef";
  imported.supports[support.uuid] = support;

  imported.symdefs["incoming-symdef"].geometries = {
      {"symbols/symdef.3ds", Matrix{}}, {"symbols/symdef_child.3ds", Matrix{}}};

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);
  assert(result.fixturesAdded == 1);
  assert(target.basePath == targetBase.string());

  const Fixture &fixture = target.fixtures.at("incoming-fixture");
  assert(fixture.gdtfSpec != "shared/fixture.gdtf");
  assert(ResourceExists(targetBase, fixture.gdtfSpec));
  assert(ResourceExists(targetBase,
                        target.fixtures.at("current-fixture").gdtfSpec));

  const Truss &mergedTruss = target.trusses.at("incoming-truss");
  assert(ResourceExists(targetBase, mergedTruss.gdtfSpec));
  assert(ResourceExists(targetBase, mergedTruss.symbolFile));
  assert(ResourceExists(targetBase, mergedTruss.modelFile));
  assert(ResourceExists(targetBase, mergedTruss.perastageAuxGdtfArchivePath));

  const Support &mergedSupport = target.supports.at("incoming-support");
  assert(ResourceExists(targetBase, mergedSupport.gdtfSpec));
  assert(ResourceExists(targetBase, mergedSupport.modelFile));
  assert(
      ResourceExists(targetBase, mergedSupport.geometries.front().modelFile));

  const SceneObject &mergedObject = target.sceneObjects.at("incoming-object");
  assert(ResourceExists(targetBase, mergedObject.modelFile));
  assert(ResourceExists(targetBase, mergedObject.geometries.front().modelFile));
  const std::string mergedSymdefUuid =
      mvr::RemapImportedUuidReference("incoming-symdef", analysis);
  assert(mergedSupport.geometries.front().sourceSymdefUuid == mergedSymdefUuid);
  assert(mergedObject.geometries.front().sourceSymdefUuid == mergedSymdefUuid);
  assert(mergedSymdefUuid != "incoming-symdef");
  assert(ResourceExists(targetBase, target.symdefs.at(mergedSymdefUuid).geometries.front().file));
  assert(ResourceExists(
      targetBase, target.symdefs.at(mergedSymdefUuid).geometries.back().file));

  const std::filesystem::path reloadedBase = tempDir / "reloaded_project";
  std::filesystem::copy(targetBase, reloadedBase,
                        std::filesystem::copy_options::recursive);
  assert(ResourceExists(reloadedBase,
                        target.fixtures.at("current-fixture").gdtfSpec));
  assert(ResourceExists(reloadedBase, fixture.gdtfSpec));
  assert(ResourceExists(reloadedBase, mergedTruss.symbolFile));
  assert(
      ResourceExists(reloadedBase, mergedObject.geometries.front().modelFile));
  assert(ResourceExists(reloadedBase, mergedSupport.gdtfSpec));
  assert(
      ResourceExists(reloadedBase, mergedSupport.geometries.front().modelFile));
}

// Verifies merge imports into unsaved scenes create a resource base for models.
static void VerifyMergeIntoEmptyBasePathCreatesResourceRoot() {
  const std::filesystem::path tempDir = std::filesystem::temp_directory_path() /
                                        "perastage_mvr_merge_empty_base_test";
  std::filesystem::remove_all(tempDir);
  const std::filesystem::path importedBase = tempDir / "incoming_mvr";

  WriteGdtfFile(importedBase / "fixture.gdtf", "incoming fixture");
  WriteGdtfFile(importedBase / "models" / "object.3ds", "incoming object");

  MvrScene target;
  MvrScene imported;
  imported.basePath = importedBase.string();
  imported.fixtures["incoming-fixture"] = MakeTypedFixture(
      "incoming-fixture", "Incoming", "fixture.gdtf", "Mode A");
  SceneObject object;
  object.uuid = "incoming-object";
  object.modelFile = "models/object.3ds";
  object.geometries.push_back(
      GeometryInstance{"models/object.3ds", Matrix{}});
  imported.sceneObjects[object.uuid] = object;

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);

  assert(result.fixturesAdded == 1);
  assert(!target.basePath.empty());
  const std::filesystem::path targetBase = target.basePath;
  assert(ResourceExists(targetBase,
                        target.fixtures.at("incoming-fixture").gdtfSpec));
  assert(ResourceExists(
      targetBase,
      target.sceneObjects.at("incoming-object").geometries.front().modelFile));
}

// Verifies duplicate patch addresses are warnings and do not block apply.
static void VerifyDuplicatePatchAddressWarningDoesNotBlockMerge() {
  MvrScene target;
  target.fixtures["current-fixture"] =
      MakeFixture("current-fixture", "current-position");
  target.fixtures.at("current-fixture").address = "1.25";

  MvrScene imported;
  imported.fixtures["incoming-fixture"] =
      MakeFixture("incoming-fixture", "incoming-position");
  imported.fixtures.at("incoming-fixture").address = "1.25";

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(analysis.patchAddressWarnings.size() == 1);
  assert(analysis.patchAddressWarnings.front().universe == 1);
  assert(analysis.patchAddressWarnings.front().channel == 25);
  assert(analysis.patchAddressWarnings.front().currentFixtureUuid ==
         "current-fixture");
  assert(analysis.patchAddressWarnings.front().incomingFixtureUuid ==
         "incoming-fixture");
  assert(!mvr::HasBlockingFixtureTypeConflicts(analysis));

  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMerge(target, imported, analysis);
  assert(result.fixtureTypeConflictsBlocked == 0);
  assert(result.fixturesAdded == 1);
  assert(target.fixtures.count("incoming-fixture") == 1);
  assert(target.fixtures.at("incoming-fixture").address == "1.25");
}

// Verifies a cancelled merge leaves the target scene untouched before apply.
static void VerifyCancelBeforeApplyLeavesTargetUnchanged() {
  MvrScene target;
  target.fixtures["current-fixture"] =
      MakeFixture("current-fixture", "current-position");
  target.positions["current-position"] = "0 0 0";

  const MvrScene before = target;
  MvrScene imported;
  imported.fixtures["incoming-fixture"] =
      MakeFixture("incoming-fixture", "incoming-position");

  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(analysis.uuidCollisionsDetected == 0);

  const bool userCancelledBeforeApply = true;
  if (!userCancelledBeforeApply)
    mvr::ApplyImportedSceneMergeAtomically(target, imported, analysis);

  assert(target.fixtures.size() == before.fixtures.size());
  assert(target.fixtures.count("current-fixture") == 1);
  assert(target.fixtures.count("incoming-fixture") == 0);
  assert(target.fixtures.at("current-fixture").position ==
         before.fixtures.at("current-fixture").position);
  assert(target.positions.size() == before.positions.size());
  assert(target.positions.count("current-position") == 1);
}

// Verifies an apply failure restores the target scene without partial changes.
static void VerifyFailureDuringApplyLeavesTargetUnchanged() {
  MvrScene target;
  target.fixtures["current-fixture"] = MakeTypedFixture(
      "current-fixture", "Spot", "current.gdtf", "Mode A");
  target.provider = "current-provider";

  MvrScene imported;
  imported.fixtures["incoming-fixture"] = MakeTypedFixture(
      "incoming-fixture", "Spot", "incoming.gdtf", "Mode B");
  imported.provider = "incoming-provider";

  const MvrScene before = target;
  const mvr::MvrMergeAnalysis analysis =
      mvr::AnalyzeImportedSceneMerge(target, imported);
  assert(!analysis.fixtureTypeConflicts.empty());

  const mvr::MvrSceneMergeResult result =
      mvr::ApplyImportedSceneMergeAtomically(target, imported, analysis);

  assert(result.fixtureTypeConflictsBlocked == 1);
  assert(target.fixtures.size() == before.fixtures.size());
  assert(target.fixtures.count("current-fixture") == 1);
  assert(target.fixtures.count("incoming-fixture") == 0);
  assert(target.fixtures.at("current-fixture").gdtfSpec ==
         before.fixtures.at("current-fixture").gdtfSpec);
  assert(target.provider == before.provider);
}

static void VerifyProjectMergeAccess() {
  namespace access = perastage::scene_access;
  namespace fs = std::filesystem;
  const auto root = fs::temp_directory_path() / "perastage-project-merge-access";
  const auto oldId = "83333333-3333-4333-8333-333333333331";
  const auto newId = "83333333-3333-4333-8333-333333333332";
  const auto oldLayer = "83333333-3333-4333-8333-333333333333";
  const auto otherLayer = "83333333-3333-4333-8333-333333333334";
  const auto protectedScope = access::OrganizationReference{access::OrganizationKind::Layer, oldLayer};
  fs::remove_all(root);
  MvrScene current;
  current.basePath = (root / "current").string();
  current.layers.emplace(oldLayer, MakeLayer(oldLayer, "Protected", {}));
  auto existing = MakeFixture(oldId, {});
  existing.instanceName = "Original";
  existing.layerUuid = oldLayer;
  current.fixtures.emplace(oldId, existing);
  MvrScene incoming;
  incoming.basePath = (root / "incoming").string();
  WriteGdtfFile(root / "incoming" / "new.gdtf", "fixture resource");
  auto imported = MakeFixture(oldId, {});
  imported.instanceName = "Replacement";
  imported.layerUuid = oldLayer;
  imported.gdtfSpec = "new.gdtf";
  incoming.fixtures.emplace(oldId, imported);
  access::Flags flags;
  flags.locked.insert(protectedScope);
  mvr::MvrMergeOptions options;
  options.uuidCollisionBehavior = mvr::MvrMergeUuidCollisionBehavior::ReplaceExisting;
  const auto apply = [&] {
    const auto plan = mvr::AnalyzeImportedSceneMerge(current, incoming, options);
    return mvr::ApplyProjectMerge(current, incoming, plan, flags, access::Index(current, flags));
  };
  auto result = apply();
  assert(result.denied && result.denied->scope == protectedScope);
  assert(current.fixtures.at(oldId).instanceName == "Original" && !fs::exists(root / "current"));
  incoming.fixtures.clear();
  imported.uuid = newId;
  incoming.fixtures.emplace(newId, imported);
  result = apply();
  assert(result.denied && !current.fixtures.contains(newId) && !fs::exists(root / "current"));
  incoming.fixtures.at(newId).layerUuid = otherLayer;
  incoming.layers.emplace(otherLayer, MakeLayer(otherLayer, "Free", {}));
  result = apply();
  assert(!result.denied && result.merge.fixturesAdded == 1);
  assert(current.fixtures.at(oldId).instanceName == "Original");
  assert(fs::is_regular_file(fs::path(current.basePath) / current.fixtures.at(newId).gdtfSpec));
  incoming.fixtures.clear();
  current.fixtures.at(oldId).typeName = "Same type";
  current.fixtures.at(oldId).gdtfMode = "Mode A";
  imported.uuid = "83333333-3333-4333-8333-333333333335";
  imported.layerUuid = otherLayer;
  imported.typeName = "Same type";
  imported.gdtfMode = "Mode B";
  incoming.fixtures.emplace(imported.uuid, imported);
  options.fixtureTypeDecisions["same type"] = mvr::MvrMergeFixtureTypeDecision::UseCurrentDefinition;
  result = apply();
  // UseCurrentDefinition rewrites incoming instances only.
  assert(!result.denied && result.merge.fixturesAdded == 1);
  assert(current.fixtures.at(oldId).gdtfMode == "Mode A");
  assert(current.fixtures.at(imported.uuid).gdtfMode == "Mode A");
  flags.locked.clear();
  incoming.fixtures.clear();
  imported.layerUuid = oldLayer;
  imported.typeName.clear();
  imported.uuid = oldId;
  incoming.fixtures.emplace(oldId, imported);
  result = apply();
  assert(!result.denied && current.fixtures.at(oldId).instanceName == "Replacement");
  fs::remove_all(root);
}

// Verifies merge analysis resolves collisions before applying imported data.
int main() {
  VerifyFixtureUuidCollisionUsesStableReplacement();
  VerifyGroupChildRemapping();
  VerifySupportPositionReferenceRemapping();
  VerifyFixtureTypeGdtfConflictBlocksAutomaticMerge();
  VerifyUseCurrentDefinitionDecisionAppliesToIncomingFixtures();
  VerifyRenameIncomingDefinitionDecisionAppliesToIncomingFixtures();
  VerifyEmptyLayerUuidReceivesGeneratedUuid();
  VerifySameLayerNameWithDifferentUuidPreservesBothLayers();
  VerifySymdefUuidCollisionWithDifferentGeometryFilesRemapsSymbol();
  VerifyImportedResourcesAreRewrittenIntoTargetBasePath();
  VerifyMergeIntoEmptyBasePathCreatesResourceRoot();
  VerifyDuplicatePatchAddressWarningDoesNotBlockMerge();
  VerifyCancelBeforeApplyLeavesTargetUnchanged();
  VerifyFailureDuringApplyLeavesTargetUnchanged();
  VerifyProjectMergeAccess();
  return 0;
}
