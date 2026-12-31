#include "support/mvr_recovery_assertions.h"
#include "fixture_identifier_values.h"
#include "uuidutils.h"
/* This file is part of Perastage. */
#include "configmanager.h"
#include "inspection/xml_schema_validation.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "mvrscenemerger.h"
#include "mvr_identifier_preservation.h"
#include "mvr_export_preparation.h"
#include "scene_clipboard.h"
#include "scene_grouping.h"
#include "truss_instance_replacement.h"
#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"
#include "support/zip_test_utils.h"
#include <tinyxml2.h>
#include <wx/init.h>
#include <cassert>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;
constexpr auto fixtureId = "40000000-0000-4000-8000-000000000001";
constexpr auto secondId = "40000000-0000-4000-8000-000000000002";

static std::string Source() {
  const std::string geometry = "<Geometries><Geometry3D fileName='model.glb'/></Geometries>";
  std::string fixtures;
  for (const auto &id : {fixtureId, secondId})
    fixtures += "<Fixture uuid='" + std::string(id) + "' name='Light'>"
        "<GDTFSpec>fixture.gdtf</GDTFSpec><GDTFMode>Mode</GDTFMode>"
        "<FixtureID>" + (id == fixtureId ? std::string("  House &amp; 1  ") : "101") +
        "</FixtureID><FixtureIDNumeric>0</FixtureIDNumeric><UnitNumber>0</UnitNumber></Fixture>";
  return "<GeneralSceneDescription verMajor='1' verMinor='6' provider='IdentifierTest' providerVersion='1'>"
      "<Scene><Layers><Layer uuid='10000000-0000-4000-8000-000000000001' name='Rig'><ChildList>" + fixtures +
      "<Truss uuid='70000000-0000-4000-8000-000000000001' name='Different display name'>" + geometry +
      "<FixtureID>Truss tag</FixtureID><FixtureIDNumeric>0</FixtureIDNumeric></Truss>"
      "<Support uuid='80000000-0000-4000-8000-000000000001'>" + geometry +
      "<ChainLength>1000</ChainLength><FixtureID>Hoist tag</FixtureID><FixtureIDNumeric>0</FixtureIDNumeric></Support>"
      "<SceneObject uuid='60000000-0000-4000-8000-000000000001'>" + geometry +
      "<FixtureID/><FixtureIDNumeric>0</FixtureIDNumeric></SceneObject>"
      "</ChildList></Layer></Layers></Scene></GeneralSceneDescription>";
}

static MvrScene Import(const fs::path &path) {
  MvrImporter importer;
  MvrImportResult result;
  MvrImportOptions options;
  options.completeFixtureIds = false; // Exercise exact source preservation.
  options.promptConflicts = false;
  options.applyDictionary = false;
  assert(importer.ImportFromFile(path.string(), result, MvrImportMode::ParseOnly, options));
  return std::move(result.scene);
}

static void WriteSource(const fs::path &dir, const std::string &xml) {
  const auto gdtf = tests::archive::ReadBinaryFile((dir / "fixture.gdtf").string());
  std::string error;
  assert(tests::archive::WriteStoredZipWithRawNames(dir / "source.mvr",
      {{"GeneralSceneDescription.xml", xml}, {"model.glb", tests::gdtf::BuildMinimalValidGlb()},
       {"fixture.gdtf", std::string(gdtf.begin(), gdtf.end())}}, error));
}

static void CheckSelections(const fs::path &dir) {
  struct Case { const char *label, *number; int expected; };
  const Case cases[] = {
      {"101","101",101}, {"102","202",202}, {"103","0",103}, {"0","204",204},
      {"","205",205}, {"LX-106","206",206}, {"LX-107","0",0}, {"00108","208",208},
      {"109.1","209",209}, {"0","0",0}, {"","0",0}, {"112",nullptr,112},
      {"00113","113",113}, {"LX-12-114","0",0}, {" 115 ","0",115}, {"FOH-L","0",0},
      {"301","301",301}, {nullptr,"302",302}, {"303","",303}, {nullptr,nullptr,0},
      {"305"," ",305}, {"306","ABC",306}, {"307","-307",307}, {"103","12junk",103},
      {"-4","0",0}, {"12.3","0",0}, {"2147483648","0",0}, {"42","4294967296",42},
      {"00101",nullptr,101}, {" +2147483647 ","0",2147483647}};
  std::string xml = Source(), fixtures;
  std::vector<std::string> ids;
  for (const auto &c : cases) {
    ids.push_back(DeriveDeterministicUuid(std::to_string(ids.size())));
    fixtures += "<Fixture uuid='" + ids.back() + "'><GDTFSpec>fixture.gdtf</GDTFSpec><GDTFMode>Mode</GDTFMode>";
    if (c.label) fixtures += std::string("<FixtureID>") + c.label + "</FixtureID>";
    if (c.number) fixtures += std::string("<FixtureIDNumeric>") + c.number + "</FixtureIDNumeric>";
    fixtures += "<UnitNumber>77</UnitNumber></Fixture>";
  }
  xml.replace(xml.find("<Fixture "), xml.find("<Truss ") - xml.find("<Fixture "), fixtures);
  WriteSource(dir, xml);
  for (bool complete : {true, false}) for (bool conflicts : {false, true}) {
    MvrImportOptions options;
    options.applyDictionary = options.promptConflicts = false;
    options.completeFixtureIds = complete;
    options.normalizeFixtureIdConflicts = conflicts;
    MvrImportResult result;
    assert(MvrImporter().ImportFromFile((dir / "source.mvr").string(), result, MvrImportMode::ParseOnly, options));
    auto &scene = result.scene;
    assert(scene.fixtures.size() == ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
      const auto &f = scene.fixtures.at(ids[i]);
      assert(f.fixtureId == cases[i].expected && f.unitNumber == 77);
      assert(fixture_identity::Resolve(f).numeric == f.fixtureIdNumeric);
    }
    assert(scene.fixtures.at(ids[1]).fixtureIdText == (conflicts ? "202" : "102"));
    assert(scene.fixtures.at(ids[2]).fixtureIdNumeric == (complete ? 103 : 0));
    assert(scene.fixtures.at(ids[3]).fixtureIdText == (complete ? "204" : "0"));
    assert(scene.fixtures.at(ids[5]).fixtureIdText == (conflicts ? "206" : "LX-106"));
    assert(scene.fixtures.at(ids[12]).fixtureIdText == "00113");
    assert(scene.fixtures.at(ids[21]).fixtureIdNumeric == (complete ? 306 : 0));
    if (complete && !conflicts) {
      const auto path = (dir / "normalized.mvr").string();
      assert(MvrExporter().ExportCanonicalSnapshotToFile(scene, path));
      MvrImportResult again;
      assert(MvrImporter().ImportFromFile(path, again, MvrImportMode::ParseOnly, options));
      for (const auto &d : again.diagnostics) assert(!d.code.starts_with("fixture_id_"));
      for (const auto &[id, f] : scene.fixtures) {
        const auto &other = again.scene.fixtures.at(id);
        assert(other.fixtureId == f.fixtureId && other.fixtureIdText == f.fixtureIdText);
        assert(other.fixtureIdNumeric == f.fixtureIdNumeric && other.unitNumber == f.unitNumber);
      }
    }
    auto &edited = scene.fixtures.at(ids[1]);
    edited.fixtureId = 99;
    assert(fixture_identity::Resolve(edited).text == (conflicts ? "99" : "102"));
    assert(!result.diagnostics.empty());
  }
}

int main(int argc, char **argv) {
  wxInitializer initializer;
  assert(initializer.IsOk());
  const fs::path dir = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / "perastage_mvr_identifier_integrity";
  fs::create_directories(dir);
  tests::gdtf::BuildMinimalValidFixture().WithDmxMode("Mode", "Root").WriteArchive(dir / "fixture.gdtf");
  CheckSelections(dir);
  const auto xml = Source();
  using namespace perastage::inspection;
  assert(ValidateXmlAgainstSchema(xml, Mvr16Schema()).schema.status == ValidationStatus::Valid);
  WriteSource(dir, xml);
  auto scene = Import(dir / "source.mvr");
  assert(scene.fixtures.at(secondId).fixtureIdNumeric == 0);
  assert(scene.fixtures.at(fixtureId).fixtureIdText == "  House & 1  ");
  assert(scene.preservationIssues.empty());
  MvrExporter exporter;
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "unchanged.mvr").string()));
  auto &config = ConfigManager::Get();
  config.Reset();
  config.GetScene() = scene;
  assert(exporter.ExportToFile((dir / "canonical.mvr").string()));
  assert(config.SaveProject((dir / "roundtrip.pstg").string()));
  const auto extraction = scene.basePath;
  scene.Clear();
  config.Reset();
  assert(!fs::exists(extraction));
  assert(fs::remove(dir / "source.mvr"));
  assert(config.LoadProject((dir / "roundtrip.pstg").string()));
  assert(exporter.ExportToFile((dir / "second-canonical.mvr").string()));
  assert(config.SaveProject((dir / "second-cycle.pstg").string()));
  scene = config.GetScene();
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "reopened.mvr").string()));
  auto incoming = Import(dir / "reopened.mvr");
  auto &truss = scene.trusses.at("70000000-0000-4000-8000-000000000001");
  auto replacement = truss;
  replacement.fixtureIdText = "Unrelated type label";
  replacement.fixtureIdNumeric = 999;
  replacement.identifierSource.reset();
  replacement.unitNumber = 999;
  replacement.classing = "a0000000-0000-4000-8000-000000000001";
  replacement.model = "Replacement type";
  truss_instance::ReplaceType(truss, replacement);
  assert(truss.fixtureIdText == "Truss tag" && truss.fixtureIdNumeric == 0);
  assert(truss.identifierSource && !truss.identifierSource->unitNumberPresent);
  assert(truss.unitNumber == 0 && truss.model == "Replacement type");
  assert(truss.classing.empty());
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "replaced.mvr").string()));
  const auto merge = mvr::AnalyzeImportedSceneMerge(scene, incoming);
  mvr::ApplyImportedSceneMergeAtomically(scene, incoming, merge);
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "merged.mvr").string()));
  SelectionState selection;
  selection.SetSelectedFixtures({fixtureId});
  scene_clipboard::Service clipboard;
  assert(clipboard.Capture(scene, selection, 1));
  assert(clipboard.Paste(scene, 1).changed);
  scene_grouping::ObjectSelection group;
  group.fixtures = {fixtureId, secondId};
  assert(scene_grouping::GroupSelection(scene, group).changed);
  scene_grouping::TranslateTargets(scene, {{MvrNodeType::Fixture, fixtureId}}, {5, 6, 7});
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "operations.mvr").string()));
  scene.fixtures.at(fixtureId).fixtureId = 42;
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "edited.mvr").string()));
  scene.fixtures.at(fixtureId).fixtureId = 0;
  scene.fixtures.at(fixtureId).fixtureIdNumeric = 63;
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "numeric-edited.mvr").string()));
  scene.supports.at("80000000-0000-4000-8000-000000000001").unitNumber = 5;
  assert(exporter.ExportCanonicalSnapshotToFile(scene, (dir / "unit-edited.mvr").string()));
  const auto replaceAll = [](std::string text, const std::string &from, const std::string &to) {
    std::size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
      text.replace(at, from.size(), to);
      at += to.size();
    }
    return text;
  };
  auto units = replaceAll(xml, "</FixtureIDNumeric></Truss>", "</FixtureIDNumeric><UnitNumber>0</UnitNumber></Truss>");
  units = replaceAll(units, "</FixtureIDNumeric></Support>", "</FixtureIDNumeric><UnitNumber>0</UnitNumber></Support>");
  units = replaceAll(units, "</FixtureIDNumeric></SceneObject>", "</FixtureIDNumeric><UnitNumber>7</UnitNumber></SceneObject>");
  auto stale = xml;
  stale.insert(stale.find("<Scene>"), "<UserData><Data provider='Perastage' ver='1'>"
      "<ProjectFixtureMetadataMap schemaVersion='1.0'><ProjectFixtureMetadata uuid='" + std::string(fixtureId) +
      "' fixtureId='93' fixtureIdNumeric='999' fixtureIdText='stale' unitNumber='88'/>"
      "</ProjectFixtureMetadataMap></Data></UserData>");
  for (const auto &[name, variant] : std::vector<std::pair<std::string, std::string>>{
           {"units", units}, {"stale", stale},
           {"empty-containers", replaceAll(xml, "</UnitNumber>",
             "</UnitNumber><Protocols>&#x20;&#xA;&#x9;</Protocols>"
             "<Alignments> </Alignments><CustomCommands> </CustomCommands>"
             "<Overwrites> </Overwrites><Connections> </Connections><Mappings> </Mappings>")},
           {"empty", replaceAll(replaceAll(xml, "<FixtureID>  House &amp; 1  </FixtureID>", "<FixtureID/>"),
                                "<FixtureID>101</FixtureID>", "<FixtureID/>")},
           {"positive", replaceAll(replaceAll(xml, "Numeric>0", "Numeric>7"), "Number>0", "Number>+0007")},
           {"negative", replaceAll(replaceAll(xml, "Numeric>0", "Numeric>-6"), "Number>0", "Number>-6")}}) {
    if (name == "units" || name == "positive" || name == "empty" || name == "empty-containers") {
      const auto validation = ValidateXmlAgainstSchema(variant, Mvr16Schema());
      for (const auto &diagnostic : validation.schema.diagnostics)
        std::cerr << name << ": " << diagnostic.message << '\n';
      assert(validation.schema.status == ValidationStatus::Valid);
    }
    if (name == "negative")
      assert(ValidateXmlAgainstSchema(variant, Mvr16Schema()).schema.status == ValidationStatus::Invalid);
    WriteSource(dir, variant);
    fs::copy_file(dir / "source.mvr", dir / (name + "-source.mvr"), fs::copy_options::overwrite_existing);
    auto authored = Import(dir / "source.mvr");
    assert(authored.preservationIssues.empty());
    assert(exporter.ExportCanonicalSnapshotToFile(authored, (dir / (name + ".mvr")).string()));
    config.GetScene() = authored;
    assert(config.SaveProject((dir / (name + ".pstg")).string()));
    config.Reset();
    assert(config.LoadProject((dir / (name + ".pstg")).string()));
    assert(exporter.ExportToFile((dir / (name + "-reopened.mvr")).string()));
  }
  for (const auto &number : {"2147483648", "-2147483649", "12junk", "+-1"}) {
    WriteSource(dir, replaceAll(xml, "Numeric>0", std::string("Numeric>") + number));
    config.GetScene() = Import(dir / "source.mvr");
    const bool lexical = mvr_identifiers::IsIntegerLexical(number);
    auto result = tests::recovery::Export(exporter, config.GetScene(),
                                          dir / "wide.mvr", !lexical);
    if (lexical)
      assert(result.find(std::string(">") + number + "</FixtureIDNumeric>") !=
             std::string::npos);
    assert(config.SaveProject((dir / "repaired.pstg").string()));
    config.Reset();
    assert(config.LoadProject((dir / "repaired.pstg").string()));
    result = tests::recovery::Export(exporter, config.GetScene(),
                                     dir / "wide-reopened.mvr", false);
    if (lexical)
      assert(result.find(std::string(">") + number + "</FixtureIDNumeric>") !=
             std::string::npos);
    auto target = Import(dir / "canonical.mvr");
    mvr::MergeImportedSceneIntoCurrent(target, config.GetScene());
    tests::recovery::Export(exporter, target, dir / "wide-merged.mvr", false);
  }
  for (const auto &broken : {
      replaceAll(xml, "<UnitNumber>0</UnitNumber>", "<UnitNumber>0</UnitNumber><UnitNumber>1</UnitNumber>"),
      replaceAll(xml, "<FixtureID/>", "<FixtureID><Nested/>text</FixtureID>"),
      replaceAll(xml, "<UnitNumber>0</UnitNumber>", "<UnitNumber>2147483648</UnitNumber>")}) {
    WriteSource(dir, broken);
    auto repaired = Import(dir / "source.mvr");
    tests::recovery::Export(exporter, repaired, dir / "repaired-fields.mvr",
                            false);
  }
  WriteSource(dir, xml);
  const auto prepared = mvr_export_preparation::Prepare(Import(dir / "source.mvr"), CanonicalMvrExportOptions());
  std::string exported;
  assert(tests::zip::ReadEntry(dir / "unchanged.mvr", "GeneralSceneDescription.xml", &exported));
  tinyxml2::XMLDocument document;
  assert(document.Parse(exported.c_str()) == tinyxml2::XML_SUCCESS);
  const auto verify = [&] { return mvr_identifiers::CheckProjection(*document.RootElement(),
      prepared.scene, prepared.objectIds, prepared.fixtureUnitNumbers); };
  assert(verify().empty());
  const auto findFixture = [&](auto &&self, tinyxml2::XMLElement *node) -> tinyxml2::XMLElement * {
    if (std::string(node->Name()) == "Fixture") return node;
    for (auto *child = node->FirstChildElement(); child; child = child->NextSiblingElement())
      if (auto *found = self(self, child)) return found;
    return nullptr;
  };
  auto *fixture = findFixture(findFixture, document.RootElement()->FirstChildElement("Scene"));
  assert(fixture);
  fixture->FirstChildElement("FixtureIDNumeric")->SetText(123);
  assert(!verify().empty());
  std::cout << "Identifier preservation and source ownership passed\n";
}
