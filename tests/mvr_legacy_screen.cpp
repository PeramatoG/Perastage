// This file is part of Perastage. License: GPL-3.0-or-later.
#include "../viewer3d/loader3ds.h"
#include "configmanager.h"
#include "inspection/xml_schema_validation.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "support/archive_entry_test_utils.h"
#include "support/zip_test_utils.h"
#include <wx/image.h>
#include <algorithm>
#include <cassert>
#include <filesystem>

namespace {
namespace fs = std::filesystem;
using namespace std::string_literals;
constexpr auto id = "60000000-0000-4000-8000-000000000033";

std::string Chunk(uint16_t code, const std::string &data) {
  const uint32_t length = data.size() + 6;
  return std::string(reinterpret_cast<const char *>(&code), 2) +
         std::string(reinterpret_cast<const char *>(&length), 4) + data;
}

std::string Model() {
  const auto map = Chunk(0xA300, "00001.png\0"s) + Chunk(0xA351, "\0\0"s);
  const auto front = Chunk(0xA000, "front\0"s) + Chunk(0xA200, map);
  const auto back = Chunk(0xA000, "back\0"s) + Chunk(0xA020, Chunk(0x11, "\0\0\0"s));
  const float vertices[]{0,0,0, 1,0,0, 0,1,0};
  const float uv[]{0,0, 1,0, 0,1};
  const auto object = [&](std::string name) {
    const auto faces = "\1\0\0\0\1\0\2\0\0\0"s + Chunk(0x4130, name + "\0\1\0\0\0"s);
    return Chunk(0x4000, name + '\0' + Chunk(0x4100,
        Chunk(0x4110, "\3\0"s + std::string(reinterpret_cast<const char *>(vertices), sizeof vertices)) +
        Chunk(0x4140, "\3\0"s + std::string(reinterpret_cast<const char *>(uv), sizeof uv)) +
        Chunk(0x4120, faces)));
  };
  return Chunk(0x4D4D, Chunk(0x3D3D, Chunk(0xAFFF, front) + Chunk(0xAFFF, back) +
                                     object("front") + object("back")));
}

MvrImportResult Read(const fs::path &path) {
  MvrImportOptions options;
  options.promptConflicts = options.applyDictionary = false;
  MvrImportResult result;
  assert(MvrImporter().ImportFromFile(path.string(), result, MvrImportMode::ParseOnly, options));
  return result;
}

void Check(const MvrScene &scene, bool texture) {
  const auto &wall = scene.sceneObjects.at(id);
  assert(wall.kind == SceneObjectKind::VideoScreen && wall.layer == "Video view");
  assert(wall.name == "LED Wall" && wall.video && !wall.video->gdtfSpec && !wall.video->gdtfMode);
  assert(wall.transform.o[0] == 15500 && wall.transform.o[2] == 3500);
  assert(wall.matrixSource && wall.matrixSource->values[10] == 9799.016905);
  assert(wall.geometries.size() == 1);
  Mesh mesh;
  const auto file = fs::path(scene.basePath) / wall.geometries.front().modelFile;
  assert(Load3DS(file.string(), mesh, false, nullptr, true, scene.basePath));
  assert(mesh.indices.size() == 6 && mesh.texcoords.size() == 12);
  if (!texture) {
    assert(mesh.textureRgba.empty());
    return;
  }
  assert(mesh.textureRgba.size() == 4 && mesh.textureRgba.front() == 123);
  assert(mesh.faceMaterials.size() == 2 && mesh.faceMaterials[0].textured);
  assert(!mesh.faceMaterials[1].textured && mesh.faceMaterials[1].color[0] == 0);
}
} // namespace

void CheckLegacyScreen(const std::filesystem::path &dir) {
  wxInitAllImageHandlers();
  const auto input = dir / "legacy-wall.mvr";
  const auto png = dir / "pixel.png";
  wxImage pixel(1, 1);
  pixel.SetRGB(0, 0, 123, 45, 67);
  assert(pixel.SaveFile(png.string(), wxBITMAP_TYPE_PNG));
  const auto bytes = tests::archive::ReadBinaryFile(png.string());
  const auto write = [&](bool image, std::string extra = {}) {
    const auto xml = "<GeneralSceneDescription verMajor='1' verMinor='5'><Scene><Layers>"
        "<Layer uuid='10000000-0000-4000-8000-000000000001' name='Video view'><ChildList>"
        "<VideoScreen name='LED Wall' uuid='"s + id + "'>"
        "<Matrix>{1,0,0}{0,1,0}{0,0,1}{15500,9799.016905,3500}</Matrix>"
        "<Geometries><Geometry3D fileName='wall.3ds'/></Geometries>"
        "<GDTFSpec/><GDTFMode/>" + (extra.empty() ? "<Sources/>" : extra) +
        "</VideoScreen></ChildList></Layer></Layers><AUXData/></Scene></GeneralSceneDescription>";
    std::vector<std::pair<std::string, std::string>> files{
        {"GeneralSceneDescription.xml", xml}, {"wall.3ds", Model()}};
    if (image) files.emplace_back("00001.png", std::string(bytes.begin(), bytes.end()));
    std::string error;
    assert(tests::archive::WriteStoredZipWithRawNames(input, files, error));
    return Read(input);
  };
  auto missing = write(false);
  Check(missing.scene, false);
  assert(std::ranges::any_of(missing.diagnostics, [](const auto &d) {
    return d.code == "video_model_dependency" && d.message.find("00001.png") != std::string::npos;
  }));
  auto bad = write(true, "<Sources><Source type='File' linkedGeometry='A'>../bad</Source>"
                         "<Source type='NDI' linkedGeometry='A'>Live</Source></Sources>"
                         "<CastShadow>perhaps</CastShadow><FixtureTypeId>?</FixtureTypeId>"
                         "<UnitNumber>oops</UnitNumber>");
  Check(bad.scene, true);
  assert(std::ranges::any_of(bad.diagnostics, [](const auto &d) {
    return d.code == "invalid_video_screen_field" && d.message.find("CastShadow") != std::string::npos;
  }));
  const auto &sources = bad.scene.sceneObjects.at(id).video->sources.value();
  assert(sources.size() == 1 && sources.front().value == "Live");
  assert(std::ranges::any_of(bad.scene.preservationIssues, [](const auto &issue) {
    return issue.node == "UnitNumber" && issue.originalInformation.find("oops") != std::string::npos;
  }));

  auto &config = ConfigManager::Get();
  config.Reset();
  config.GetScene() = write(true).scene;
  Check(config.GetScene(), true);
  const auto project = (dir / "wall.pstg").string();
  assert(config.SaveProject(project));
  config.Reset();
  assert(config.LoadProject(project));
  Check(config.GetScene(), true);
  const auto output = dir / "wall.mvr";
  assert(MvrExporter().ExportCanonicalSnapshotToFile(config.GetScene(), output.string()));
  std::string xml;
  assert(tests::zip::ReadEntry(output, "GeneralSceneDescription.xml", &xml));
  using namespace perastage::inspection;
  assert(ValidateXmlAgainstSchema(xml, Mvr16Schema()).schema.status == ValidationStatus::Valid);
  assert(xml.find("<Sources") == std::string::npos && xml.find("<GDTF") == std::string::npos);
  const auto reopened = Read(output);
  Check(reopened.scene, true);
  const auto &wall = reopened.scene.sceneObjects.at(id);
  assert(wall.fixtureIdText.empty() && wall.video->fixtureIdNumeric == 0 && !wall.video->sources);
  config.Reset();
}
