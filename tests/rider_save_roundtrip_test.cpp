#include <cassert>
#include <filesystem>
#include <wx/init.h>

#include "configmanager.h"
#include "native_pipe.h"
#include "riderimporter.h"
#include "gdtfdictionary.h"
#include "properties/screen_geometry.h"

#include "mvrexporter.h"
#include "mvrimporter.h"
#include "support/archive_entry_test_utils.h"
#include "support/zip_test_utils.h"
#include <fstream>
#include <tinyxml2.h>

namespace {
void CheckPipeArchive(const std::filesystem::path &path, const std::string &id,
                      MvrTrussGeometryAuthority authority) {
  MvrExportOptions options;
  options.trussGeometryAuthority = authority;
  assert(MvrExporter().ExportToFile(path.string(), options));
  std::string xml;
  assert(tests::zip::ReadEntry(path, "GeneralSceneDescription.xml", &xml));
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  auto *node = doc.RootElement()
                   ->FirstChildElement("Scene")
                   ->FirstChildElement("Layers")
                   ->FirstChildElement("Layer");
  tinyxml2::XMLElement *truss = nullptr;
  for (; node && !truss; node = node->NextSiblingElement("Layer")) {
    auto *children = node->FirstChildElement("ChildList");
    if (!children)
      continue;
    for (auto *t = children->FirstChildElement("Truss"); t;
         t = t->NextSiblingElement("Truss"))
      if (t->Attribute("uuid", id.c_str()))
        truss = t;
  }
  assert(truss);
  auto *geometry = truss->FirstChildElement("Geometries");
  assert(geometry);
  auto *visual = geometry->FirstChildElement("Geometry3D");
  if (authority == MvrTrussGeometryAuthority::MvrGeometry) {
    assert(visual && !visual->NextSiblingElement());
    assert(tests::zip::ReadEntry(path, visual->Attribute("fileName")));
  } else
    assert(!visual);
  auto *metadata = doc.RootElement()->FirstChildElement("UserData");
  assert(metadata);
  auto *data = metadata->FirstChildElement("Data");
  while (data && !data->FirstChildElement("TrussInfoMap"))
    data = data->NextSiblingElement("Data");
  assert(data);
  auto *info =
      data->FirstChildElement("TrussInfoMap")->FirstChildElement("TrussInfo");
  while (info && !info->Attribute("uuid", id.c_str()))
    info = info->NextSiblingElement("TrussInfo");
  assert(info && info->FirstChildElement("NativePipe"));
  auto *spec = truss->FirstChildElement("GDTFSpec");
  if (visual) {
    assert(!spec && !truss->FirstChildElement("GDTFMode"));
    spec = info->FirstChildElement("AuxGdtf");
  }
  assert(spec && spec->GetText());
  std::string bytes;
  assert(tests::zip::ReadEntry(path, spec->GetText(), &bytes));
  auto gdtf = path;
  gdtf.replace_extension(".gdtf");
  std::ofstream(gdtf, std::ios::binary).write(bytes.data(), bytes.size());
  std::string description, glb;
  assert(tests::zip::ReadEntry(gdtf, "description.xml", &description));
  assert(tests::zip::ReadEntry(gdtf, "models/gltf/main.glb", &glb) &&
         glb.starts_with("glTF"));
  tinyxml2::XMLDocument definition;
  assert(definition.Parse(description.c_str()) == tinyxml2::XML_SUCCESS);
  auto *fixture = definition.RootElement()->FirstChildElement("FixtureType");
  assert(!fixture->FirstChildElement("PhysicalDescriptions"));
  auto *model =
      fixture->FirstChildElement("Models")->FirstChildElement("Model");
  assert(model->Attribute("File", "main") &&
         model->FloatAttribute("Length") == 5.555f);
  assert(model->FloatAttribute("Width") == 0.048f &&
         model->FloatAttribute("Height") == 0.048f);
  auto *tube =
      fixture->FirstChildElement("Geometries")->FirstChildElement("Structure");
  assert(tube && tube->Attribute("StructureType", "Detail") &&
         tube->Attribute("CrossSectionType", "Tube"));
  assert(tube->FloatAttribute("CrossSectionHeight") == 0.048f);
  assert(tube->FloatAttribute("CrossSectionWallThickness") == 0.002f);
  assert(!tube->Attribute("TrussCrossSection") &&
         !tube->Attribute("LinkedGeometry"));
  auto *mode =
      fixture->FirstChildElement("DMXModes")->FirstChildElement("DMXMode");
  assert(mode->Attribute("Geometry", tube->Attribute("Name")));
  if (!visual)
    assert(mode->Attribute("Name",
                           truss->FirstChildElement("GDTFMode")->GetText()));
  auto check = [&](bool native) {
    MvrImportResult result;
    MvrImportOptions read;
    read.promptConflicts = false;
    read.applyDictionary = false;
    assert(MvrImporter().ImportFromFile(path.string(), result,
                                        MvrImportMode::ParseOnly, read));
    auto &pipe = result.scene.trusses.at(id);
    assert(pipe.nativePipe.has_value() == native);
    assert(!pipe.symbolFile.empty() && pipe.widthMm == 48);
  };
  check(true);
  if (authority == MvrTrussGeometryAuthority::Gdtf) {
    const auto entries = tests::zip::ReadEntries(path);
    auto rejected = [&] {
      tinyxml2::XMLPrinter printer;
      doc.Print(&printer);
      std::vector<std::pair<std::string, std::string>> files;
      for (const auto &entry : entries)
        if (!entry.isDirectory)
          files.emplace_back(entry.name,
                             entry.name == "GeneralSceneDescription.xml"
                                 ? printer.CStr()
                                 : entry.payload);
      std::string error;
      assert(tests::archive::WriteStoredZipWithRawNames(path, files, error));
      check(false);
    };
    auto *record = info->FirstChildElement("NativePipe");
    record->SetAttribute("version", "2");
    rejected();
    record->SetAttribute("version", "1");
    record->SetAttribute("diameterMm", "58");
    rejected();
    record->SetAttribute("diameterMm", "48");
    data->SetAttribute("provider", "Unrelated");
    rejected();
    doc.RootElement()->DeleteChild(metadata);
    rejected();
  }
  std::filesystem::remove(gdtf);
  std::filesystem::remove(path);
}
} // namespace

void CheckLiveBuild(const std::filesystem::path &library);
int main(int argc, char **argv) {
  wxInitializer initializer;
  assert(initializer.IsOk());
  assert(argc >= 2);
  if (argc == 3 && std::string(argv[1]) == "--live-build") {
    CheckLiveBuild(argv[2]);
    return 0;
  }

  auto &cfg = ConfigManager::Get();
  cfg.Reset();
  const auto source = std::filesystem::path(argv[1]).parent_path() /
                      "rider_aurora_tour_2026.txt";
  auto analysis = RiderImporter::AnalyzeText(RiderImporter::LoadText(source.string()));
  RiderImporter::ImportPlan resolved;
  const std::string file = "Martin@Rush_Par_2_RGBW_Zoom@Perastage.gdtf";
  const auto library = std::filesystem::path(std::getenv("PERASTAGE_LIBRARY_PATH"));
  const auto package = library / "fixtures" / file;
  assert(std::filesystem::exists(package));
  // Stand in for a manual selection without writing a dictionary mapping.
  resolved.fixtureSelections.push_back({GdtfDictionary::NormalizeTypeKey("Robe ESPRITE"),
      "Manual replacement", true, package.string(), file, "1234", "5ch"});
  assert(RiderImporter::ImportText(analysis.filteredText, {}, true, &resolved));
  const auto checkTour = [&] {
    const auto &tour = cfg.GetScene();
    assert(tour.fixtures.size() == 134 && tour.trusses.size() == 35 && tour.supports.size() == 32);
    int assigned = 0;
    for (const auto &[id, f] : tour.fixtures) {
      if (f.gdtfMode != "5ch") continue;
      assert(!f.gdtfSpec.empty() && f.package.revisionId == "1234");
      assert(tour.positions.at(f.position) == "LX1");
      ++assigned;
    }
    assert(assigned == 8);
    assert(tour.sceneObjects.size() == 1);
    const auto sizes = perastage::screen::Measure(tour.sceneObjects.begin()->second);
    assert(sizes && (*sizes)[0] == 8 && (*sizes)[1] == 4.5);
  };
  checkTour();
  const auto saved = std::filesystem::temp_directory_path() / "rider-tour-test.pstg";
  assert(cfg.SaveProject(saved.string()));
  cfg.Reset();
  assert(cfg.LoadProject(saved.string()));
  checkTour();
  std::filesystem::remove(saved);
  cfg.Reset();
  assert(RiderImporter::Import(argv[1]));

  assert(RiderImporter::ImportText("RIGGING\n1 PIPE 14m PARA LX1\n"));
  auto &scene = cfg.GetScene();
  std::string id;
  for (const auto &[uuid, t] : scene.trusses)
    if (t.nativePipe)
      id = uuid;
  assert(!id.empty());
  auto resized = rigging::ResizePipe(scene.trusses.at(id), {5555, 48, 2});
  assert(resized);
  cfg.PushUndoState("resize pipe");
  scene.trusses.at(id) = resized.instance;
  cfg.Undo();
  assert(cfg.GetScene().trusses.at(id).lengthMm == 14000);
  cfg.Redo();
  assert(cfg.GetScene().trusses.at(id).lengthMm == 5555);
  std::size_t count = cfg.GetScene().fixtures.size();
  assert(count > 0);

  std::filesystem::path temp =
      std::filesystem::temp_directory_path() / "rider_roundtrip.pera";
  assert(cfg.SaveProject(temp.string()));

  cfg.Reset();
  assert(cfg.LoadProject(temp.string()));
  assert(cfg.GetScene().fixtures.size() == count);

  const auto &pipe = cfg.GetScene().trusses.at(id);
  assert(pipe.nativePipe && pipe.nativePipe->wallMm == 2);
  assert(pipe.lengthMm == 5555 && pipe.heightMm == 48);
  assert(rigging::ResizePipe(pipe, {1000, 40}));
  std::filesystem::remove(temp);
  temp.replace_extension(".mvr");
  CheckPipeArchive(temp, id, MvrTrussGeometryAuthority::MvrGeometry);
  CheckPipeArchive(temp, id, MvrTrussGeometryAuthority::Gdtf);
  auto changed = rigging::ResizePipe(pipe, {1025, 40});
  assert(changed);
  cfg.GetScene().trusses.at(id) = std::move(changed.instance);
  temp.replace_extension(".pstg");
  assert(cfg.SaveProject(temp.string()));
  cfg.Reset();
  assert(cfg.LoadProject(temp.string()));
  const auto &reopened = cfg.GetScene().trusses.at(id);
  assert(reopened.nativePipe && !reopened.nativePipe->wallMm);
  assert(reopened.lengthMm == 1025 && reopened.widthMm == 40);
  std::filesystem::remove(temp);
  return 0;
}
