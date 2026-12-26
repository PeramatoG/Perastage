/*
 * This file is part of Perastage.
 */
#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <set>
#include <utility>
#include <vector>

#include <tinyxml2.h>
#include <wx/init.h>
#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

#include "configmanager.h"
#include "command/command_mutation_transaction.h"
#include "organization/scene_motion_preview.h"
#include "properties/scene_property_edits.h"
#include "json.hpp"
#include "live/live_request_executor.h"
#include "osc/osc_command_adapter.h"
#include "matrixutils.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "mvr_preferences.h"
#include "scene_node_operations.h"
#include "position_selection.h"
#include "project_mutation_host.h"
#include "truss_gdtf_builder.h"
#include "uuidutils.h"
#include "support/archive_entry_test_utils.h"

namespace fs = std::filesystem;

// Compares every matrix component using the MVR transform tolerance.
static bool MatrixEqual(const Matrix &lhs, const Matrix &rhs) {
  for (const auto &pair : {std::pair{&lhs.u, &rhs.u},
                           std::pair{&lhs.v, &rhs.v},
                           std::pair{&lhs.w, &rhs.w},
                           std::pair{&lhs.o, &rhs.o}}) {
    for (size_t index = 0; index < 3; ++index) {
      if (std::fabs((*pair.first)[index] - (*pair.second)[index]) > 0.02f)
        return false;
    }
  }
  return true;
}

static std::string ReadCurrentZipEntry(wxZipInputStream &zip) {
  std::string content;
  char buffer[4096];
  while (true) {
    zip.Read(buffer, sizeof(buffer));
    size_t bytes = zip.LastRead();
    if (bytes == 0)
      break;
    content.append(buffer, bytes);
  }
  return content;
}

static std::unordered_map<std::string, std::string>
ReadArchiveTextEntries(const fs::path &archivePath) {
  wxFileInputStream input(archivePath.generic_string());
  assert(input.IsOk());
  wxZipInputStream zip(input);
  std::unordered_map<std::string, std::string> entries;
  std::unique_ptr<wxZipEntry> entry;
  while ((entry.reset(zip.GetNextEntry())), entry) {
    entries[entry->GetName(wxPATH_UNIX).ToStdString()] = ReadCurrentZipEntry(zip);
  }
  return entries;
}

// Compare generated GDTF payloads, excluding the clock time of this export's
// effective-change audit entry and ZIP transport timestamps.
static std::vector<std::pair<std::string, std::string>>
ReadComparableGdtfEntries(const std::string &bytes) {
  wxMemoryInputStream input(bytes.data(), bytes.size());
  wxZipInputStream zip(input);
  std::vector<std::pair<std::string, std::string>> entries;
  std::unordered_set<std::string> names;
  std::unique_ptr<wxZipEntry> entry;
  while ((entry.reset(zip.GetNextEntry())), entry) {
    const std::string name = entry->GetName(wxPATH_UNIX).ToStdString();
    std::string payload = ReadCurrentZipEntry(zip);
    if (name == "description.xml") {
      tinyxml2::XMLDocument doc;
      assert(doc.Parse(payload.c_str()) == tinyxml2::XML_SUCCESS);
      auto *revisions = doc.FirstChildElement("GDTF")
                            ->FirstChildElement("FixtureType")
                            ->FirstChildElement("Revisions");
      for (auto *revision = revisions ? revisions->FirstChildElement("Revision") : nullptr;
           revision; revision = revision->NextSiblingElement("Revision")) {
        const char *text = revision->Attribute("Text");
        if (text && std::string(text) ==
            "Updated physical properties for Perastage MVR export") {
          // Compare separate physical edit operations semantically. Authored
          // dates may exist; canonical MVR-only generated revisions omit Date.
          if (revision->Attribute("Date"))
            revision->SetAttribute("Date", "export-time");
        }
      }
      tinyxml2::XMLPrinter printer;
      doc.Print(&printer);
      payload = printer.CStr();
    }
    assert(names.insert(name).second);
    entries.emplace_back(name, std::move(payload));
  }
  return entries;
}

static void TestExportClockComparison() {
  const auto archive = [](const char *clock, const char *name, const char *authored) {
    const std::string xml = std::string("<GDTF><FixtureType Name=\"") + name +
        "\"><Revisions><Revision Date=\"" + authored + "\" Text=\"Authored\"/>" +
        "<Revision Date=\"" + clock +
        "\" Text=\"Updated physical properties for Perastage MVR export\"/>" +
        "</Revisions></FixtureType></GDTF>";
    wxMemoryOutputStream output;
    wxZipOutputStream zip(output);
    assert(zip.PutNextEntry("description.xml"));
    zip.Write(xml.data(), xml.size());
    assert(zip.Close());
    std::string bytes(output.GetSize(), '\0');
    output.CopyTo(bytes.data(), bytes.size());
    return ReadComparableGdtfEntries(bytes);
  };
  assert(archive("2026-01-01T00:00:00Z", "Tower", "original") ==
         archive("2026-01-01T00:00:04Z", "Tower", "original"));
  assert(archive("clock", "Tower", "original") != archive("clock", "Changed", "original"));
  assert(archive("clock", "Tower", "original") != archive("clock", "Tower", "changed"));
}

static void AssertCanonicalArchiveContentEqual(const fs::path &lhs,
                                               const fs::path &rhs) {
  const auto left = ReadArchiveTextEntries(lhs);
  const auto right = ReadArchiveTextEntries(rhs);
  assert(left.size() == right.size());
  for (const auto &[name, payload] : left) {
    assert(right.contains(name));
    if (fs::path(name).extension() == ".gdtf")
      assert(ReadComparableGdtfEntries(payload) ==
             ReadComparableGdtfEntries(right.at(name)));
    else
      assert(payload == right.at(name));
  }
}

// Writes an in-memory archive payload to a file for structural inspection.
static void WriteArchiveBytes(const fs::path &path,
                              const std::vector<uint8_t> &bytes) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  assert(output.is_open());
  output.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
  assert(output.good());
}

// Counts ZIP entries whose archive names exactly match the requested name.
static int CountArchiveEntries(const fs::path &archivePath,
                               const std::string &entryName) {
  wxFileInputStream input(archivePath.generic_string());
  assert(input.IsOk());
  wxZipInputStream zip(input);
  int count = 0;
  std::unique_ptr<wxZipEntry> entry;
  while ((entry.reset(zip.GetNextEntry())), entry) {
    if (entry->GetName().ToStdString() == entryName)
      ++count;
  }
  return count;
}

// Returns whether a canonical child path stays within its canonical root.
static bool IsPathWithin(const fs::path &root, const fs::path &child) {
  const fs::path canonicalRoot = fs::weakly_canonical(root);
  const fs::path canonicalChild = fs::weakly_canonical(child);
  auto rootIt = canonicalRoot.begin();
  auto childIt = canonicalChild.begin();
  for (; rootIt != canonicalRoot.end(); ++rootIt, ++childIt) {
    if (childIt == canonicalChild.end() || *rootIt != *childIt)
      return false;
  }
  return true;
}

static std::string ReadFixtureTypeIdFromGdtf(const fs::path &gdtfPath) {
  const auto entries = ReadArchiveTextEntries(gdtfPath);
  auto it = entries.find("description.xml");
  assert(it != entries.end());
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(it->second.c_str()) == tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *root = doc.FirstChildElement("GDTF");
  assert(root != nullptr);
  tinyxml2::XMLElement *fixtureType = root->FirstChildElement("FixtureType");
  assert(fixtureType != nullptr);
  const char *id = fixtureType->Attribute("FixtureTypeID");
  assert(id != nullptr);
  return id;
}


// Verifies generated truss GDTF archives use the canonical Structure root.
static void AssertGeneratedTrussGdtfStructure(const fs::path &gdtfPath,
                                             const std::string &crossSection,
                                             float expectedLengthMeters,
                                             float expectedWidthMeters,
                                             float expectedHeightMeters) {
  const auto entries = ReadArchiveTextEntries(gdtfPath);
  auto it = entries.find("description.xml");
  assert(it != entries.end());

  tinyxml2::XMLDocument doc;
  assert(doc.Parse(it->second.c_str()) == tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *root = doc.FirstChildElement("GDTF");
  assert(root != nullptr);
  assert(root->Attribute("DataVersion") != nullptr);
  assert(std::string(root->Attribute("DataVersion")) == "1.2");

  tinyxml2::XMLElement *fixtureType = root->FirstChildElement("FixtureType");
  assert(fixtureType != nullptr);
  assert(fixtureType->Attribute("FixtureTypeID") != nullptr);
  assert(fixtureType->FirstChildElement("PerastageMutationAudit") == nullptr);

  tinyxml2::XMLElement *models = fixtureType->FirstChildElement("Models");
  assert(models != nullptr);
  tinyxml2::XMLElement *model = models->FirstChildElement("Model");
  assert(model != nullptr);
  assert(std::abs(model->FloatAttribute("Length") - expectedLengthMeters) < 0.001f);
  assert(std::abs(model->FloatAttribute("Width") - expectedWidthMeters) < 0.001f);
  assert(std::abs(model->FloatAttribute("Height") - expectedHeightMeters) < 0.001f);

  tinyxml2::XMLElement *geometries = fixtureType->FirstChildElement("Geometries");
  assert(geometries != nullptr);
  assert(geometries->FirstChildElement("Geometry") == nullptr);
  tinyxml2::XMLElement *structure = geometries->FirstChildElement("Structure");
  assert(structure != nullptr);
  assert(std::string(structure->Attribute("Name")) == "Root");
  assert(std::string(structure->Attribute("Model")) == "Main");
  assert(std::string(structure->Attribute("StructureType")) == "Detail");
  assert(std::string(structure->Attribute("CrossSectionType")) ==
         "TrussFramework");
  assert(std::string(structure->Attribute("TrussCrossSection")) == crossSection);
  assert(fixtureType->FirstChildElement("Magnet") == nullptr);

  tinyxml2::XMLElement *dmxModes = fixtureType->FirstChildElement("DMXModes");
  assert(dmxModes != nullptr);
  tinyxml2::XMLElement *mode = dmxModes->FirstChildElement("DMXMode");
  assert(mode != nullptr);
  assert(std::string(mode->Attribute("Name")) == "Default");
  assert(std::string(mode->Attribute("Geometry")) == "Root");
  tinyxml2::XMLElement *revisions = fixtureType->FirstChildElement("Revisions");
  assert(revisions != nullptr);
  assert(revisions->FirstChildElement("Revision") != nullptr);
}


// Finds the MVR scene layer by name.
static tinyxml2::XMLElement *FindLayerByName(tinyxml2::XMLElement *sceneNode,
                                             const std::string &layerName) {
  tinyxml2::XMLElement *layers = sceneNode ? sceneNode->FirstChildElement("Layers") : nullptr;
  assert(layers != nullptr);
  assert(layers->FirstChildElement("ChildList") == nullptr);
  for (tinyxml2::XMLElement *layer = layers->FirstChildElement("Layer"); layer;
       layer = layer->NextSiblingElement("Layer")) {
    const char *name = layer->Attribute("name");
    if (name && layerName == name)
      return layer;
  }
  return nullptr;
}

// Returns the ChildList for the named MVR scene layer.
static tinyxml2::XMLElement *FindLayerChildList(tinyxml2::XMLElement *sceneNode,
                                                const std::string &layerName) {
  tinyxml2::XMLElement *layer = FindLayerByName(sceneNode, layerName);
  assert(layer != nullptr);
  const char *uuid = layer->Attribute("uuid");
  assert(uuid != nullptr);
  assert(CanonicalizeUuid(uuid) == std::string(uuid));
  tinyxml2::XMLElement *childList = layer->FirstChildElement("ChildList");
  assert(childList != nullptr);
  return childList;
}

// Returns the first Symbol UUID exported in GeneralSceneDescription.xml.
static std::string ReadFirstSymbolUuid(const fs::path &mvrPath) {
  const auto entries = ReadArchiveTextEntries(mvrPath);
  tinyxml2::XMLDocument xml;
  assert(xml.Parse(entries.at("GeneralSceneDescription.xml").c_str()) == tinyxml2::XML_SUCCESS);
  std::vector<tinyxml2::XMLElement *> stack{xml.FirstChildElement("GeneralSceneDescription")};
  while (!stack.empty()) {
    tinyxml2::XMLElement *node = stack.back();
    stack.pop_back();
    if (std::string(node->Name()) == "Symbol")
      return node->Attribute("uuid") ? node->Attribute("uuid") : "";
    for (tinyxml2::XMLElement *child = node->FirstChildElement(); child;
         child = child->NextSiblingElement())
      stack.push_back(child);
  }
  return {};
}

// Exercise the real application host, history and notifications on a batch
// clear. Clearing must work even when the previous package is unavailable.
static void CheckLivePatchHistory(ConfigManager &cfg) {
  cfg.Reset();
  for (const auto &id : {"a", "b", "c"}) {
    auto &fixture = cfg.GetScene().fixtures[id];
    fixture.uuid = id;
    fixture.address = "1.1";
  }
  cfg.SetSelectedFixtures({"c"});
  cfg.ClearHistory();
  cfg.MarkSaved();
  auto selected = position_selection::SelectionFrom(cfg);
  GuiProjectMutationHost host(cfg);
  perastage::command::ExecutionContext context{cfg.GetScene(), selected, host};
  const nlohmann::json request = {
      {"schema_version", 1}, {"request_id", "patch-history"}, {"operation", "execute"},
      {"value", "scene.patch.update"},
      {"arguments", {{"fixture_uuids", {"b", "a"}}, {"addresses", {"", ""}}}}};
  int changes = 0;
  auto listener = cfg.SubscribeChanges([&](ConfigManager::Change change) {
    if (change == ConfigManager::Change::Scene) ++changes;
  });
  const auto edit = perastage::live::ExecuteRequest(request.dump(), context, {});
  cfg.UnsubscribeChanges(listener);
  assert(edit.mutation.sceneChanged && changes == 1 && cfg.IsDirty());
  assert(cfg.GetSelectedFixtures() == std::vector<std::string>{"c"});
  assert(cfg.Undo() == "Edit DMX patch" && !cfg.CanUndo());
  for (const auto &id : {"a", "b"}) assert(cfg.GetScene().fixtures.at(id).address == "1.1");
  assert(cfg.Redo() == "Edit DMX patch" && !cfg.CanRedo());
  for (const auto &id : {"a", "b"}) assert(cfg.GetScene().fixtures.at(id).address.empty());
  assert(cfg.GetScene().fixtures.at("c").address == "1.1");
  assert(cfg.GetSelectedFixtures() == std::vector<std::string>{"c"});
}

int main() {
  wxInitializer initializer;
  assert(initializer.IsOk());
  TestExportClockComparison();

  const fs::path tempDir =
      fs::temp_directory_path() / "mvr_truss_roundtrip_structure_test";
  fs::remove_all(tempDir);
  fs::create_directories(tempDir / "models");

  const fs::path symModel = tempDir / "models" / "sym_truss.3ds";
  // Structurally valid empty 3DS root; this test exercises MVR ownership.
  std::ofstream(symModel, std::ios::binary).write("\x4d\x4d\x06\x00\x00\x00", 6);

  auto &cfg = ConfigManager::Get();
  cfg.Reset();
  MvrScene &scene = cfg.GetScene();
  scene.basePath = tempDir.generic_string();

  const std::string symdefUuid = "11111111-1111-1111-1111-111111111111";
  const std::string sourceSymbolUuid = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee";
  SymdefGeometry symGeo;
  symGeo.file = symModel.generic_string();
  symGeo.transform = MatrixUtils::Identity();
  scene.symdefs[symdefUuid].geometries = {symGeo};
  scene.symdefs["44444444-4444-4444-4444-444444444444"].geometries = {{symModel.generic_string(), MatrixUtils::Identity()}};

  assert(mvr::preferences::LoadExportOptions(cfg).trussGeometryExportMode ==
         MvrTrussGeometryExportMode::Standard);
  MvrExportOptions futurePreference;
  futurePreference.trussGeometryAuthority = MvrTrussGeometryAuthority::Gdtf;
  assert(!ResolveStandaloneMvrExportOptions(futurePreference).trussGeometryAuthority);
  assert(CanonicalMvrExportOptions().trussGeometryExportMode ==
         MvrTrussGeometryExportMode::Standard);
  MvrExportOptions directPreferenceOptions;
  directPreferenceOptions.trussGeometryExportMode =
      MvrTrussGeometryExportMode::DirectGeometry3DForTrussSymbols;
  mvr::preferences::SaveExportOptions(cfg, directPreferenceOptions);
  assert(mvr::preferences::LoadExportOptions(cfg).trussGeometryExportMode ==
         MvrTrussGeometryExportMode::DirectGeometry3DForTrussSymbols);
  mvr::preferences::SaveExportOptions(cfg, MvrExportOptions{});
  assert(mvr::preferences::LoadExportOptions(cfg).trussGeometryExportMode ==
         MvrTrussGeometryExportMode::Standard);

  GroupObject group;
  group.uuid = "22222222-2222-2222-2222-222222222222";
  group.name = "Imported Group";
  group.layer = DEFAULT_LAYER_NAME;
  group.transform = MatrixUtils::EulerToMatrix(21.0f, 13.0f, 34.0f);
  group.transform.o = {1400.0f, -800.0f, 3200.0f};
  group.localTransform = group.transform;
  scene.groupObjects[group.uuid] = group;

  Truss truss;
  truss.uuid = "33333333-3333-3333-3333-333333333333";
  truss.name = "Truss A";
  truss.layer = DEFAULT_LAYER_NAME;
  truss.localTransform = MatrixUtils::EulerToMatrix(8.0f, 17.0f, 6.0f);
  truss.localTransform.o = {350.0f, 220.0f, -140.0f};
  truss.hasLocalTransform = true;
  truss.transform = MatrixUtils::Multiply(group.transform,
                                          truss.localTransform);
  truss.sourceRepresentation = Truss::GeometryRepresentation::SymbolSymdef;
  truss.sourceSymbolUuid = sourceSymbolUuid;
  truss.sourceSymdefUuid = symdefUuid;
  truss.sourceSymbolMatrix = MatrixUtils::Identity();
  truss.parentGroupUuid = group.uuid;
  truss.symbolFile = symModel.generic_string();
  truss.modelFile = symModel.generic_string();
  truss.manufacturer = "Perastage";
  truss.model = "Tower 40";
  truss.lengthMm = 3000.0f;
  truss.widthMm = 400.0f;
  truss.heightMm = 400.0f;
  truss.weightKg = 40.0f;
  truss.crossSection = "40x40";
  const fs::path auxiliaryGdtf = tempDir / "tower-40-auxiliary.gdtf";
  std::string auxiliaryGdtfError;
  assert(BuildTrussGdtfFromInstance(truss, auxiliaryGdtf,
                                    &auxiliaryGdtfError));
  truss.perastageAuxGdtfArchivePath = auxiliaryGdtf.generic_string();
  scene.trusses[truss.uuid] = truss;
  scene.groupObjects[group.uuid].children.push_back({MvrNodeType::Truss, truss.uuid});
  SceneObject sibling;
  sibling.uuid = "77777777-7777-4777-8777-777777777777";
  sibling.name = "Grouped sibling";
  sibling.layer = DEFAULT_LAYER_NAME;
  sibling.modelFile = "primitive:cube";
  sibling.parentGroupUuid = group.uuid;
  sibling.localTransform = MatrixUtils::EulerToMatrix(4.0f, 9.0f, 12.0f);
  sibling.localTransform.o = {-450.0f, 180.0f, 90.0f};
  sibling.hasLocalTransform = true;
  sibling.transform = MatrixUtils::Multiply(group.transform,
                                            sibling.localTransform);
  scene.sceneObjects[sibling.uuid] = sibling;
  scene.groupObjects[group.uuid].children.push_back(
      {MvrNodeType::SceneObject, sibling.uuid});
  const Matrix originalTrussWorld = truss.transform;
  const Matrix siblingWorld = sibling.transform;
  Matrix editedTrussWorld = MatrixUtils::EulerToMatrix(39.0f, 27.0f, 33.0f);
  editedTrussWorld.o = {4800.0f, 2100.0f, -650.0f};
  assert(scene_node_operations::ApplyExactWorldTransform(
      scene, MvrNodeType::Truss, truss.uuid, editedTrussWorld));
  const Matrix editedTrussLocal = scene.trusses.at(truss.uuid).localTransform;
  assert(!MatrixEqual(originalTrussWorld, editedTrussWorld));
  assert(MatrixEqual(scene.sceneObjects.at(sibling.uuid).transform,
                     siblingWorld));

  MvrExporter exporter;
  const fs::path mvrPath = tempDir / "roundtrip.mvr";
  mvr::preferences::SaveExportOptions(cfg, directPreferenceOptions);
  assert(exporter.ExportToFile(mvrPath.string()));

  const auto entries = ReadArchiveTextEntries(mvrPath);
  const auto xmlIt = entries.find("GeneralSceneDescription.xml");
  assert(xmlIt != entries.end());

  tinyxml2::XMLDocument xml;
  assert(xml.Parse(xmlIt->second.c_str()) == tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *sceneNode =
      xml.FirstChildElement("GeneralSceneDescription")->FirstChildElement("Scene");
  assert(sceneNode != nullptr);

  tinyxml2::XMLElement *rootChildList = FindLayerChildList(sceneNode, DEFAULT_LAYER_NAME);
  tinyxml2::XMLElement *groupNode = rootChildList->FirstChildElement("GroupObject");
  assert(groupNode != nullptr);
  tinyxml2::XMLElement *groupChildList = groupNode->FirstChildElement("ChildList");
  assert(groupChildList != nullptr);
  tinyxml2::XMLElement *trussNode = groupChildList->FirstChildElement("Truss");
  assert(trussNode != nullptr);
  Matrix serializedTrussLocal;
  assert(MatrixUtils::ParseMatrix(
      trussNode->FirstChildElement("Matrix")->GetText(),
      serializedTrussLocal));
  assert(MatrixEqual(serializedTrussLocal, editedTrussLocal));
  int matrixOrder = -1;
  int geosOrder = -1;
  int fixtureIdOrder = -1;
  int fixtureNumericOrder = -1;
  int childOrder = 0;
  for (tinyxml2::XMLElement *child = trussNode->FirstChildElement(); child;
       child = child->NextSiblingElement(), ++childOrder) {
    const std::string childName = child->Name();
    if (childName == "Matrix" && matrixOrder < 0)
      matrixOrder = childOrder;
    else if (childName == "Geometries" && geosOrder < 0)
      geosOrder = childOrder;
    else if (childName == "FixtureID" && fixtureIdOrder < 0)
      fixtureIdOrder = childOrder;
    else if (childName == "FixtureIDNumeric" && fixtureNumericOrder < 0)
      fixtureNumericOrder = childOrder;
  }
  assert(matrixOrder >= 0);
  assert(geosOrder >= 0);
  assert(fixtureIdOrder >= 0);
  assert(fixtureNumericOrder >= 0);
  assert(matrixOrder < geosOrder);
  assert(geosOrder < fixtureIdOrder);
  assert(fixtureIdOrder < fixtureNumericOrder);

  tinyxml2::XMLElement *geos = trussNode->FirstChildElement("Geometries");
  assert(geos != nullptr);
  tinyxml2::XMLElement *symbol = geos->FirstChildElement("Symbol");
  assert(symbol != nullptr);
  assert(geos->FirstChildElement("Geometry3D") == nullptr);
  assert(std::string(symbol->Attribute("uuid")) == sourceSymbolUuid);
  assert(std::string(symbol->Attribute("symdef")) == symdefUuid);

  tinyxml2::XMLElement *aux = sceneNode->FirstChildElement("AUXData");
  assert(aux != nullptr);
  bool foundSymdef = false;
  for (tinyxml2::XMLElement *sym = aux->FirstChildElement("Symdef"); sym;
       sym = sym->NextSiblingElement("Symdef")) {
    if (std::string(sym->Attribute("uuid")) == symdefUuid) {
      foundSymdef = true;
      break;
    }
  }
  assert(foundSymdef);

  const ConfigManager::DirtyState dirtyBeforeCompatibilityExport =
      cfg.CaptureDirtyState();
  const MvrScene sceneBeforeCompatibilityExport = scene;
  const MvrExportOptions directOptions = ResolveStandaloneMvrExportOptions(
      mvr::preferences::LoadExportOptions(cfg), true);
  const fs::path directMvrPath = tempDir / "direct-truss-geometry.mvr";
  assert(exporter.ExportToFile(directMvrPath.string(), directOptions));
  const auto directEntries = ReadArchiveTextEntries(directMvrPath);
  tinyxml2::XMLDocument directXml;
  assert(directXml.Parse(directEntries.at("GeneralSceneDescription.xml").c_str()) ==
         tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *directSceneNode =
      directXml.FirstChildElement("GeneralSceneDescription")->FirstChildElement("Scene");
  tinyxml2::XMLElement *directRootChildList =
      FindLayerChildList(directSceneNode, DEFAULT_LAYER_NAME);
  tinyxml2::XMLElement *directTrussNode =
      directRootChildList->FirstChildElement("GroupObject")
          ->FirstChildElement("ChildList")
          ->FirstChildElement("Truss");
  tinyxml2::XMLElement *directGeos = directTrussNode->FirstChildElement("Geometries");
  assert(directGeos != nullptr);
  assert(directGeos->FirstChildElement("Symbol") == nullptr);
  tinyxml2::XMLElement *directGeometry = directGeos->FirstChildElement("Geometry3D");
  assert(directGeometry != nullptr);
  const char *directFileName = directGeometry->Attribute("fileName");
  assert(directFileName != nullptr);
  assert(directEntries.find(directFileName) != directEntries.end());
  tinyxml2::XMLElement *directAux = directSceneNode->FirstChildElement("AUXData");
  if (directAux)
    assert(directAux->FirstChildElement("Symdef") != nullptr);

  const ConfigManager::DirtyState dirtyAfterCompatibilityExport =
      cfg.CaptureDirtyState();
  assert(dirtyAfterCompatibilityExport.revision ==
         dirtyBeforeCompatibilityExport.revision);
  assert(dirtyAfterCompatibilityExport.savedRevision ==
         dirtyBeforeCompatibilityExport.savedRevision);
  assert(scene.trusses.at(truss.uuid).sourceRepresentation ==
         sceneBeforeCompatibilityExport.trusses.at(truss.uuid)
             .sourceRepresentation);
  assert(scene.trusses.at(truss.uuid).sourceSymbolUuid ==
         sceneBeforeCompatibilityExport.trusses.at(truss.uuid)
             .sourceSymbolUuid);
  assert(scene.trusses.at(truss.uuid).sourceSymdefUuid ==
         sceneBeforeCompatibilityExport.trusses.at(truss.uuid)
             .sourceSymdefUuid);
  assert(scene.symdefs.size() ==
         sceneBeforeCompatibilityExport.symdefs.size());

  std::vector<uint8_t> canonicalSnapshotBytes;
  assert(exporter.ExportCanonicalSnapshotToBuffer(scene,
                                                   canonicalSnapshotBytes));
  const fs::path canonicalSnapshotPath = tempDir / "canonical-snapshot.mvr";
  WriteArchiveBytes(canonicalSnapshotPath, canonicalSnapshotBytes);
  assert(!ReadFirstSymbolUuid(canonicalSnapshotPath).empty());

  const fs::path projectPath = tempDir / "canonical-project.pstg";
  assert(cfg.SaveProject(projectPath.string()));
  const auto projectEntries = ReadArchiveTextEntries(projectPath);
  const auto projectSceneIt = projectEntries.find("scene.mvr");
  assert(projectSceneIt != projectEntries.end());
  const fs::path projectScenePath = tempDir / "project-scene.mvr";
  const std::vector<uint8_t> projectSceneArchive(
      projectSceneIt->second.begin(), projectSceneIt->second.end());
  WriteArchiveBytes(projectScenePath, projectSceneArchive);
  assert(!ReadFirstSymbolUuid(projectScenePath).empty());

  // The GUI defaults to canonical output even with a saved compatibility preference.
  const fs::path normalGuiPath = tempDir / "normal-gui-export.mvr";
  const auto normalOptions = ResolveStandaloneMvrExportOptions(
      mvr::preferences::LoadExportOptions(cfg));
  assert(exporter.ExportToFile(normalGuiPath.string(), normalOptions));
  AssertCanonicalArchiveContentEqual(normalGuiPath, projectScenePath);
  std::string orderError;
  const auto normalOrder = tests::archive::ReadRawCentralDirectoryEntryNames(
      normalGuiPath.string(), orderError);
  assert(orderError.empty());
  const auto projectOrder = tests::archive::ReadRawCentralDirectoryEntryNames(
      projectScenePath.string(), orderError);
  assert(orderError.empty());
  assert(normalOrder == projectOrder);

  std::vector<uint8_t> projectSceneBytes;
  assert(exporter.ExportToBuffer(projectSceneBytes));
  assert(!projectSceneBytes.empty());

  assert(sceneNode->FirstChildElement("UserData") == nullptr);
  tinyxml2::XMLElement *rootUserData = xml.FirstChildElement("GeneralSceneDescription")->FirstChildElement("UserData");
  assert(rootUserData != nullptr);
  tinyxml2::XMLElement *rootData = rootUserData->FirstChildElement("Data");
  assert(rootData != nullptr);
  assert(rootData->FirstChildElement("TrussSidecarManifest") == nullptr);
  tinyxml2::XMLElement *trussInfoMap = rootData->FirstChildElement("TrussInfoMap");
  assert(trussInfoMap != nullptr);
  tinyxml2::XMLElement *trussInfo = trussInfoMap->FirstChildElement("TrussInfo");
  assert(trussInfo != nullptr);
  assert(std::string(trussInfo->Attribute("uuid")) == truss.uuid);
  const std::string auxiliaryArchiveName =
      trussInfo->FirstChildElement("AuxGdtf")->GetText();
  assert(fs::path(auxiliaryArchiveName).filename().generic_string() ==
         auxiliaryArchiveName);
  assert(entries.find(auxiliaryArchiveName) != entries.end());
  assert(std::string(trussInfo->FirstChildElement("Manufacturer")->GetText()) ==
         truss.manufacturer);
  assert(std::string(trussInfo->FirstChildElement("Model")->GetText()) ==
         truss.model);
  assert(std::abs(std::stof(trussInfo->FirstChildElement("Length")->GetText()) -
                  truss.lengthMm) < 0.001f);
  assert(std::abs(std::stof(trussInfo->FirstChildElement("Width")->GetText()) -
                  truss.widthMm) < 0.001f);
  assert(std::abs(std::stof(trussInfo->FirstChildElement("Height")->GetText()) -
                  truss.heightMm) < 0.001f);
  assert(std::abs(std::stof(trussInfo->FirstChildElement("Weight")->GetText()) -
                  truss.weightKg) < 0.001f);
  assert(trussInfo->FirstChildElement("Load") == nullptr);

  scene.trusses.at(truss.uuid).manualLoadKg = 123.45f;
  scene.trusses.at(truss.uuid).hasManualLoadOverride = true;
  const fs::path manualLoadMvrPath = tempDir / "manual-load.mvr";
  assert(exporter.ExportToFile(manualLoadMvrPath.string()));
  const auto manualLoadEntries = ReadArchiveTextEntries(manualLoadMvrPath);
  tinyxml2::XMLDocument manualLoadXml;
  assert(manualLoadXml.Parse(
             manualLoadEntries.at("GeneralSceneDescription.xml").c_str()) ==
         tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *manualLoadInfo =
      manualLoadXml.FirstChildElement("GeneralSceneDescription")
          ->FirstChildElement("UserData")
          ->FirstChildElement("Data")
          ->FirstChildElement("TrussInfoMap")
          ->FirstChildElement("TrussInfo");
  assert(manualLoadInfo != nullptr);
  tinyxml2::XMLElement *manualLoad = manualLoadInfo->FirstChildElement("Load");
  assert(manualLoad != nullptr);
  assert(std::string(manualLoad->Attribute("unit")) == "kg");
  assert(std::string(manualLoad->Attribute("source")) == "Manual");
  scene.trusses.at(truss.uuid).manualLoadKg = 0.0f;
  scene.trusses.at(truss.uuid).hasManualLoadOverride = false;

  cfg.Reset();
  {
    MvrImporter importer;
    assert(importer.ImportFromFile(mvrPath.string(), false, false));
  }
  auto &importedScene = ConfigManager::Get().GetScene();
  assert(importedScene.groupObjects.size() == 1);
  assert(importedScene.trusses.size() == 1);
  const Truss &importedTruss = importedScene.trusses.begin()->second;
  assert(importedTruss.parentGroupUuid == group.uuid);
  assert(MatrixEqual(importedTruss.localTransform, editedTrussLocal));
  assert(MatrixEqual(importedTruss.transform, editedTrussWorld));
  assert(!MatrixEqual(importedTruss.transform, originalTrussWorld));
  assert(MatrixEqual(importedScene.sceneObjects.at(sibling.uuid).transform,
                     siblingWorld));
  assert(importedTruss.sourceRepresentation == Truss::GeometryRepresentation::SymbolSymdef);
  assert(importedTruss.sourceSymbolUuid == sourceSymbolUuid);
  assert(!importedTruss.perastageAuxGdtfArchivePath.empty());
  assert(!fs::path(importedTruss.perastageAuxGdtfArchivePath).is_absolute());
  assert(fs::path(importedTruss.perastageAuxGdtfArchivePath)
             .filename()
             .generic_string() == importedTruss.perastageAuxGdtfArchivePath);
  const fs::path importedResourceRoot = importedScene.basePath;
  const fs::path importedAuxiliaryPath =
      importedResourceRoot / importedTruss.perastageAuxGdtfArchivePath;
  assert(fs::exists(importedAuxiliaryPath));
  assert(IsPathWithin(importedResourceRoot, importedAuxiliaryPath));
  assert(importedTruss.manufacturer == "Perastage");
  assert(importedTruss.model == "Tower 40");
  assert(std::abs(importedTruss.lengthMm - truss.lengthMm) < 0.001f);
  assert(std::abs(importedTruss.widthMm - truss.widthMm) < 0.001f);
  assert(std::abs(importedTruss.heightMm - truss.heightMm) < 0.001f);
  assert(std::abs(importedTruss.weightKg - truss.weightKg) < 0.001f);
  assert(importedTruss.crossSection == truss.crossSection);
  const std::string importedAuxiliaryArchiveName =
      importedTruss.perastageAuxGdtfArchivePath;

  const fs::path secondMvrPath = tempDir / "roundtrip-second.mvr";
  assert(MvrExporter().ExportToFile(secondMvrPath.string()));
  const auto secondEntries = ReadArchiveTextEntries(secondMvrPath);
  tinyxml2::XMLDocument secondXml;
  assert(secondXml.Parse(
             secondEntries.at("GeneralSceneDescription.xml").c_str()) ==
         tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *secondInfo =
      secondXml.FirstChildElement("GeneralSceneDescription")
          ->FirstChildElement("UserData")
          ->FirstChildElement("Data")
          ->FirstChildElement("TrussInfoMap")
          ->FirstChildElement("TrussInfo");
  assert(secondInfo != nullptr);
  const std::string secondAuxiliaryName =
      secondInfo->FirstChildElement("AuxGdtf")->GetText();
  assert(secondAuxiliaryName == importedAuxiliaryArchiveName);
  assert(secondEntries.find(secondAuxiliaryName) != secondEntries.end());
  assert(CountArchiveEntries(secondMvrPath, secondAuxiliaryName) == 1);

  // Run the live and OSC adapters with the production project mutation host.
  {
    namespace access = perastage::scene_access;
    const access::OrganizationReference owner{access::OrganizationKind::Group, group.uuid};
    assert(cfg.SetSceneAccess(owner, access::Action::Lock) == access::ChangeResult::Changed);
    cfg.SetSelectedTrusses({truss.uuid});
    cfg.ClearHistory();
    cfg.MarkSaved();
    auto selected = position_selection::SelectionFrom(cfg);
    GuiProjectMutationHost host(cfg);
    perastage::command::ExecutionContext context{importedScene, selected, host};
    const auto oldTransform = importedScene.trusses.at(truss.uuid).transform;
    const auto oldRenderRevision = cfg.GetRenderRevision();
    const auto oldSelectionRevision = cfg.GetSelectionRevision();
    const nlohmann::json request = {
        {"schema_version", 1}, {"request_id", "locked-truss"}, {"operation", "execute"},
        {"value", "scene.transform.batch"},
        {"arguments", {{"target_kinds", {"truss"}}, {"target_uuids", {truss.uuid}},
                       {"component_kinds", {"position"}}, {"axes", {"x"}},
                       {"values", {7.125}}, {"modes", {"absolute"}}, {"spaces", {"world"}}}}};
    const perastage::osc::Message message{
        "/perastage/transform/position", {std::string("x"), 7.125f, false, std::string("world"), false}};
    const auto live = perastage::live::ExecuteRequest(request.dump(), context, {});
    const auto osc = perastage::osc::ExecuteMessage(message, context, {});
    assert(!live.mutation.sceneChanged && !osc.mutation.sceneChanged);
    assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform, oldTransform));
    assert(!cfg.CanUndo() && !cfg.IsDirty());
    assert(cfg.GetRenderRevision() == oldRenderRevision && cfg.GetSelectionRevision() == oldSelectionRevision);
    assert(cfg.SetSceneAccess(owner, access::Action::Unlock) == access::ChangeResult::Changed);
    cfg.SetSelectedTrusses({truss.uuid});
    selected = position_selection::SelectionFrom(cfg);
    assert(perastage::live::ExecuteRequest(request.dump(), context, {}).mutation.sceneChanged);
    assert(!cfg.Undo().empty());
    assert(perastage::osc::ExecuteMessage(message, context, {}).mutation.sceneChanged);
    assert(!cfg.Undo().empty());
  }

  {
    namespace command = perastage::command;
    namespace query = perastage::query;
    using perastage::scene_identity::ObjectKind;
    cfg.ClearHistory();
    cfg.MarkSaved();
    auto selected = position_selection::SelectionFrom(cfg);
    GuiProjectMutationHost host(cfg);
    command::ExecutionContext context{importedScene, selected, host};
    const auto authored = importedScene.trusses.at(truss.uuid).transform;
    auto dragged = authored;
    dragged.o[0] += 1500.0f;
    scene_motion::Preview preview;
    const scene_grouping::SceneTransformTarget target{MvrNodeType::Truss, truss.uuid};
    preview.Capture(importedScene, std::span(&target, 1));
    scene_node_operations::ApplyExactWorldTransform(
        importedScene, target.type, target.uuid, dragged);
    preview.Record(importedScene);
    bool previewCancelled = false;
    cfg.OwnScenePreview(&preview, [&] {
      preview.Restore(importedScene);
      cfg.InvalidateScenePreviewRenderData();
      previewCancelled = true;
    });
    auto expected = authored;
    expected.o[1] += 2000.0f;
    const query::PropertyEdit edit{{ObjectKind::Truss, truss.uuid},
                                   "transform.position.y", double(expected.o[1])};
    std::unique_ptr<command::MutationTransaction> transaction;
    const auto result = query::ApplyPropertyEdits(importedScene, std::span(&edit, 1),
        std::cref(cfg.GetSceneAccessIndex()), [&] {
          transaction = std::make_unique<command::MutationTransaction>(context);
        });
    assert(transaction && previewCancelled && result.worldTransformChanged);
    const auto mutation = transaction->Commit({true, false}, "edit Y during preview");
    assert(mutation.undoEntryRecorded);
    const auto actual = importedScene.trusses.at(truss.uuid).transform;
    assert(MatrixEqual(MatrixUtils::Multiply(importedScene.groupObjects.at(group.uuid).transform,
                importedScene.trusses.at(truss.uuid).localTransform), expected));
    assert(cfg.Undo() == "edit Y during preview");
    assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform, authored));
    assert(cfg.Redo() == "edit Y during preview");
    const auto redone = importedScene.trusses.at(truss.uuid).transform;
    if (!MatrixEqual(actual, expected) || !MatrixEqual(redone, expected)) {
      std::cerr << "Editing only Y after rollback: authored X=" << authored.o[0]
                << " mm, cancelled preview X=" << dragged.o[0]
                << " mm, committed X=" << actual.o[0]
                << " mm, redone X=" << redone.o[0]
                << " mm; requested Y=" << expected.o[1]
                << " mm, committed Y=" << actual.o[1] << " mm.\n";
      return 1;
    }
  }

  // Position edits use the real GUI mutation publisher and canonical archives.
  cfg.ClearHistory();
  cfg.SetSelectedTrusses({truss.uuid});
  auto positionSelection = position_selection::SelectionFrom(cfg);
  GuiProjectMutationHost positionHost(cfg);
  perastage::command::ExecutionContext positionContext{
      importedScene, positionSelection, positionHost};
  int sceneNotifications = 0;
  int selectionNotifications = 0;
  int preferenceNotifications = 0;
  const auto listener = cfg.SubscribeChanges([&](ConfigManager::Change change) {
    if (change == ConfigManager::Change::Scene) ++sceneNotifications;
    if (change == ConfigManager::Change::Selection) ++selectionNotifications;
    if (change == ConfigManager::Change::Preferences) ++preferenceNotifications;
  });
  const auto oldPosition = importedScene.trusses.at(truss.uuid).transform;
  auto edit = position_selection::SetAxis(positionContext, {false, false, false, false},
      0, "7.125", Units::DistanceUnitSystem::Metric);
  assert(edit.Success() && edit.mutation.undoEntryRecorded && cfg.IsDirty());
  assert(importedScene.trusses.at(truss.uuid).transform.o[0] == 7125.0f);
  assert(cfg.Undo() == "Position Tool" && !cfg.CanUndo());
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform, oldPosition));
  assert(cfg.Redo() == "Position Tool");
  assert(importedScene.trusses.at(truss.uuid).transform.o[0] == 7125.0f);

  cfg.SetSelectedTrusses({});
  cfg.SetSelectedGroupObjects({group.uuid});
  positionSelection = position_selection::SelectionFrom(cfg);
  const Matrix childLocalBefore = importedScene.trusses.at(truss.uuid).localTransform;
  edit = position_selection::SetAxis(positionContext, {}, 1, "-4.25",
                                     Units::DistanceUnitSystem::Metric);
  assert(edit.Success() && edit.mutation.sceneChanged);
  assert(importedScene.groupObjects.at(group.uuid).transform.o[1] == -4250.0f);
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).localTransform, childLocalBefore));
  const MvrScene positioned = importedScene;
  assert(cfg.Undo() == "Position Tool");
  assert(cfg.GetSelectedGroupObjects() == std::vector<std::string>{group.uuid});
  assert(cfg.Redo() == "Position Tool");
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform,
                     positioned.trusses.at(truss.uuid).transform));
  positionSelection = {{}, {truss.uuid}, {}, {sibling.uuid}};
  cfg.SetSelectedGroupObjects({});
  cfg.SetSelectedTrusses({truss.uuid});
  cfg.SetSelectedSceneObjects({sibling.uuid});
  const MvrScene multiBefore = importedScene;
  edit = position_selection::SetAxis(positionContext, {false, false, false, false},
      2, "1.5", Units::DistanceUnitSystem::Metric);
  assert(edit.Success());
  assert(importedScene.trusses.at(truss.uuid).transform.o[2] == 1500.0f);
  assert(importedScene.sceneObjects.at(sibling.uuid).transform.o[2] == 1500.0f);
  assert(cfg.Undo() == "Position Tool");
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform,
                     multiBefore.trusses.at(truss.uuid).transform));
  assert(MatrixEqual(importedScene.sceneObjects.at(sibling.uuid).transform,
                     multiBefore.sceneObjects.at(sibling.uuid).transform));
  assert(cfg.Redo() == "Position Tool");
  cfg.SetValue("ui_distance_unit_system", "imperial");
  assert(sceneNotifications >= 6 && selectionNotifications >= 6 && preferenceNotifications > 0);
  cfg.UnsubscribeChanges(listener);

  const MvrScene finalPositions = importedScene;
  const fs::path positionedProject = tempDir / "positioned.pstg";
  const fs::path positionedMvr = tempDir / "positioned.mvr";
  assert(cfg.SaveProject(positionedProject.string()));
  assert(MvrExporter().ExportToFile(positionedMvr.string()));
  cfg.Reset();
  assert(cfg.LoadProject(positionedProject.string()));
  assert(MatrixEqual(importedScene.groupObjects.at(group.uuid).transform,
                     finalPositions.groupObjects.at(group.uuid).transform));
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform,
                     finalPositions.trusses.at(truss.uuid).transform));
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).localTransform,
                     finalPositions.trusses.at(truss.uuid).localTransform));
  assert(importedScene.trusses.at(truss.uuid).parentGroupUuid == group.uuid);
  cfg.Reset();
  assert(MvrImporter().ImportFromFile(positionedMvr.string(), false, false));
  assert(MatrixEqual(importedScene.groupObjects.at(group.uuid).transform,
                     finalPositions.groupObjects.at(group.uuid).transform));
  assert(MatrixEqual(importedScene.trusses.at(truss.uuid).transform,
                     finalPositions.trusses.at(truss.uuid).transform));
  assert(importedScene.trusses.at(truss.uuid).parentGroupUuid == group.uuid);

  Truss &missingAuxiliaryTruss = importedScene.trusses.begin()->second;
  missingAuxiliaryTruss.gdtfSpec.clear();
  missingAuxiliaryTruss.perastageAuxGdtfArchivePath = "missing-explicit.gdtf";
  const fs::path missingAuxiliaryMvrPath =
      tempDir / "missing-explicit-auxiliary.mvr";
  MvrExporter missingAuxiliaryExporter;
  assert(missingAuxiliaryExporter.ExportToFile(
      missingAuxiliaryMvrPath.string()));
  assert(std::any_of(missingAuxiliaryExporter.GetExportDiagnostics().begin(),
                     missingAuxiliaryExporter.GetExportDiagnostics().end(),
                     [](const MvrExportDiagnostic &diagnostic) {
                       return diagnostic.code ==
                                  MvrExportDiagnosticCode::InternalRecovery &&
                              diagnostic.userVisible;
                     }));
  const auto missingAuxiliaryEntries =
      ReadArchiveTextEntries(missingAuxiliaryMvrPath);
  assert(missingAuxiliaryEntries.find("missing-explicit.gdtf") ==
         missingAuxiliaryEntries.end());
  assert(missingAuxiliaryEntries.at("GeneralSceneDescription.xml")
             .find("<AuxGdtf>") == std::string::npos);

  cfg.Reset();
  MvrImporter manualLoadImporter;
  assert(manualLoadImporter.ImportFromFile(manualLoadMvrPath.string(), false,
                                           false));
  const Truss &manualLoadImportedTruss =
      ConfigManager::Get().GetScene().trusses.begin()->second;
  assert(manualLoadImportedTruss.hasManualLoadOverride);
  assert(std::abs(manualLoadImportedTruss.manualLoadKg - 123.45f) < 0.001f);

  const fs::path legacyMvrPath = tempDir / "legacy-truss-userdata.mvr";
  {
    wxFileOutputStream legacyOut(legacyMvrPath.generic_string());
    assert(legacyOut.IsOk());
    wxZipOutputStream legacyZip(legacyOut);
    const std::string legacyXml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<GeneralSceneDescription verMajor=\"1\" verMinor=\"6\" provider=\"Perastage\" providerVersion=\"test\">"
        "<Scene><Layers><Layer name=\"Default\"><ChildList>"
        "<Truss uuid=\"uuid_17311332189900\" name=\"Legacy Truss\">"
        "<Matrix>1,0,0,0,1,0,0,0,1,0,0,0</Matrix>"
        "<FixtureID>1</FixtureID><FixtureIDNumeric>1</FixtureIDNumeric>"
        "<UserData><Data provider=\"Perastage\" ver=\"1.0\"><TrussInfo uuid=\"uuid_17311332189900\">"
        "<Manufacturer>Legacy Maker</Manufacturer><Model>Legacy Model</Model><Length unit=\"mm\">2500</Length>"
        "<Width unit=\"mm\">400</Width><Height unit=\"mm\">400</Height><Weight unit=\"kg\">30</Weight>"
        "<CrossSection>40x40</CrossSection><HangPos>Legacy Position</HangPos>"
        "</TrussInfo></Data></UserData></Truss>"
        "</ChildList></Layer></Layers></Scene></GeneralSceneDescription>";
    assert(legacyZip.PutNextEntry("GeneralSceneDescription.xml"));
    legacyZip.Write(legacyXml.data(), legacyXml.size());
    legacyZip.Close();
  }

  cfg.Reset();
  MvrImporter legacyImporter;
  assert(legacyImporter.ImportFromFile(legacyMvrPath.string(), false, false));
  MvrScene &legacyImportedScene = ConfigManager::Get().GetScene();
  assert(legacyImportedScene.trusses.size() == 1);
  const Truss &legacyImportedTruss = legacyImportedScene.trusses.begin()->second;
  assert(CanonicalizeUuid(legacyImportedTruss.uuid) == legacyImportedTruss.uuid);
  assert(legacyImportedTruss.manufacturer == "Legacy Maker");
  assert(legacyImportedTruss.model == "Legacy Model");
  assert(legacyImportedTruss.lengthMm == 2500.0f);
  const fs::path migratedMvrPath = tempDir / "legacy-truss-migrated.mvr";
  assert(exporter.ExportToFile(migratedMvrPath.string()));
  const auto migratedEntries = ReadArchiveTextEntries(migratedMvrPath);
  tinyxml2::XMLDocument migratedXml;
  assert(migratedXml.Parse(migratedEntries.at("GeneralSceneDescription.xml").c_str()) ==
         tinyxml2::XML_SUCCESS);
  tinyxml2::XMLElement *migratedRoot = migratedXml.FirstChildElement("GeneralSceneDescription");
  assert(migratedRoot != nullptr);
  bool sawMigratedTrussInfo = false;
  std::vector<tinyxml2::XMLElement *> migratedStack{migratedRoot};
  while (!migratedStack.empty()) {
    tinyxml2::XMLElement *node = migratedStack.back();
    migratedStack.pop_back();
    if (std::string(node->Name()) == "Truss") {
      assert(node->FirstChildElement("UserData") == nullptr);
      const char *uuid = node->Attribute("uuid");
      assert(uuid != nullptr);
      assert(CanonicalizeUuid(uuid) == std::string(uuid));
    }
    if (std::string(node->Name()) == "TrussInfo") {
      const char *uuid = node->Attribute("uuid");
      assert(uuid != nullptr);
      assert(CanonicalizeUuid(uuid) == std::string(uuid));
      sawMigratedTrussInfo = true;
    }
    for (tinyxml2::XMLElement *child = node->FirstChildElement(); child;
         child = child->NextSiblingElement())
      migratedStack.push_back(child);
  }
  assert(sawMigratedTrussInfo);

  cfg.Reset();
  MvrScene &generatedScene = cfg.GetScene();
  generatedScene.basePath = tempDir.generic_string();
  generatedScene.symdefs[symdefUuid].geometries = {symGeo};
  GroupObject generatedGroup = group;
  generatedGroup.uuid = "44444444-4444-4444-4444-444444444444";
  generatedGroup.children.clear();
  generatedScene.groupObjects[generatedGroup.uuid] = generatedGroup;
  Truss generatedTruss = truss;
  generatedTruss.uuid = "55555555-5555-5555-5555-555555555555";
  generatedTruss.sourceSymbolUuid.clear();
  generatedTruss.parentGroupUuid = generatedGroup.uuid;
  generatedScene.trusses[generatedTruss.uuid] = generatedTruss;
  generatedScene.groupObjects[generatedGroup.uuid].children.push_back(
      {MvrNodeType::Truss, generatedTruss.uuid});

  const fs::path generatedA = tempDir / "generated-a.mvr";
  const fs::path generatedB = tempDir / "generated-b.mvr";
  assert(exporter.ExportToFile(generatedA.string()));
  const std::string generatedSymbolUuidA = ReadFirstSymbolUuid(generatedA);
  assert(CanonicalizeUuid(generatedSymbolUuidA) == generatedSymbolUuidA);
  assert(generatedSymbolUuidA != generatedTruss.uuid);
  assert(generatedSymbolUuidA != symdefUuid);
  assert(exporter.ExportToFile(generatedB.string()));
  assert(ReadFirstSymbolUuid(generatedB) == generatedSymbolUuidA);

  Truss collidingTruss = generatedTruss;
  collidingTruss.uuid = "66666666-6666-6666-6666-666666666666";
  collidingTruss.sourceSymbolUuid = sourceSymbolUuid;
  generatedScene.trusses[generatedTruss.uuid].sourceSymbolUuid = sourceSymbolUuid;
  generatedScene.trusses[collidingTruss.uuid] = collidingTruss;
  generatedScene.groupObjects[generatedGroup.uuid].children.push_back(
      {MvrNodeType::Truss, collidingTruss.uuid});
  const fs::path collisionMvr = tempDir / "collision.mvr";
  // Repair on the snapshot with a visible identity finding; retain both
  // instances.
  assert(exporter.ExportToFile(collisionMvr.string()));
  assert(!exporter.GetExportDiagnostics().empty());
  MvrImportResult collisionImport;
  MvrImporter collisionReader;
  MvrImportOptions collisionOptions;
  collisionOptions.promptConflicts = false;
  collisionOptions.applyDictionary = false;
  assert(collisionReader.ImportFromFile(collisionMvr.string(), collisionImport,
                                        MvrImportMode::ParseOnly,
                                        collisionOptions));
  assert(collisionImport.scene.trusses.size() == 2);
  std::set<std::string> instanceIdentities;
  for (const auto &[uuid, value] : collisionImport.scene.trusses)
    assert(instanceIdentities.insert(value.sourceSymbolUuid).second);
  assert(generatedScene.trusses.at(collidingTruss.uuid).sourceSymbolUuid ==
         sourceSymbolUuid);

  Truss typeA;
  typeA.symbolFile = symModel.generic_string();
  typeA.modelFile = symModel.generic_string();
  typeA.manufacturer = "Perastage";
  typeA.model = "Tower 40";
  typeA.lengthMm = 3000.0f;
  typeA.widthMm = 400.0f;
  typeA.heightMm = 400.0f;
  typeA.weightKg = 40.0f;
  typeA.crossSection = "GenericTruss";

  Truss typeASame = typeA;
  Truss typeB = typeA;
  typeB.model = "Tower 50";

  const fs::path gdtfA1 = tempDir / "typeA1.gdtf";
  const fs::path gdtfA2 = tempDir / "typeA2.gdtf";
  const fs::path gdtfB = tempDir / "typeB.gdtf";
  std::string error;
  assert(BuildTrussGdtfFromInstance(typeA, gdtfA1, &error));
  assert(BuildTrussGdtfFromInstance(typeASame, gdtfA2, &error));
  assert(BuildTrussGdtfFromInstance(typeB, gdtfB, &error));
  AssertGeneratedTrussGdtfStructure(gdtfA1, "GenericTruss", 3.0f, 0.4f, 0.4f);
  assert(ReadFixtureTypeIdFromGdtf(gdtfA1) == ReadFixtureTypeIdFromGdtf(gdtfA2));
  assert(ReadFixtureTypeIdFromGdtf(gdtfA1) != ReadFixtureTypeIdFromGdtf(gdtfB));

  CheckLivePatchHistory(cfg);
  return 0;
}
