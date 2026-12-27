// This file is part of Perastage. License: GPL-3.0-or-later.
#include "configmanager.h"
#include "inspection/xml_schema_validation.h"
#include "layer_identity.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "properties/screen_geometry.h"
#include "scene_creation.h"
#include "support/zip_test_utils.h"
#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"
#include <tinyxml2.h>
#include <cassert>
#include <filesystem>
#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace perastage;
constexpr auto layer = "10000000-0000-4000-8000-000000000001";
constexpr auto first = "60000000-0000-4000-8000-000000000011";
constexpr auto second = "60000000-0000-4000-8000-000000000012";

void CheckScreens(const MvrScene &scene, double width) {
  for (auto id : {first, second}) {
    const auto &screenObject = scene.sceneObjects.at(id);
    const auto sizes = screen::Measure(screenObject);
    if (!sizes)
      std::cerr << "Unavailable " << id << " parts " << screenObject.geometries.size()
                << " model " << screenObject.modelFile << '\n';
    assert(sizes);
    const screen::Sizes expected = id == first ? screen::Sizes{width, 1.125, 0.05}
                                               : screen::Sizes{8, 4.5, 0.1};
    for (int i = 0; i < 3; ++i)
      assert(std::abs((*sizes)[i] - expected[i]) < 1e-6);
  }
}

tinyxml2::XMLElement *FindScreen(tinyxml2::XMLDocument &doc, const char *id) {
  auto *layers = doc.RootElement()->FirstChildElement("Scene")->FirstChildElement("Layers");
  auto *rig = layers->FirstChildElement("Layer");
  while (rig && !rig->Attribute("uuid", layer)) rig = rig->NextSiblingElement("Layer");
  assert(rig);
  auto *node = rig->FirstChildElement("ChildList")->FirstChildElement("VideoScreen");
  while (node && !node->Attribute("uuid", id)) node = node->NextSiblingElement("VideoScreen");
  assert(node);
  return node;
}

void CheckArchive(const fs::path &path, bool extended) {
  std::string xml;
  assert(tests::zip::ReadEntry(path, "GeneralSceneDescription.xml", &xml));
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  unsigned models = 0;
  for (const auto &entry : tests::zip::ReadEntries(path)) {
    assert(!entry.name.ends_with(".gdtf"));
    if (entry.name.ends_with(".glb")) ++models;
  }
  assert(models == 1);
  auto *root = doc.RootElement();
  auto *user = root->FirstChildElement("UserData");
  for (auto id : {first, second}) {
    auto *node = FindScreen(doc, id);
    assert(!node->FirstChildElement("GDTFSpec"));
    auto *part = node->FirstChildElement("Geometries")->FirstChildElement("Geometry3D");
    assert(part && part->FirstChildElement("Matrix") && !part->NextSiblingElement());
    const auto *file = part->Attribute("fileName");
    std::string bytes;
    assert(file && tests::zip::ReadEntry(path, file, &bytes) && bytes.starts_with("glTF"));
    unsigned matches = 0;
    for (auto *data = user ? user->FirstChildElement("Data") : nullptr; data;
         data = data->NextSiblingElement("Data")) {
      if (!data->Attribute("provider", "Perastage")) continue;
      assert(data->Attribute("ver"));
      for (auto *map = data->FirstChildElement("PrimitiveGeometryMap"); map;
           map = map->NextSiblingElement("PrimitiveGeometryMap"))
        for (auto *entry = map->FirstChildElement("Entry"); entry;
             entry = entry->NextSiblingElement("Entry"))
          if (entry->Attribute("sceneObjectUuid", id)) {
            assert(entry->Attribute("fileName", file));
            assert(entry->Attribute("perastageModelRef", "primitive:cube"));
            ++matches;
          }
    }
    assert(matches == (extended ? 1u : 0u));
  }
  using namespace perastage::inspection;
  if (extended) {
    root->DeleteChild(user);
    tinyxml2::XMLPrinter printer;
    doc.Print(&printer);
    xml = printer.CStr();
  }
  assert(ValidateXmlAgainstSchema(xml, Mvr16Schema()).schema.status == ValidationStatus::Valid);
}

// Older exports retained the generated cube and referenced a renamed copy.
// A different mesh with that same name must stay an external resource.
void CheckLegacyCopy(const fs::path &dir, const MvrImportOptions &options) {
  std::string xml, cube, error;
  assert(tests::zip::ReadEntry(dir / "direct.mvr", "GeneralSceneDescription.xml", &xml));
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  auto *node = FindScreen(doc, first);
  auto *part = node->FirstChildElement("Geometries")->FirstChildElement("Geometry3D");
  const std::string file = part->Attribute("fileName");
  assert(tests::zip::ReadEntry(dir / "direct.mvr", file, &cube));
  const auto copy = file.substr(0, file.size() - 4) + "_2.glb";
  part->SetAttribute("fileName", copy.c_str());
  tinyxml2::XMLPrinter printer;
  doc.Print(&printer);
  for (bool original : {true, false}) {
    const auto path = dir / (original ? "legacy-screen.mvr" : "other-mesh.mvr");
    const auto mesh = original ? cube : tests::gdtf::BuildMinimalValidGlb();
    assert(tests::archive::WriteStoredZipWithRawNames(
        path, {{"GeneralSceneDescription.xml", printer.CStr()}, {file, cube}, {copy, mesh}}, error));
    MvrImportResult parsed;
    assert(MvrImporter().ImportFromFile(path.string(), parsed, MvrImportMode::ParseOnly, options));
    if (original) {
      CheckScreens(parsed.scene, 2);
    } else {
      const auto &foreign = parsed.scene.sceneObjects.at(node->Attribute("uuid"));
      assert(!screen::Measure(foreign));
      const auto output = dir / "preserved.mvr";
      assert(MvrExporter().ExportCanonicalSnapshotToFile(parsed.scene, output.string()));
      std::string result;
      assert(tests::zip::ReadEntry(output, "GeneralSceneDescription.xml", &result));
      tinyxml2::XMLDocument exported;
      assert(exported.Parse(result.c_str()) == tinyxml2::XML_SUCCESS);
      auto *device = FindScreen(exported, first);
      auto *geometry = device->FirstChildElement("Geometries")->FirstChildElement("Geometry3D");
      assert(tests::zip::ReadEntry(output, geometry->Attribute("fileName"), &result));
      assert(result == mesh);
    }
  }
}
} // namespace

void CheckScreenRoundTrip(const std::filesystem::path &dir) {
  auto &config = ConfigManager::Get();
  config.Reset();
  auto &scene = config.GetScene();
  scene.layers[layer].uuid = layer;
  scene.layers[layer].name = "Video";
  for (auto id : {first, second}) {
    const float factor = id == first ? 1 : 4;
    auto object = perastage::creation::Screen(id, "Screen", {}, 2000 * factor,
                                             1125 * factor, id == first ? 50 : 100);
    layerdomain::AssignLayer(scene, object, layer);
    scene.sceneObjects.emplace(id, object);
  }
  CheckScreens(scene, 2);
  MvrExporter exporter;
  const auto direct = dir / "direct.mvr";
  assert(exporter.ExportToFile(direct.string()));
  CheckArchive(direct, true);
  MvrImportOptions options;
  options.promptConflicts = false;
  options.applyDictionary = false;
  MvrImportResult parsed;
  assert(MvrImporter().ImportFromFile(direct.string(), parsed, MvrImportMode::ParseOnly, options));
  CheckScreens(parsed.scene, 2);
  CheckLegacyCopy(dir, options);
  const auto project = (dir / "screens.pstg").string();
  assert(config.SaveProject(project));
  config.Reset();
  assert(config.LoadProject(project));
  CheckScreens(config.GetScene(), 2);

  for (int pass = 0; pass < 3; ++pass) {
    const auto path = dir / ("screens-" + std::to_string(pass) + ".mvr");
    auto policy = ResolveStandaloneMvrExportOptions({});
    assert(!policy.omitExtendedData);
    policy.omitExtendedData = pass == 2;
    assert(exporter.ExportToFile(path.string(), policy));
    CheckArchive(path, !policy.omitExtendedData);
    MvrImporter importer;
    MvrImportResult result;
    assert(importer.ImportFromFile(path.string(), result, MvrImportMode::ReplaceProject, options));
    CheckScreens(config.GetScene(), pass == 0 ? 2 : 3);
    if (pass == 0) {
      auto &target = config.GetScene().sceneObjects.at(first);
      auto matrix = perastage::screen::Resize(target, {3, 1.125, 0.05});
      assert(matrix);
      target.geometries.front().localTransform = *matrix;
      CheckScreens(config.GetScene(), 3);
    }
  }
  config.Reset();
}
