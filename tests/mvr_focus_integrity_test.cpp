#include "../viewer3d/loaderglb.h"
#include "support/mvr_recovery_assertions.h"
/* This file is part of Perastage. */
#include "configmanager.h"
#include "focus/focus_preferences.h"
#include "inspection/xml_schema_validation.h"
#include "layer_identity.h"
#include "matrixutils.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "mvrscenemerger.h"
#include "mvr_standard_preservation.h"
#include "scene_grouping.h"
#include "organization/fixture_focus.h"
#include "scene_node_operations.h"
#include "scene_clipboard.h"
#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"
#include "support/zip_test_utils.h"

#include <tinyxml2.h>
#include <wx/init.h>

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using namespace perastage::inspection;
constexpr auto layerId = "10000000-0000-4000-8000-000000000001";
constexpr auto groupId = "20000000-0000-4000-8000-000000000001";
constexpr auto focusId = "30000000-0000-4000-8000-000000000001";
constexpr auto secondFocusId = "30000000-0000-4000-8000-000000000002";

static std::string Wrap(const std::string &children, const std::string &aux = {}) {
  return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
      "<GeneralSceneDescription verMajor=\"1\" verMinor=\"6\" provider=\"IntegrityFixture\" providerVersion=\"1\">"
      "<UserData><Data provider=\"Foreign\" ver=\"1\"><Keep value=\"42\"/></Data></UserData>"
      "<Scene><Layers><Layer uuid=\"" + std::string(layerId) + "\" name=\"Rig\"><ChildList>" +
      children + "</ChildList></Layer></Layers><AUXData><Position uuid=\"50000000-0000-4000-8000-000000000001\" name=\"Front\"/>" + aux +
      "</AUXData></Scene></GeneralSceneDescription>";
}

static std::string FixtureXml(int id, const std::string &extra = {}) {
  return "<Fixture uuid=\"40000000-0000-4000-8000-00000000000" + std::to_string(id) +
      "\" name=\"Fixture " + std::to_string(id) + "\"><GDTFSpec>fixture.gdtf</GDTFSpec>"
      "<GDTFMode>Mode</GDTFMode><Focus>" + focusId + "</Focus>"
      "<DMXInvertPan>true</DMXInvertPan><DMXInvertTilt>true</DMXInvertTilt>"
      "<Position>50000000-0000-4000-8000-000000000001</Position><Function>Key light</Function><FixtureID>" + std::to_string(id) +
      "</FixtureID><FixtureIDNumeric>" + std::to_string(id) + "</FixtureIDNumeric>"
      "<UnitNumber>" + std::to_string(id) + "</UnitNumber>"
      "<Addresses><Address break=\"0\">513</Address></Addresses>"
      "<Color>0.314303,0.328065,87.699166</Color>"
      "<CustomIdType>2</CustomIdType><CustomId>45</CustomId>" + extra + "</Fixture>";
}

static std::string FocusXml(const char *id) {
  return "<FocusPoint uuid=\"" + std::string(id) + "\" name=\"Aim\">"
      "<Matrix>{0,1,0}{-1,0,0}{0,0,1}{100,200,300}</Matrix>"
      "<Geometries><Geometry3D fileName=\"target.glb\">"
      "<Matrix>{1,0,0}{0,1,0}{0,0,1}{7,8,9}</Matrix>"
      "</Geometry3D></Geometries></FocusPoint>";
}

static void WriteSource(const fs::path &dir, const std::string &xml, bool media = false,
                        std::string model = tests::gdtf::BuildMinimalValidGlb()) {
  const auto gdtf = tests::archive::ReadBinaryFile((dir / "fixture.gdtf").string());
  std::string error;
  std::vector<std::pair<std::string, std::string>> files{
      {"GeneralSceneDescription.xml", xml}, {"target.glb", std::move(model)},
      {"fixture.gdtf", std::string(gdtf.begin(), gdtf.end())}};
  if (media) files.emplace_back("media/screen.mov", "Synthetic media bytes");
  assert(tests::archive::WriteStoredZipWithRawNames(dir / "source.mvr", files, error));
}

static MvrScene Import(const fs::path &file) {
  MvrImporter importer;
  MvrImportResult result;
  MvrImportOptions options;
  options.promptConflicts = false;
  options.applyDictionary = false;
  assert(importer.ImportFromFile(file.string(), result, MvrImportMode::ParseOnly, options));
  return std::move(result.scene);
}

static void CheckSchema(const std::string &xml) {
  const auto full = ValidateXmlAgainstSchema(xml, Mvr16Schema());
  assert(full.xml.status == ValidationStatus::Valid);
  // The unmodified official XSD defines Data as empty although the published
  // format permits provider content. Record that disagreement explicitly.
  assert(full.schema.status == ValidationStatus::Invalid);
  tinyxml2::XMLDocument standard;
  assert(standard.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  standard.RootElement()->DeleteChild(standard.RootElement()->FirstChildElement("UserData"));
  tinyxml2::XMLPrinter printer;
  standard.Print(&printer);
  const auto structure = ValidateXmlAgainstSchema(printer.CStr(), Mvr16Schema());
  if (structure.schema.status != ValidationStatus::Valid)
    for (const auto &diagnostic : structure.schema.diagnostics)
      std::cerr << diagnostic.message << '\n';
  assert(structure.schema.status == ValidationStatus::Valid);
}

static void CheckExport(const fs::path &file, std::size_t focusCount = 2,
                        std::size_t fixtureCount = 2) {
  std::string xml;
  assert(tests::zip::ReadEntry(file, "GeneralSceneDescription.xml", &xml));
  CheckSchema(xml);
  tinyxml2::XMLDocument document;
  assert(document.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  std::unordered_set<std::string> focusUuids;
  std::vector<tinyxml2::XMLElement *> fixtures;
  const auto visit = [&](auto &&self, tinyxml2::XMLElement *node) -> void {
    if (std::string(node->Name()) == "FocusPoint") {
      focusUuids.insert(node->Attribute("uuid"));
      assert(node->FirstChildElement("Geometries"));
      assert(!node->FirstChildElement("FixtureID"));
    }
    if (std::string(node->Name()) == "Fixture") fixtures.push_back(node);
    for (auto *child = node->FirstChildElement(); child; child = child->NextSiblingElement())
      self(self, child);
  };
  visit(visit, document.RootElement());
  assert(focusUuids.size() == focusCount);
  assert(fixtures.size() == fixtureCount);
  for (auto *fixture : fixtures) {
    assert(focusUuids.contains(fixture->FirstChildElement("Focus")->GetText()));
    assert(std::string(fixture->FirstChildElement("Function")->GetText()) == "Key light");
    assert(std::string(fixture->FirstChildElement("DMXInvertPan")->GetText()) == "true");
    assert(std::string(fixture->FirstChildElement("DMXInvertTilt")->GetText()) == "true");
    assert(std::string(fixture->FirstChildElement("Color")->GetText()) == "0.314303,0.328065,87.699166");
    assert(fixture->FirstChildElement("CustomId")->IntText() == 45);
  }
  assert(xml.find("provider=\"Foreign\"") != std::string::npos);
}

static void CheckVideoRoundTrip(const fs::path &dir, ConfigManager &config, MvrExporter &exporter) {
  constexpr auto screen = "b0000000-0000-4000-8000-000000000001";
  constexpr auto projector = "b0000000-0000-4000-8000-000000000002";
  constexpr auto retained = "b0000000-0000-4000-8000-000000000003";
  const std::string geo = "<Geometries><Geometry3D fileName='target.glb'/></Geometries>";
  const auto tag = [](const char *name, const char *uuid) {
    return "<" + std::string(name) + " uuid='" + uuid + "' name='Video'>";
  };
  const auto xml = Wrap(
      tag("VideoScreen", screen) + geo +
      "<Sources><Source type='File' linkedGeometry='Display'>media/screen.mov</Source>"
      "<Source type='NDI' linkedGeometry='Display2'>Office source</Source></Sources>"
      "<Function>Backdrop</Function><GDTFSpec>fixture.gdtf</GDTFSpec>"
      "<GDTFMode>Mode</GDTFMode><CastShadow>false</CastShadow>"
      "<Addresses><Address break='0'>513</Address><Address break='1'>2048</Address></Addresses>"
      "<FixtureID>Screen A</FixtureID><FixtureIDNumeric>0</FixtureIDNumeric></VideoScreen>" +
      tag("Projector", projector) + geo +
      "<Projections><Projection><Source type='CITP' linkedGeometry='Beam'>Input</Source>"
      "<ScaleHandeling Enum='KeepSizeCenter'/></Projection></Projections><FixtureID>Projector</FixtureID></Projector>" +
      tag("VideoScreen", retained) + geo + "<ChildList>" + FocusXml(secondFocusId) +
      "</ChildList><FixtureID>Retained</FixtureID></VideoScreen>");
  CheckSchema(xml);
  WriteSource(dir, xml, true);
  auto scene = Import(dir / "source.mvr");
  assert(!scene.sceneObjects.contains(retained));
  assert(scene.sceneObjects.at(screen).kind == SceneObjectKind::VideoScreen);
  assert(scene.sceneObjects.at(projector).kind == SceneObjectKind::Projector);
  auto &value = *scene.sceneObjects.at(screen).video;
  assert(value.addresses && value.addresses->entries.size() == 2 && value.castShadow == false);
  assert(value.sources->at(0).type == MvrVideoSourceType::File);
  assert(scene.sceneObjects.at(projector).video->projections.front().scaling.front() ==
         MvrProjectionScale::KeepSizeCenter);
  value.sources->at(1).value = "Edited source";
  scene.sceneObjects.at(screen).name = "Edited screen";
  config.Reset();
  config.GetScene() = scene;
  const auto extraction = scene.basePath;
  assert(config.SaveProject((dir / "video.pstg").string()));
  scene.Clear();
  config.Reset();
  assert(!fs::exists(extraction));
  assert(config.LoadProject((dir / "video.pstg").string()));
  const auto output = dir / "video.mvr";
  assert(exporter.ExportCanonicalSnapshotToFile(config.GetScene(), output.string()));
  std::string exported;
  assert(tests::zip::ReadEntry(output, "GeneralSceneDescription.xml", &exported));
  CheckSchema(exported);
  assert(exported.find("Edited source") != std::string::npos && exported.find("Office source") == std::string::npos);
  assert(exported.find("<ChildList>") != std::string::npos && exported.find(retained) != std::string::npos);
  const auto reopened = Import(output);
  const auto &device = *reopened.sceneObjects.at(screen).video;
  assert(device.addresses->entries[1].value == "2048");
  assert(device.gdtfSpec && device.gdtfMode == "Mode");
  std::string definition;
  assert(tests::zip::ReadEntry(output, *device.gdtfSpec, &definition) && !definition.empty());
  const auto *source = device.sources ? &device.sources->front() : nullptr;
  assert(source && source->type == MvrVideoSourceType::File);
  std::string bytes;
  assert(tests::zip::ReadEntry(output, source->value, &bytes) && bytes == "Synthetic media bytes");
  const perastage::scene_identity::ObjectReference nested{
      perastage::scene_identity::ObjectKind::SceneObject, secondFocusId};
  const perastage::scene_access::Index access(reopened, {});
  assert(access.Validate(std::span(&nested, 1), false, false));

  auto failed = reopened;
  failed.sceneObjects.at(screen).video->sources->front().value = "missing-file.mov";
  assert(!exporter.ExportCanonicalSnapshotToFile(failed, output.string()));
  std::string unchanged;
  assert(tests::zip::ReadEntry(output, "GeneralSceneDescription.xml", &unchanged) && unchanged == exported);

  auto merged = reopened;
  const auto merge = mvr::MergeImportedSceneIntoCurrent(merged, reopened);
  assert(merge.sceneObjectsAdded == reopened.sceneObjects.size());
  assert(exporter.ExportCanonicalSnapshotToFile(merged, (dir / "video-merged.mvr").string()));
  const auto independent = Import(dir / "video-merged.mvr");
  assert(std::ranges::count_if(independent.sceneObjects, [](const auto &entry) {
    return entry.second.kind == SceneObjectKind::VideoScreen;
  }) == 2);
}

static void CheckFocusEdits(MvrScene scene) {
  using namespace perastage;
  std::vector<scene_identity::ObjectReference> fixtures;
  for (const auto &[id, fixture] : scene.fixtures)
    fixtures.push_back({scene_identity::ObjectKind::Fixture, id});
  const auto first = fixtures.front();
  scene.classes["locked"].name = "Locked";
  scene.fixtures.at(first.uuid).classing = "locked";
  scene_access::Flags flags;
  flags.locked.insert({query::OrganizationKind::Class, "locked"});
  const scene_access::Index locked(scene, flags), open(scene, {});
  const auto &fixture = scene.fixtures.at(first.uuid);
  const auto transform = fixture.transform;
  int commits = 0;
  auto before = [&] { ++commits; };
  assert(!organization::SetFixtureFocus(scene, locked, fixtures, secondFocusId, before));
  assert(organization::SetFixtureFocus(scene, open, fixtures, secondFocusId, before));
  assert(fixture.transform.o == transform.o && fixture.transform.u == transform.u);
  assert(fixture.focus == secondFocusId && commits == 1);
  const std::vector<scene_grouping::SceneTransformTarget> removing{{MvrNodeType::SceneObject, secondFocusId}};
  assert(scene_node_operations::SurvivingFocusDependents(scene, removing).size() == fixtures.size());
  assert(!scene_node_operations::RemoveNodes(scene, removing).changed);
  assert(scene_node_operations::RemoveNodes(scene, removing, true).changed);
  assert(fixture.focus.empty());
}

static void CheckCreatedEntitiesRoundTrip(const fs::path &dir, ConfigManager &config,
                                       MvrExporter &exporter) {
  config.Reset();
  auto &scene = config.GetScene();
  auto &layer = scene.layers[layerId];
  layer.uuid = layerId;
  layer.name = "Rig";
  SceneObject point;
  point.kind = SceneObjectKind::FocusPoint;
  point.uuid = focusId;
  point.name = "Placed focus point";
  layerdomain::AssignLayer(scene, point, layerId);
  point.localTransform = MatrixUtils::Identity();
  point.localTransform.o = {1250, -2350, 100};
  point.hasLocalTransform = true;
  point.transform = point.localTransform;
  Matrix scale = MatrixUtils::Identity();
  scale.u[0] = scale.v[1] = scale.w[2] = 0.1f;
  point.geometries.emplace_back("primitive:sphere", scale);
  scene.sceneObjects.emplace(point.uuid, point);
  const auto screenId = "60000000-0000-4000-8000-000000000001";
  const auto projectorId = "60000000-0000-4000-8000-000000000002";
  for (const auto kind : {SceneObjectKind::VideoScreen, SceneObjectKind::Projector}) {
    const bool screen = kind == SceneObjectKind::VideoScreen;
    SceneObject device;
    device.kind = kind;
    device.uuid = screen ? screenId : projectorId;
    device.name = MvrSceneObjectType(kind);
    layerdomain::AssignLayer(scene, device, layerId);
    device.video.emplace().fixtureIdNumeric = 0;
    device.geometries.emplace_back("primitive:cube", MatrixUtils::Identity());
    scene.sceneObjects.emplace(device.uuid, device);
  }

  const auto project = dir / "created-focus.pstg";
  assert(config.SaveProject(project.string()));
  config.Reset();
  assert(config.LoadProject(project.string()));
  const auto &reopened = config.GetScene().sceneObjects.at(focusId);
  assert(reopened.kind == SceneObjectKind::FocusPoint);
  assert(reopened.transform.o == point.transform.o);
  assert(config.GetScene().sceneObjects.at(screenId).kind == SceneObjectKind::VideoScreen);
  assert(config.GetScene().sceneObjects.at(projectorId).kind == SceneObjectKind::Projector);

  const auto archive = dir / "created-focus.mvr";
  assert(exporter.ExportCanonicalSnapshotToFile(config.GetScene(), archive.string()));
  std::string xml;
  assert(tests::zip::ReadEntry(archive, "GeneralSceneDescription.xml", &xml));
  CheckSchema(xml);
  tinyxml2::XMLDocument document;
  assert(document.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  const auto *layers = document.RootElement()->FirstChildElement("Scene")->FirstChildElement("Layers");
  const auto *rig = layers->FirstChildElement("Layer");
  while (rig && !rig->Attribute("uuid", layerId)) rig = rig->NextSiblingElement("Layer");
  assert(rig);
  const auto *children = rig->FirstChildElement("ChildList");
  assert(children);
  const auto *screen = children->FirstChildElement("VideoScreen");
  const auto *projector = children->FirstChildElement("Projector");
  const auto *focus = children->FirstChildElement("FocusPoint");
  assert(screen && screen->Attribute("uuid", screenId));
  assert(projector && projector->Attribute("uuid", projectorId));
  assert(projector->FirstChildElement("Projections"));
  assert(focus && focus->Attribute("uuid", focusId));
  assert(!focus->FirstChildElement("GDTFSpec"));
  for (const auto *node : {focus, screen, projector}) {
    const auto *geometries = node->FirstChildElement("Geometries");
    assert(geometries);
    const auto *geometry = geometries->FirstChildElement("Geometry3D");
    assert(geometry && geometry->Attribute("fileName"));
    const std::string file = geometry->Attribute("fileName");
    assert(file.ends_with(".glb"));
    std::string glb;
    assert(tests::zip::ReadEntry(archive, file, &glb) && glb.starts_with("glTF"));
  }

  auto missing = config.GetScene();
  missing.sceneObjects.at(focusId).geometries.front().modelFile = "missing-focus-shape.glb";
  assert(std::ranges::any_of(mvr::CheckStandardPreservation(missing), [](const auto &diagnostic) {
    return diagnostic.code == MvrExportDiagnosticCode::ResourceMissing &&
           diagnostic.objectIdentity == focusId &&
           diagnostic.resourceName == "missing-focus-shape.glb";
  }));
}

void CheckLegacyScreen(const std::filesystem::path &dir);
void CheckScreenRoundTrip(const std::filesystem::path &dir);

int main(int argc, char **argv) {
  wxInitializer initializer;
  assert(initializer.IsOk());
  const fs::path dir = argc > 1 ? fs::path(argv[1]) :
      fs::temp_directory_path() / "perastage_mvr_focus_integrity";
  fs::create_directories(dir);
  tests::gdtf::BuildMinimalValidFixture().WithDmxMode("Mode", "Root").WriteArchive(dir / "fixture.gdtf");
  const std::string sourceXml = Wrap("<GroupObject uuid=\"" + std::string(groupId) +
      "\" name=\"Nested\"><Matrix>{1,0,0}{0,1,0}{0,0,1}{1000,2000,3000}</Matrix>"
      "<ChildList><GroupObject uuid=\"20000000-0000-4000-8000-000000000002\" name=\"Inner\">"
      "<Matrix>{1,0,0}{0,1,0}{0,0,1}{10,20,30}</Matrix><ChildList>" + FocusXml(focusId) +
      "</ChildList></GroupObject>" + FixtureXml(1) + FixtureXml(2) +
      "</ChildList></GroupObject>" + FocusXml(secondFocusId));
  CheckSchema(sourceXml);
  {
    auto truncated = tests::gdtf::BuildMinimalValidGlb();
    truncated.pop_back();
    WriteSource(dir, sourceXml, false, truncated);
    auto damaged = Import(dir / "source.mvr");
    const auto model = fs::path(damaged.basePath) / "target.glb";
    Mesh mesh;
    assert(fs::exists(model) && !LoadGLB(model.string(), mesh, nullptr, false));
    assert(damaged.sceneObjects.at(focusId).transform.o[0] == 1110);
    assert(damaged.fixtures.size() == 2);
  }
  WriteSource(dir, sourceXml);
  MvrScene scene = Import(dir / "source.mvr");
  MvrExporter exporter;
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "unchanged.mvr").string()));
  CheckExport(dir / "unchanged.mvr");
  // This first export check also runs against the pre-fix serializer.
  if (argc > 2 && std::string(argv[2]) == "regression") return 0;
  assert(scene.preservationIssues.empty());
  assert(scene.sceneObjects.at(focusId).kind == SceneObjectKind::FocusPoint);
  assert(scene.sceneObjects.at(focusId).transform.o[0] == 1110);
  scene.fixtures.begin()->second.instanceName = "Edited fixture";
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "edited.mvr").string()));
  CheckExport(dir / "edited.mvr");
  auto &config = ConfigManager::Get();
  config.Reset();
  config.GetScene() = scene;
  assert(config.SaveProject((dir / "roundtrip.pstg").string()));
  namespace focus = perastage::focus;
  config.SetValue(focus::kMode, "all");
  config.SetValue(focus::kWholeModel, "1");
  config.SetValue(focus::kLines, "never");
  assert(!config.IsDirty());
  assert(config.SaveProject((dir / "roundtrip.pstg").string()));
  std::string savedConfig;
  assert(tests::zip::ReadEntry(dir / "roundtrip.pstg", "config.json", &savedConfig));
  for (const auto *key : focus::kPersonalKeys)
    assert(savedConfig.find(key) == std::string::npos);
  const auto originalExtraction = scene.basePath;
  scene.Clear();
  config.Reset();
  assert(!fs::exists(originalExtraction));
  assert(config.LoadProject((dir / "roundtrip.pstg").string()));
  assert(config.GetValue(focus::kMode) == "all" && config.GetValue(focus::kLines) == "never");
  assert(exporter.ExportCanonicalSnapshotToFile(config.GetScene(), (dir / "reopened.mvr").string()));
  CheckExport(dir / "reopened.mvr");
  MvrScene reimported = Import(dir / "reopened.mvr");
  assert(exporter.ExportCanonicalSnapshotToFile(reimported, (dir / "repeated.mvr").string()));
  CheckExport(dir / "repeated.mvr");
  scene = Import(dir / "reopened.mvr");
  const auto merged = mvr::MergeImportedSceneIntoCurrent(scene, reimported);
  assert(merged.sceneObjectsAdded == 2);
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "merged.mvr").string()));
  CheckExport(dir / "merged.mvr", 4, 4);
  scene_grouping::TranslateTargets(scene, {{MvrNodeType::GroupObject, groupId}}, {5, 6, 7});
  assert(scene.sceneObjects.at(focusId).transform.o[0] == 1115);
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "transformed.mvr").string()));
  CheckExport(dir / "transformed.mvr", 4, 4);
  MvrScene copied = Import(dir / "reopened.mvr");
  SelectionState selected;
  const auto fixtureUuid = copied.fixtures.begin()->first;
  selected.SetSelectedFixtures({fixtureUuid});
  selected.SetSelectedSceneObjects({focusId});
  scene_clipboard::Service clipboard;
  assert(clipboard.Capture(copied, selected, 1));
  const auto paste = clipboard.Paste(copied, 1);
  assert(paste.changed);
  assert(copied.fixtures.at(paste.uuidRemap.at(fixtureUuid)).focus == paste.uuidRemap.at(focusId));
  assert(copied.sceneObjects.at(paste.uuidRemap.at(focusId)).kind == SceneObjectKind::FocusPoint);
  assert(exporter.ExportCanonicalSnapshotToFile(copied, (dir / "copied.mvr").string()));
  CheckExport(dir / "copied.mvr", 3, 3);
  scene_grouping::ObjectSelection grouping;
  grouping.sceneObjects = {secondFocusId, paste.uuidRemap.at(focusId)};
  const auto group = scene_grouping::GroupSelection(copied, grouping);
  assert(group.changed);
  assert(exporter.ExportCanonicalSnapshotToFile(copied, (dir / "grouped.mvr").string()));
  CheckExport(dir / "grouped.mvr", 3, 3);
  // Omit only a dangling Focus relationship, retaining all other fixtures.
  MvrScene dangling = reimported;
  dangling.sceneObjects.erase(focusId);
  std::vector<uint8_t> bytes{1, 2, 3};
  auto repaired =
      tests::recovery::Export(exporter, dangling, dir / "repaired-focus.mvr");
  assert(tests::recovery::Count(repaired, "Focus") == 0);
  MvrScene missing = reimported;
  missing.sceneObjects.at(focusId).geometries.front().modelFile = "absent.glb";
  assert(
      tests::recovery::Count(
          tests::recovery::Export(exporter, missing, dir / "missing-model.mvr"),
          "FocusPoint") == 2);
  std::string missingSource = Wrap(FocusXml(focusId));
  missingSource.replace(missingSource.find("target.glb"), 10, "absent.glb");
  WriteSource(dir, missingSource);
  tests::recovery::Export(exporter, Import(dir / "source.mvr"),
                          dir / "repaired-source.mvr");
  for (const auto &extra : {"<Alignments><Alignment geometry=\"Beam\" up=\"0,0,1\" direction=\"0,0,-1\"/></Alignments>",
                             "<Protocols><Protocol type=\"Art-Net\"/></Protocols>"}) {
    WriteSource(dir, Wrap(FocusXml(focusId) + FixtureXml(1, extra)));
    MvrScene retained = Import(dir / "source.mvr");
    assert(!retained.preservationIssues.empty());
    config.GetScene() = retained;
    const auto copy = dir / "retained-fields.pstg";
    assert(config.SaveProject(copy.string()) &&
           config.LoadProject(copy.string()));
    const auto output = dir / "retained-fields.mvr";
    assert(exporter.ExportCanonicalSnapshotToFile(config.GetScene(),
                                                  output.string()));
    CheckExport(output, 1, 1);
    std::string xml;
    assert(tests::zip::ReadEntry(output, "GeneralSceneDescription.xml", &xml));
    tinyxml2::XMLDocument actual, expected;
    assert(actual.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
    assert(expected.Parse(extra) == tinyxml2::XML_SUCCESS);
    bool found = false;
    const auto check = [&](auto &&self, tinyxml2::XMLElement *node) -> void {
      if (std::string(node->Name()) == expected.RootElement()->Name()) {
        tinyxml2::XMLPrinter first(nullptr, true), second(nullptr, true);
        node->Accept(&first);
        expected.RootElement()->Accept(&second);
        found |= std::string(first.CStr()) == second.CStr();
      }
      for (auto *child = node->FirstChildElement(); child;
           child = child->NextSiblingElement())
        self(self, child);
    };
    check(check, actual.RootElement());
    assert(found);
    auto merged = reimported;
    mvr::MergeImportedSceneIntoCurrent(merged, retained);
    assert(exporter.ExportCanonicalSnapshotToBuffer(merged, bytes));
  }
  MvrScene future;
  future.versionMinor = 7;
  tests::recovery::Export(exporter, future, dir / "future.mvr");
  std::string futureSource = sourceXml;
  futureSource.replace(futureSource.find("verMinor=\"6\""), 12, "verMinor=\"7\"");
  WriteSource(dir, futureSource);
  tests::recovery::Export(exporter, Import(dir / "source.mvr"),
                          dir / "repaired-source.mvr");
  WriteSource(dir, Wrap("<FocusPoint uuid=\"" + std::string(focusId) + "\"><Geometries/></FocusPoint>"));
  assert(exporter.ExportCanonicalSnapshotToFile(Import(dir / "source.mvr"), (dir / "empty.mvr").string()));
  CheckExport(dir / "empty.mvr", 1, 0);
  std::string legacy = Wrap(FocusXml(focusId) + FocusXml(secondFocusId));
  legacy.replace(legacy.find("verMinor=\"6\""), 12, "verMinor=\"5\"");
  WriteSource(dir, legacy);
  assert(exporter.ExportCanonicalSnapshotToFile(Import(dir / "source.mvr"), (dir / "legacy.mvr").string()));
  CheckExport(dir / "legacy.mvr", 2, 0);
  CheckFocusEdits(reimported);
  CheckVideoRoundTrip(dir, config, exporter);
  CheckCreatedEntitiesRoundTrip(dir, config, exporter);
  CheckScreenRoundTrip(dir);
  CheckLegacyScreen(dir);
  WriteSource(dir, sourceXml);
  std::cout << "Focus and video preservation, editing, PSTG and merge checks passed\n";
}
