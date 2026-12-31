/* This file is part of Perastage. */
#include "gdtf/fixture_replacement_choices.h"
#include "gdtf/fixture_profile_replacement.h"
#include "../mvr/fixture_share_requests.h"
#include "configmanager.h"
#include "command/profile_replacement.h"
#include "project_mutation_host.h"
#include "gdtf_archive_reader.h"
#include "uuidutils.h"
#include "file_import_utils.h"
#include "filesystem_path_utils.h"
#include "gdtf_resolution_resources.h"
#include "mvr_import_bindings.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "mvr_exporter_geometry_test_support.h"
#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"
#include "support/zip_test_utils.h"
#include <tinyxml2.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <fstream>
#include <cstdlib>
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
constexpr auto layerId = "10000000-0000-4000-8000-000000000001";
constexpr auto groupId = "20000000-0000-4000-8000-000000000001";
constexpr auto objectId = "30000000-0000-4000-8000-000000000001";
constexpr auto trussId = "40000000-0000-4000-8000-000000000001";

std::string Bytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  assert(input);
  return {std::istreambuf_iterator<char>(input), {}};
}
void Write(const fs::path &path, const std::string &bytes) {
  std::ofstream output(path, std::ios::binary);
  assert(output.write(bytes.data(), bytes.size()));
}
void Archive(const fs::path &path, const std::vector<std::pair<std::string, std::string>> &entries) {
  std::string error;
  assert(tests::archive::WriteStoredZipWithRawNames(path, entries, error));
}
std::string FixtureId(int type, int instance) {
  return "50000000-0000-4000-8000-0000000000" + std::to_string(type) + std::to_string(instance);
}
// Distinct manufacturers, models, payloads and mode footprints; no network involved.
void Replacement(const fs::path &path, int type) {
  const auto builder = tests::gdtf::BuildMinimalValidFixture().WithModelResource("body").WithFixtureIdentity(
      "Replacement" + std::to_string(type), "Manufacturer" + std::to_string(type),
      "60000000-0000-4000-8000-00000000000" + std::to_string(type));
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(builder.BuildDescriptionXml().c_str()) == tinyxml2::XML_SUCCESS);
  auto *modes = doc.RootElement()->FirstChildElement("FixtureType")->FirstChildElement("DMXModes");
  auto *basic = modes->FirstChildElement("DMXMode");
  basic->SetAttribute("Name", "Basic");
  auto *extended = basic->DeepClone(&doc)->ToElement();
  extended->SetAttribute("Name", "Extended 17");
  extended->FirstChildElement("DMXChannels")->FirstChildElement("DMXChannel")->SetAttribute("Offset", "17");
  modes->InsertEndChild(extended);
  tinyxml2::XMLPrinter xml;
  doc.Print(&xml);
  Archive(path, {{"description.xml", xml.CStr()}, {"models/gltf/body.glb", tests::gdtf::BuildMinimalValidGlb()}});
}
MvrScene Import(const fs::path &path) {
  MvrImporter importer;
  MvrImportResult result;
  MvrImportOptions options;
  options.promptConflicts = false;
  options.applyDictionary = false;
  assert(importer.ImportFromFile(path.string(), result, MvrImportMode::ParseOnly, options));
  return std::move(result.scene);
}
// Retention is per definition even when one selection is missing or corrupt.
void CheckMixedRetention(const fs::path &root) {
  const auto base = root / "mixed";
  fs::create_directories(base);
  MvrScene scene;
  scene.basePath = PathUtils::PathToUtf8(base);
  for (int i = 0; i < 200; ++i) {
    const auto key = std::to_string(i);
    const auto path = base / ("profile-" + key + ".gdtf");
    tests::gdtf::BuildMinimalValidFixture().WithFixtureIdentity(
        "Fixture " + key, "Test", DeriveDeterministicUuid(key)).WriteArchive(path);
    auto &fixture = scene.fixtures[key];
    fixture.uuid = key;
    fixture.gdtfSpec = path.filename().string();
  }
  for (int i = 200; i < 500; ++i) {
    const auto key = std::to_string(i);
    auto &fixture = scene.fixtures[key];
    fixture.uuid = key;
    fixture.gdtfSpec = "profile-" + std::to_string(i % 3) + ".gdtf";
  }
  Write(base / "broken.gdtf", "incomplete");
  for (const auto *name : {"broken.gdtf", "lost.gdtf", "../escape.gdtf"}) {
    scene.fixtures[name].uuid = name;
    scene.fixtures[name].gdtfSpec = name;
  }
  mvr::MvrImportResourceResolver resolver(base);
  std::string diagnostic;
  assert(resolver.RetainSceneGdtfs(scene, diagnostic));
  assert(scene.fixtures.size() == 503);
  for (int i = 0; i < 500; ++i)
    assert(!scene.fixtures.at(std::to_string(i)).gdtfSpec.empty());
  for (const auto *name : {"broken.gdtf", "lost.gdtf", "../escape.gdtf"}) {
    assert(scene.fixtures.at(name).gdtfSpec.empty());
    assert(scene.fixtures.at(name).originalMvrGdtfSpec == name);
    assert(diagnostic.find(name) != std::string::npos);
  }
}
void CheckMissingDefinitions(const fs::path &root) {
  auto &config = ConfigManager::Get();
  for (const bool distributed : {false, true}) {
    std::string fixtures;
    for (int i = 0; i < 266; ++i) {
      const auto type = i % 38;
      const std::string spec = type == 0 ? "../unsafe" : type == 1 ? "CON" :
          type == 2 ? "Company@12&quot;/Light" : "Missing@" + std::to_string(type);
      fixtures += "<Fixture uuid='50000000-0000-4000-8000-" + std::to_string(100000000000LL+i) +
          "' name='Light'><Matrix>{1,0,0}{0,1,0}{0,0,1}{" + std::to_string(distributed ? 100*i : 0) +
          ",0,0}</Matrix><GDTFSpec>" + spec + "</GDTFSpec><GDTFMode>" +
          (i < 202 ? "" : "1 Channel") + "</GDTFMode><FixtureID>11</FixtureID>"
          "<Addresses><Address>" + std::to_string(i+1) + "</Address></Addresses></Fixture>";
    }
    const auto xml = "<GeneralSceneDescription verMajor='1' verMinor='6'><Scene><Layers><Layer uuid='" +
        std::string(layerId) + "' name='Test'><ChildList>" + fixtures +
        "</ChildList></Layer></Layers></Scene></GeneralSceneDescription>";
    auto input = root / "incomplete.mvr";
    Archive(input, {{"GeneralSceneDescription.xml", xml}});
    if (!distributed && std::getenv("PERASTAGE_LOCAL_REPRO"))
      input = std::getenv("PERASTAGE_LOCAL_REPRO");
    config.Reset();
    const auto original = Import(input);
    assert(original.fixtures.size() == 266);
    config.GetScene() = original;
    const auto output = root / "recovered.mvr";
    MvrExporter exporter;
    assert(exporter.ExportToFile(output.string()));
    const auto check = [&](const MvrScene &scene) {
      assert(scene.fixtures.size() == 266);
      for (const auto &[id, before] : original.fixtures) {
        const auto &after = scene.fixtures.at(id);
        assert(after.originalMvrGdtfSpec == before.originalMvrGdtfSpec);
        assert(after.gdtfMode == before.gdtfMode && after.gdtfSpec.empty());
        assert(after.fixtureIdText == before.fixtureIdText);
        assert(after.address == before.address && after.GetPosition() == before.GetPosition());
      }
    };
    check(Import(output));
    auto strict = CanonicalMvrExportOptions();
    strict.omitExtendedData = true;
    const auto interchange = root / "interchange.mvr";
    assert(exporter.ExportToFile(interchange.string(), strict));
    std::string document;
    assert(tests::zip::ReadEntry(interchange, "GeneralSceneDescription.xml", &document));
    tinyxml2::XMLDocument parsed;
    assert(parsed.Parse(document.data(), document.size()) == tinyxml2::XML_SUCCESS);
    if (auto *user = parsed.RootElement()->FirstChildElement("UserData"))
      for (auto *data = user->FirstChildElement("Data"); data; data = data->NextSiblingElement("Data"))
        assert(!data->FirstChild());
    assert(Import(interchange).fixtures.size() == original.fixtures.size());
    const auto project = root / "recovered.pstg";
    assert(config.SaveProject(project.string()));
    config.Reset();
    assert(config.LoadProject(project.string()));
    check(config.GetScene());
    config.Reset();
  }
}
// Checks actual selected resource identity, mode, UUIDs, patch, transform and other content.
void CheckScene(const MvrScene &scene, const std::map<int, std::string> &hashes) {
  assert(scene.fixtures.size() == 18 && scene.trusses.size() == 1 && scene.sceneObjects.size() == 1);
  assert(scene.groupObjects.contains(groupId) && scene.layers.contains(layerId));
  for (const auto &reference : {scene.trusses.at(trussId).symbolFile,
                              scene.sceneObjects.at(objectId).modelFile}) {
    const auto resource = PathUtils::ResolveSceneResourcePath(reference, PathUtils::PathFromUtf8(scene.basePath));
    assert(Bytes(resource) == tests::mvr_geometry::BuildTrussGeometry3ds());
  }
  for (int type = 1; type <= 3; ++type) {
    std::string shared;
    for (int instance = 0; instance < 6; ++instance) {
      const auto &fixture = scene.fixtures.at(FixtureId(type, instance));
      assert(fixture.uuid == FixtureId(type, instance));
      if (type <= 2) {
        assert(fixture.ModelFileName() == "Stage Spot.gdtf");
        assert(fixture.package.source == "share" && fixture.package.revisionId == std::to_string(type));
      } else {
        assert(fixture.ModelFileName() == "3.gdtf");
      }
      assert(fixture.originalMvrGdtfSpec == "original" + std::to_string(type) + ".gdtf");
      assert(fixture.instanceName == "Instance " + std::to_string(type) + "-" + std::to_string(instance));
      assert(fixture.layerUuid == layerId && fixture.parentGroupUuid == groupId);
      assert(fixture.gdtfMode == (instance % 2 ? "Extended 17" : "Basic"));
      assert(fixture.fixtureId == 7 && fixture.fixtureIdText == "007" && fixture.fixtureIdNumeric == 7);
      assert(fixture.unitNumber == 9 && fixture.dmxAddresses && fixture.dmxAddresses->networks.empty());
      assert(fixture.dmxAddresses->entries.size() == (type == 1 ? 1 : 2));
      if (type != 1)
        assert(fixture.dmxAddresses->entries.back() == (FixtureDmxAddress{"1", "2000"}));
      assert(fixture.address == "1." + std::to_string(type * 100 + instance * 17));
      assert((fixture.GetPosition() == std::array<float, 3>{123.0f, 456.0f, 789.0f}));
      const auto source = PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath));
      assert(FileImportUtils::ComputeFileSha256(source) == hashes.at(type));
      const auto profile = gdtf_resolution::ReadProfile(source);
      assert(profile.model == "Replacement" + std::to_string(type));
      assert(gdtf_resolution::HasMode(profile, fixture.gdtfMode));
      assert(profile.modes.size() == 2 && profile.modes[1].footprint == 17);
      if (shared.empty()) shared = PathUtils::BuildFilesystemIdentityKey(source);
      assert(shared == PathUtils::BuildFilesystemIdentityKey(source));
    }
  }
}
void CheckMvr(const fs::path &path, const std::map<int, std::string> &hashes) {
  std::string pathError;
  const auto names = tests::archive::ReadRawCentralDirectoryEntryNames(
      PathUtils::PathToUtf8(path), pathError);
  assert(pathError.empty() && !names.empty());
  for (const auto *expected : {"Stage Spot.gdtf", "Stage Spot_2.gdtf", "3.gdtf"})
    assert(std::count(names.begin(), names.end(), expected) == 1);
  for (const auto &name : names) {
    assert(name.find('\\') == std::string::npos);
    assert(tests::archive::NormalizePresentedArchivePath(name).ok);
  }
  std::map<std::string, int> expected;
  for (const auto &[type, hash] : hashes) expected[hash] = 0;
  for (const auto &entry : tests::zip::ReadEntries(path)) {
    assert(entry.name.find('\\') == std::string::npos);
    if (fs::path(entry.name).extension() != ".gdtf") continue;
    const auto hash = FileImportUtils::ComputeBytesSha256(entry.payload.data(), entry.payload.size());
    assert(expected.contains(hash)); // Neither A nor a dummy is acceptable.
    ++expected.at(hash);
  }
  for (const auto &[hash, count] : expected) assert(count == 1);
  const auto reopened = Import(path);
  CheckScene(reopened, hashes);
}
void CheckProject(const fs::path &path, const std::map<int, std::string> &hashes) {
  std::string embedded;
  assert(tests::zip::ReadEntry(path, "config.json"));
  assert(tests::zip::ReadEntry(path, "scene.mvr", &embedded));
  const auto mvr = path.parent_path() / "embedded.mvr";
  Write(mvr, embedded);
  CheckMvr(mvr, hashes);
}
} // namespace

void VerifyGdtfReplacementPersistence() {
  {
    MvrScene scene;
    for (int i = 0; i < 10; ++i) {
      Fixture fixture;
      fixture.uuid = std::to_string(i);
      fixture.typeName = "Shared Name";
      fixture.gdtfSpec = i < 9 ? "resource-a.gdtf" : "resource-b.gdtf";
      fixture.gdtfMode = i == 8 ? "Second mode" : "Mode";
      scene.fixtures.emplace(fixture.uuid, fixture);
    }
    const auto single = mvr::BuildFixtureShareRequests(scene, {"0"});
    assert(single.rows.size() == 1 && single.rowByUuid.size() == 1);
    const auto mixed = mvr::BuildFixtureShareRequests(scene, {"0", "1", "8", "9"});
    assert(mixed.rows.size() == 3 && mixed.rowByUuid.size() == 4);
    assert(mixed.rowByUuid.at("0") == mixed.rowByUuid.at("1"));
    assert(mixed.rowByUuid.at("0") != mixed.rowByUuid.at("9"));
    assert(mixed.rowByUuid.at("0") != mixed.rowByUuid.at("8"));
    gdtf_resolution::Resolution result;
    result.selected = {gdtf_resolution::Source::Catalog, "42", "package.gdtf", "Mode"};
    result.status = gdtf_resolution::Status::Proposed;
    assert(!fixture_replacement::Accepted(result));
    result.status = gdtf_resolution::Status::Downloaded;
    assert(!fixture_replacement::Accepted(result));
    result.applied = result.selected;
    assert(fixture_replacement::Accepted(result));
    result.status = gdtf_resolution::Status::Canceled;
    assert(!fixture_replacement::Accepted(result));
    auto fixture = scene.fixtures.at("0");
    gdtf::GdtfDmxModeNode mode;
    mode.footprintsByBreak[1] = 8;
    fixture.address = "1.510";
    assert(!fixture_replacement::ValidateReplacementPatch(fixture, mode, {}).empty());
    fixture.address = "1.1";
    fixture.dmxAddresses.emplace();
    fixture.dmxAddresses->entries = {{"0", "1.1"}, {"1", "2.1"}};
    assert(!fixture_replacement::ValidateReplacementPatch(fixture, mode, {}).empty());
    mode.footprintsByBreak[2] = 4;
    fixture.dmxAddresses->networks.push_back({"Port"});
    assert(!fixture_replacement::ValidateReplacementPatch(fixture, mode, {}).empty());
    assert(fixture_replacement::ValidateReplacementPatch(
        fixture, mode, fixture_network::WireNames{{"Port", 1}}).empty());
    int resolutions = 0;
    const auto choices = fixture_replacement::CollectChoices(scene, [&](const Fixture &fixture) {
      ++resolutions;
      return std::pair{fixture.gdtfSpec, fixture.gdtfSpec};
    });
    assert(resolutions == 2 && choices.size() == 3);
    assert(choices[0].reference == "resource-a.gdtf" && choices[0].mode == "Mode");
    assert(choices[1].reference == "resource-b.gdtf" && choices[1].mode == "Mode");
    assert(choices[2].reference == "resource-a.gdtf" && choices[2].mode == "Second mode");
  }

  const auto root = fs::temp_directory_path() / "perastage-replacement-persistence";
  fs::remove_all(root);
  fs::create_directories(root / "downloads");
  CheckMixedRetention(root);
  CheckMissingDefinitions(root);
  std::string fixtures;
  for (int type = 1; type <= 3; ++type)
    for (int instance = 0; instance < 6; ++instance)
      fixtures += "<Fixture uuid='" + FixtureId(type, instance) + "' name='Instance " + std::to_string(type) + "-" + std::to_string(instance) + "'><Matrix>{1,0,0}{0,1,0}{0,0,1}{123,456,789}</Matrix>"
          "<GDTFSpec>original" + std::to_string(type) + ".gdtf</GDTFSpec><GDTFMode>Basic</GDTFMode><Addresses><Address>" +
          std::to_string(type * 100 + instance * 17) + "</Address>" +
          // Type 1 also exercises the live editor's single-break replacement contract.
          (type == 1 ? "" : "<Address break='1'>2000</Address>") +
          "<Network geometry=''/></Addresses><FixtureID>007</FixtureID><FixtureIDNumeric>0</FixtureIDNumeric>"
          "<UnitNumber>9</UnitNumber><Protocols><Protocol/></Protocols></Fixture>";
  const auto geometry = "<Geometries><Geometry3D fileName='body.3ds'/></Geometries>";
  const auto xml = "<GeneralSceneDescription verMajor='1' verMinor='6'><Scene><Layers><Layer uuid='" +
      std::string(layerId) + "' name='Replacement test'><ChildList><GroupObject uuid='" + groupId +
      "'><ChildList>" + fixtures + "</ChildList></GroupObject><Truss uuid='" + trussId + "'>" + geometry +
      "</Truss><SceneObject uuid='" + objectId + "'>" + geometry +
      "</SceneObject></ChildList></Layer></Layers></Scene></GeneralSceneDescription>";
  const auto imported = root / "input.mvr";
  std::vector<std::pair<std::string, std::string>> entries = {
      {"GeneralSceneDescription.xml", xml}, {"body.3ds", tests::mvr_geometry::BuildTrussGeometry3ds()}};
  for (int type = 1; type <= 3; ++type) {
    const auto name = "original" + std::to_string(type) + ".gdtf";
    const auto source = root / "downloads" / name;
    // A and B share identity metadata but differ in actual package content.
    tests::gdtf::BuildMinimalValidFixture().WithDmxMode("Basic", "Root")
        .WithFixtureIdentity("Replacement" + std::to_string(type), "Manufacturer" + std::to_string(type),
            "60000000-0000-4000-8000-00000000000" + std::to_string(type)).WriteArchive(source);
    entries.emplace_back(name, Bytes(source));
  }
  Archive(imported, entries);
  auto &config = ConfigManager::Get();
  config.Reset();
  config.GetScene() = Import(imported);
  auto &scene = config.GetScene();
  {
    const std::vector<std::string> ids{FixtureId(1, 0), FixtureId(2, 1)};
    config.SetSelectedFixtures(ids);
    fixture_replacement::Batch changes;
    for (const auto &id : ids) {
      auto fixture = scene.fixtures.at(id);
      fixture.gdtfMode = "Changed";
      changes.emplace_back(id, std::move(fixture));
    }
    const auto other = scene.fixtures.at(FixtureId(1, 1)).gdtfMode;
    fixture_replacement::Commit(config, changes, ids);
    assert(config.CanUndo());
    config.Undo();
    for (const auto &id : ids) assert(scene.fixtures.at(id).gdtfMode != "Changed");
    assert(config.CanRedo());
    config.Redo();
    for (const auto &id : ids) assert(scene.fixtures.at(id).gdtfMode == "Changed");
    assert(scene.fixtures.at(FixtureId(1, 1)).gdtfMode == other);
    config.Undo();
  }
  mvr::MvrImportResourceResolver resolver(PathUtils::PathFromUtf8(scene.basePath));
  std::map<int, std::string> hashes;
  MvrImportResult result;
  result.scene = scene;
  auto choose = [&] {
    for (int type = 1; type <= 3; ++type) {
      const auto download = root / "downloads" / (std::to_string(type) + ".gdtf");
      Replacement(download, type);
      hashes[type] = *FileImportUtils::ComputeFileSha256(download);
      assert(gdtf_resolution::HasMode(gdtf_resolution::ReadProfile(download), "Extended 17"));
      std::string diagnostic;
      // Exercise download/local copy and the application-library external ownership path.
      const auto selected = type == 3 ? download : gdtf_resolution::CopyIntoScene(
          download, PathUtils::PathFromUtf8(scene.basePath), diagnostic);
      assert(!selected.empty());
      for (int instance = 0; instance < 6; ++instance) {
        auto &fixture = result.scene.fixtures.at(FixtureId(type, instance));
        fixture.gdtfSpec = resolver.MakeSceneRelative(selected);
        if (type <= 2)
          fixture.package = {fixture.gdtfSpec, "Stage Spot.gdtf", "share", std::to_string(type)};
        fixture.gdtfMode = instance % 2 ? "Extended 17" : "Basic";
      }
    }
  };
  std::string diagnostic;
  size_t available = 0;
  assert(mvr::ResolveBindings(result, resolver, choose, available, diagnostic));
  assert(available == 3 && diagnostic.empty());
  for (const auto &d : result.diagnostics)
    if (d.code == "gdtf_binding_rejected") std::fprintf(stderr, "%s\n", d.message.c_str());
  assert(std::count_if(result.diagnostics.begin(), result.diagnostics.end(),
                       [](const auto &d) { return d.code == "gdtf_retained"; }) == 18);
  scene = result.scene;
  auto &blocked = result.scene.fixtures.at(FixtureId(1, 0));
  const auto original = blocked;
  blocked.dmxAddresses->networks.push_back({"unavailable"});
  assert(mvr::ResolveBindings(result, resolver, [&] {
    blocked.gdtfSpec = result.scene.fixtures.at(FixtureId(2, 0)).gdtfSpec;
    blocked.gdtfMode = "Extended 17";
  }, available, diagnostic));
  assert(blocked.gdtfSpec == original.gdtfSpec && blocked.gdtfMode == original.gdtfMode);
  assert(result.diagnostics.back().code == "gdtf_binding_rejected");
  assert(blocked.dmxAddresses->networks.size() == 1 && blocked.address == original.address);
  result.scene.Clear(); // Release the test copy's resource lease before project close.
  fs::remove_all(root / "downloads");
  fs::remove(imported);
  CheckScene(scene, hashes);
  {
    runtime_storage::TemporaryWorkspace staging("fixture-share-test");
    std::string error;
    const auto id = FixtureId(1, 0);
    auto fixture = scene.fixtures.at(id);
    const auto path = gdtf_resolution::CopyIntoScene(
        PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath)),
        staging.Path(), error);
    assert(!path.empty());
    gdtf_resolution::Resolution result;
    result.status = gdtf_resolution::Status::Identical;
    result.applied = {gdtf_resolution::Source::Catalog, "1", PathUtils::PathToUtf8(path), "Basic"};
    result.packageNames[result.applied.path] = "Stage Spot.gdtf";
    assert(!fixture_replacement::Bind(fixture, result));
    fixture.gdtfMode = "Extended 17";
    assert(fixture_replacement::Bind(fixture, result));
    assert(fixture.gdtfSpec == scene.fixtures.at(id).gdtfSpec);
    assert(fixture.gdtfMode == "Basic");
    // All instances moving to a new binding must share one leased resource.
    result.status = gdtf_resolution::Status::Downloaded;
    fixture_replacement::Batch changes;
    std::vector<std::string> ids;
    for (int i = 0; i < 6; ++i) {
      ids.push_back(FixtureId(1, i));
      auto candidate = scene.fixtures.at(ids.back());
      result.applied.mode = candidate.gdtfMode;
      assert(fixture_replacement::Bind(candidate, result));
      changes.emplace_back(ids.back(), std::move(candidate));
    }
    config.SetSelectedFixtures(ids);
    fixture_replacement::Commit(config, changes, ids, staging.TransferToSceneLease());
    config.Undo();
    assert(scene.fixtures.at(id).gdtfSpec != result.applied.path);
    config.Redo();
    assert(scene.fixtures.at(id).gdtfSpec == result.applied.path);
    const auto leased = root / "leased.pstg";
    assert(config.SaveProject(leased.string()));
    CheckProject(leased, hashes);
    config.Undo();
  }
  // Simulate old Windows stored references even on a Unix test host.
  for (auto &[uuid, fixture] : scene.fixtures) {
    const auto portable = fixture.gdtfSpec;
    assert(portable.starts_with("resolved-gdtf/") && portable.find('\\') == std::string::npos);
    std::replace(fixture.gdtfSpec.begin(), fixture.gdtfSpec.end(), '/', '\\');
    assert(resolver.ResolveScenePath(portable) == resolver.ResolveScenePath(fixture.gdtfSpec));
  }
  const auto project = root / "first.pstg";
  assert(config.SaveProject(project.string()));
  CheckProject(project, hashes);
  const auto extraction = scene.basePath;
  config.Reset();
  assert(!fs::exists(extraction)); // Restart: no original/import/download workspace survives.
  fs::create_directories(root / "moved");
  const auto moved = root / "moved" / "first.pstg";
  fs::rename(project, moved);
  assert(config.LoadProject(moved.string()));
  CheckScene(config.GetScene(), hashes);
  const auto second = root / "second.pstg";
  assert(config.SaveProject(second.string()));
  CheckProject(second, hashes);
  config.Reset();
  assert(config.LoadProject(second.string()));
  CheckScene(config.GetScene(), hashes);
  const auto exported = root / "final.mvr";
  MvrExporter exporter;
  assert(exporter.ExportToFile(exported.string()));
  CheckMvr(exported, hashes);

  const auto validProject = Bytes(second), validExport = Bytes(exported);
  const auto binding = [&]() -> Fixture & {
    return config.GetScene().fixtures.at(FixtureId(1, 0));
  };
  const auto reference = binding().gdtfSpec;
  const auto mode = binding().gdtfMode;
  const auto selected = PathUtils::ResolveSceneResourcePath(reference, PathUtils::PathFromUtf8(config.GetScene().basePath));
  const auto selectedBytes = Bytes(selected);
  const auto recover = [&] {
    assert(config.SaveProject((root / "repair.pstg").string()));
    assert(exporter.ExportToFile((root / "repair.mvr").string()));
    assert(std::any_of(exporter.GetExportDiagnostics().begin(), exporter.GetExportDiagnostics().end(),
        [](const auto &item) { return item.code == MvrExportDiagnosticCode::GdtfFallbackUsed; }));
  };
  for (const auto &bad : {std::string("missing.gdtf"), std::string("..\\escape.gdtf"),
                         std::string("resolved-gdtf/../alias.gdtf"), std::string("missing-dir/") + reference}) {
    binding().gdtfSpec = bad;
    recover();
    assert(binding().gdtfSpec == bad && binding().gdtfMode == mode);
    assert(Bytes(second) == validProject && Bytes(exported) == validExport);
  }
  binding().gdtfSpec = reference;
  // Check real permission failures where the host filesystem enforces them.
  std::error_code permissionError;
  const auto permissions = fs::status(selected).permissions();
  fs::permissions(selected, fs::perms::none, permissionError);
  if (!permissionError) {
    std::ifstream probe(selected, std::ios::binary);
    if (!probe) {
      recover();
      assert(Bytes(second) == validProject);
    }
    fs::permissions(selected, permissions);
  }
  // Missing bytes and unreadable-as-file resources publish a provisional definition without changing the live selection.
  fs::remove(selected);
  recover();
  fs::create_directory(selected);
  recover();
  fs::remove(selected);
  Write(selected, "invalid archive");
  recover();
  assert(Bytes(second) == validProject && binding().gdtfSpec == reference && binding().gdtfMode == mode);
  Archive(selected, {{"../escaped.bin", "unsafe"}, {"description.xml", "<GDTF/>"}});
  recover();
  assert(Bytes(second) == validProject);
  Write(selected, selectedBytes);
  assert(config.SaveProject(second.string()));
  CheckProject(second, hashes);
  // Live replacements must outlive the download session and preserve unrelated selection.
  const auto liveProject = root / "live.pstg";
  const auto target = FixtureId(1, 0);
  const std::vector<std::string> selectedIds{FixtureId(2, 1), FixtureId(2, 0)};
  config.SetSelectedFixtures(selectedIds);
  const auto oldAddress = scene.fixtures.at(target).address;
  {
    namespace profiles = perastage::command::profiles;
    runtime_storage::TemporaryWorkspace staging("live-persistence");
    const auto path = staging.Path() / "Live.gdtf";
    Replacement(path, 4);
    const auto archive = gdtf::ReadGdtfArchive(path);
    assert(archive.Success());
    profiles::Package package;
    package.lease = staging.TransferToSceneLease();
    package.path = PathUtils::PathToUtf8(path);
    package.filename = "Live.gdtf";
    package.rid = "444";
    package.digest = *FileImportUtils::ComputeFileSha256(path);
    package.verify = [&] { return FileImportUtils::ComputeFileSha256(path) == package.digest; };
    package.description = gdtf::ReadGdtfDescription(archive.descriptionXml);
    package.modes = std::make_shared<gdtf::GdtfModeChannelDocument>(
        gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml));
    GuiProjectMutationHost host(config);
    scene_grouping::ObjectSelection selection;
    selection.fixtures = selectedIds;
    perastage::command::ExecutionContext context{scene, selection, host};
    auto plan = profiles::Prepare(context, package, "Extended 17", {target},
        [](const Fixture &) { return nullptr; }, config.GetRenderRevision(), config.GetSceneEpoch());
    assert(plan.error.empty() && plan.changes.size() == 1);
    assert(profiles::Publish(context, plan, package).undoEntryRecorded);
    assert(config.GetSelectedFixtures() == selectedIds);
  }
  assert(config.Undo() == "replace fixture profiles");
  assert(config.GetSelectedFixtures() == selectedIds);
  assert(scene.fixtures.at(target).gdtfMode == "Basic");
  assert(config.Redo() == "replace fixture profiles");
  assert(config.GetSelectedFixtures() == selectedIds);
  assert(config.SaveProject(liveProject.string()));
  config.Reset();
  assert(config.LoadProject(liveProject.string()));
  const auto &reopened = config.GetScene().fixtures.at(target);
  assert(reopened.package.revisionId == "444" && reopened.package.filename == "Live.gdtf");
  assert(reopened.gdtfMode == "Extended 17" && reopened.address == oldAddress);
  const auto file = PathUtils::ResolveSceneResourcePath(reopened.gdtfSpec,
      PathUtils::PathFromUtf8(config.GetScene().basePath));
  assert(gdtf_resolution::ReadProfile(file).model == "Replacement4");
  config.Reset();
  std::ofstream expected(root / "selected.sha256");
  for (const auto &[type, hash] : hashes) expected << type << ' ' << hash << '\n';
  assert(expected.good());
}

// CTest launches this phase in a new process, without any application caches.
void VerifyGdtfReplacementProcessReload() {
  const auto root = fs::temp_directory_path() / "perastage-replacement-persistence";
  std::ifstream expected(root / "selected.sha256");
  std::map<int, std::string> hashes;
  int type;
  std::string hash;
  while (expected >> type >> hash) hashes[type] = hash;
  expected.close();
  assert(hashes.size() == 3);
  auto &config = ConfigManager::Get();
  assert(config.LoadProject((root / "second.pstg").string()));
  CheckScene(config.GetScene(), hashes);
  MvrExporter exporter;
  const auto exported = root / "after-restart.mvr";
  assert(exporter.ExportToFile(exported.string()));
  CheckMvr(exported, hashes);
  config.Reset();
  fs::remove_all(root);
}
