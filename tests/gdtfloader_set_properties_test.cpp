/*
 * This file is part of Perastage.
 */
#include "gdtf/editor/standalone_save.h"
#include "../app/open_request.h"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <fstream>
#include <iterator>
#include <iostream>
#include <unordered_map>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <tinyxml2.h>
#include <wx/init.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"

#include "../core/gdtf_canonicalizer.h"
#include "gdtf_description_reader.h"
#include "inspection/xml_schema_validation.h"
#include "../core/wx_path_utils.h"
#include "../viewer3d/gdtfloader.h"

namespace fs = std::filesystem;

namespace {

// Reads the current ZIP entry contents as bytes.
std::string ReadCurrentZipEntry(wxZipInputStream &zip) {
  std::string content;
  char buffer[4096];
  while (true) {
    zip.Read(buffer, sizeof(buffer));
    const size_t bytes = zip.LastRead();
    if (bytes == 0)
      break;
    content.append(buffer, bytes);
  }
  return content;
}

// Writes a canonical minimal GDTF 1.2 archive for mutation tests.
std::string MakeBaseGdtf(bool withPowerTarget = true, const std::string &children = {}) {
  const fs::path outPath = fs::temp_directory_path() /
                           (std::string("makebasegdtf_") +
                            std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) +
                            ".gdtf");
  auto builder = tests::gdtf::BuildMinimalValidFixture();
  std::string xml = builder.BuildDescriptionXml();
  if (!children.empty()) {
    const auto at = xml.find("/></Geometries>");
    assert(at != std::string::npos);
    xml.replace(at, 2, ">" + children + "</Geometry>");
  }
  if (withPowerTarget) xml.insert(xml.find("</PhysicalDescriptions>"), "<Properties><PowerConsumption Connector=\"PowerCON\" Value=\"100\"/></Properties>");
  wxFileOutputStream output(WxPathUtils::WxStringFromFilesystemPath(outPath));
  wxZipOutputStream zip(output);
  zip.PutNextEntry("description.xml"); zip.Write(xml.data(), xml.size());
  const std::string sentinel = "sentinel-resource-bytes";
  zip.PutNextEntry("resources/sentinel.bin"); zip.Write(sentinel.data(), sentinel.size());
  zip.Close(); output.Close();
  return outPath.string();
}

// Reads all regular entries from a GDTF archive.
std::unordered_map<std::string, std::string> ReadArchiveEntries(const fs::path &archivePath) {
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(archivePath));
  assert(input.IsOk());
  wxZipInputStream zipInput(input);
  std::unordered_map<std::string, std::string> entries;
  std::unique_ptr<wxZipEntry> entry;
  while ((entry.reset(zipInput.GetNextEntry())), entry) {
    if (entry->IsDir())
      continue;
    const auto logicalName =
        tests::archive::NormalizePresentedArchivePath(entry->GetName().ToStdString());
    assert(logicalName.ok);
    entries[logicalName.path] = ReadCurrentZipEntry(zipInput);
  }
  return entries;
}

// Reads an entire file as bytes for publication-preservation checks.
std::string ReadFileBytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// Parses a required GDTF float token and verifies exact float roundtrip semantics.
void AssertGdtfFloatRoundtrips(tinyxml2::XMLElement *element, float expected) {
  assert(element != nullptr);
  const char *value = element->Attribute("Value");
  assert(value != nullptr);
  assert(std::string(value).find(',') == std::string::npos);
  char *end = nullptr;
  const float parsed = std::strtof(value, &end);
  assert(end != value && end != nullptr && *end == '\0');
  assert(std::memcmp(&parsed, &expected, sizeof(float)) == 0);
}

// Returns an XML property node from a mutated GDTF description.
tinyxml2::XMLElement *FindPhysicalProperty(tinyxml2::XMLDocument &doc,
                                           const char *name) {
  tinyxml2::XMLElement *fixtureType = doc.FirstChildElement("GDTF");
  assert(fixtureType != nullptr);
  fixtureType = fixtureType->FirstChildElement("FixtureType");
  assert(fixtureType != nullptr);
  tinyxml2::XMLElement *properties =
      fixtureType->FirstChildElement("PhysicalDescriptions");
  assert(properties != nullptr);
  properties = properties->FirstChildElement("Properties");
  assert(properties != nullptr);
  tinyxml2::XMLElement *property = properties->FirstChildElement(name);
  assert(property != nullptr);
  return property;
}

// Reports whether a sibling mutation temporary archive remains beside the target.
bool HasSiblingMutationTempArchive(const fs::path &targetPath) {
  std::error_code ec;
  for (const auto &entry : fs::directory_iterator(targetPath.parent_path(), ec)) {
    if (ec)
      return true;
    const std::string filename = entry.path().filename().string();
    if (filename.rfind(targetPath.filename().string() + ".tmp.", 0) == 0)
      return true;
  }
  return false;
}

// Verifies that stored ZIP central-directory paths are canonical.
void VerifyRawArchiveNames(const fs::path &archivePath,
                           const std::vector<std::string> &expectedNames) {
  std::string error;
  const std::vector<std::string> rawNames =
      tests::archive::ReadRawCentralDirectoryEntryNames(archivePath.string(), error);
  assert(error.empty());
  for (const std::string &expectedName : expectedNames) {
    assert(std::find(rawNames.begin(), rawNames.end(), expectedName) !=
           rawNames.end());
  }
  for (const std::string &rawName : rawNames) {
    assert(rawName.find('\\') == std::string::npos);
  }
}

// Verifies that an injected publication failure preserves the original archive.
void VerifyInjectedPublicationFailurePreservesOriginal() {
  const std::string gdtfPath = MakeBaseGdtf();
  const std::string before = ReadFileBytes(gdtfPath);
  GdtfDocumentMutationRequest request;
  request.weightSet = true;
  request.weightKg = 1.0f;
  GdtfDocumentMutationPublicationHooks hooks;
  hooks.beforeStage = [](const std::string &stage, std::string &error) {
    if (stage == "BeforeAtomicReplace") {
      error = "injected replace failure";
      return false;
    }
    return true;
  };
  const GdtfDocumentMutationResult mutation =
      MutateGdtfDocumentWithResult(gdtfPath, request, "Perastage Tests", &hooks);
  assert(!mutation.success);
  assert(!mutation.errors.empty());
  assert(mutation.errors.front().find("BeforeAtomicReplace") != std::string::npos);
  assert(ReadFileBytes(gdtfPath) == before);
  assert(!HasSiblingMutationTempArchive(gdtfPath));
  std::error_code ec;
  fs::remove(gdtfPath, ec);
}

// Verifies finite physical-property values serialize as shortest roundtrip floats.
void VerifyFiniteFloatSerialization(float value) {
  const std::string gdtfPath = MakeBaseGdtf();
  GdtfDocumentMutationRequest request;
  request.weightSet = true;
  request.weightKg = value;
  request.powerSet = true;
  request.powerW = value;
  const GdtfDocumentMutationResult mutation =
      MutateGdtfDocumentWithResult(gdtfPath, request, "Perastage Tests");
  assert(mutation.success);
  assert(mutation.errors.empty());
  assert(mutation.atomicReplacementCompleted);

  const auto entries = ReadArchiveEntries(gdtfPath);
  auto descriptionIt = entries.find("description.xml");
  assert(descriptionIt != entries.end());
  tinyxml2::XMLDocument doc;
  assert(doc.Parse(descriptionIt->second.c_str(), descriptionIt->second.size()) ==
         tinyxml2::XML_SUCCESS);
  AssertGdtfFloatRoundtrips(FindPhysicalProperty(doc, "Weight"), value);
  AssertGdtfFloatRoundtrips(FindPhysicalProperty(doc, "PowerConsumption"), value);

  std::error_code ec;
  fs::remove(gdtfPath, ec);
}

// Verifies non-finite physical-property values fail before publication.
void VerifyNonFiniteFloatRejected(float value) {
  const std::string gdtfPath = MakeBaseGdtf();
  const std::string before = ReadFileBytes(gdtfPath);
  GdtfDocumentMutationRequest request;
  request.weightSet = true;
  request.weightKg = value;
  request.powerSet = true;
  request.powerW = value;
  const GdtfDocumentMutationResult mutation =
      MutateGdtfDocumentWithResult(gdtfPath, request, "Perastage Tests");
  assert(!mutation.success);
  assert(!mutation.errors.empty());
  assert(mutation.errors.front().find("non-finite") != std::string::npos);
  assert(!mutation.atomicReplacementCompleted);
  assert(ReadFileBytes(gdtfPath) == before);
  assert(!HasSiblingMutationTempArchive(gdtfPath));

  std::error_code ec;
  fs::remove(gdtfPath, ec);
}

// Every intentional publication keeps project/private resources out of GDTF.
void VerifyPhysicalMutationStandardizesLegacySymbols() {
  const auto path = fs::temp_directory_path() / "perastage-physical-legacy-symbols.gdtf";
  const std::string authored = "<svg viewBox=\"0 0 10 10\"><polygon points=\"0,0 10,0 10,10\"/></svg>";
  const std::string legacy = "<svg data-perastage-symbol-version=\"1\" viewBox=\"0 0 10 10\"><polygon points=\"0,0 10,0 10,10\"/></svg>";
  tests::gdtf::BuildMinimalValidFixture().WithModelResource("main")
      .WithArchiveEntry("perastage/symbols/main/top.svg", legacy)
      .WithArchiveEntry("models/svg/main.svg", legacy)
      .WithArchiveEntry("models/svg/main_bottom.svg", legacy)
      .WithArchiveEntry("models/svg_front/main.svg", authored).WriteArchive(path);
  const auto original = ReadFileBytes(path);
  GdtfDocumentMutationRequest request;
  assert(MutateGdtfDocumentWithResult(path.string(), request, "Perastage Tests").success);
  assert(ReadFileBytes(path) == original);
  request.weightSet = true;
  request.weightKg = 5.5f;
  const auto mutation = MutateGdtfDocumentWithResult(path.string(), request, "Perastage Tests");
  assert(mutation.success && mutation.atomicReplacementCompleted);
  const auto entries = ReadArchiveEntries(path);
  assert(!entries.contains("perastage/symbols/main/top.svg"));
  assert(!entries.contains("models/svg/main_bottom.svg"));
  assert(entries.at("models/svg/main.svg").find("data-perastage-") == std::string::npos);
  assert(entries.at("models/svg_front/main.svg") == authored);
  assert(entries.at("description.xml").find("standardized legacy private symbol resources") != std::string::npos);
  tests::gdtf::BuildMinimalValidFixture()
      .WithArchiveEntry("models/svg/main.svg", "<svg data-perastage-symbol-version=\"1\"").WriteArchive(path);
  const auto invalidOriginal = ReadFileBytes(path);
  assert(!MutateGdtfDocumentWithResult(path.string(), request, "Perastage Tests").success);
  assert(ReadFileBytes(path) == invalidOriginal);
  fs::remove(path);
}

} // namespace

// Runs the GDTF property mutation publication regression test.
static void VerifyRouting() {
  using namespace startup;
  const auto cwd = fs::current_path();
  const auto direct = LocalOpen(L"\"sub/../L\u00e1mpara 3.GdTf\"", cwd);
  assert(direct && direct->kind == OpenKind::Gdtf);
  assert(PathUtils::PathFromUtf8(direct->path) == cwd / u8"L\u00e1mpara 3.GdTf");
  const auto url = LocalOpen("file://localhost/show/My%20Lamp.gdtf", cwd);
  assert(url && url->path.ends_with("My Lamp.gdtf"));
  assert(!LocalOpen("file://remote/show/private.gdtf", cwd));
  assert(!LocalOpen("https://example.org/a.gdtf", cwd));
  assert(!LocalOpen("unknown.xyz", cwd));
  const auto project = LocalOpen("show.PSTG", cwd);
  const auto mvr = LocalOpen("'show.MVR'", cwd);
  assert(project && project->kind == OpenKind::Project && mvr && mvr->kind == OpenKind::Mvr);
  assert(Plan({}, {}).NeedsProject() && !Plan({}, {}).project);
  assert(!Plan({}, {*direct}).NeedsProject());
  const auto finder = Plan({*direct, *url, *direct}, {*project});
  assert(!finder.NeedsProject() && finder.definitions.size() == 2);
  assert(Plan({*mvr}, {*project}).project == mvr->path);
  assert(Plan({}, {*project, *direct}).project == project->path);
}

static void VerifyPassiveAndComplex() {
  using namespace gdtf;
  const auto path = MakeBaseGdtf(false);
  auto xml = tests::gdtf::BuildMinimalValidFixture().BuildDescriptionXml();
  xml.replace(xml.find("<DMXModes>"), xml.find("</DMXModes>") + 11 - xml.find("<DMXModes>"), "<DMXModes/>");
  xml.replace(xml.find("<Wheels/>"), 9, "<Wheels><Wheel Name='Color'><Slot Name='Blue'/></Wheel></Wheels>");
  std::string error;
  const auto model = tests::gdtf::BuildMinimalValidGlb();
  assert(tests::archive::WriteStoredZipWithRawNames(path, {{"description.xml", xml},
      {"models/gltf/body.glb", model}, {"wheels/blue.png", "resource"}}, error));
  const auto before = FileVersion(path);
  auto draft = BuildStandaloneGdtfEditSession(path, GdtfWritePolicy::OverwriteOwnedFile);
  assert(!draft.InitialValues().weightKg && !draft.InitialValues().powerConsumptionW);
  assert(!draft.SetValue(GdtfFieldId::PowerConsumption, "12"));
  assert(draft.SetValue(GdtfFieldId::Weight, "0") && draft.IsDirty());
  assert(draft.SetValue(GdtfFieldId::Weight, "") && !draft.IsDirty());
  assert(draft.SetValue(GdtfFieldId::ShortName, "Passive"));
  assert(FileVersion(path) == before);
  error = PublishStandalone(draft, {path, before, before});
  if (!error.empty()) std::cerr << error << '\n';
  assert(error.empty());
  const auto document = LoadGdtfDocument(path);
  assert(document.Modes().empty() && document.Description().wheels.size() == 1);
  assert(document.Description().shortName == "Passive" && !document.Description().weightKgPresent);
  const auto files = ReadArchiveEntries(path);
  assert(files.at("models/gltf/body.glb") == model && files.at("wheels/blue.png") == "resource");
  fs::remove(path);
}

static void VerifyStandalone(const std::string &source) {
  using namespace gdtf;
  using F = GdtfFieldId;
  const auto original = ReadFileBytes(source);
  const fs::path copy = source + ".copy.gdtf";
  auto draft = BuildStandaloneGdtfEditSession(source, GdtfWritePolicy::OverwriteOwnedFile);
  assert(draft.InitialValues().weightKg == 12 && draft.InitialValues().powerConsumptionW == 380.125f);
  assert(draft.InitialValues().fixtureTypeDescription == "Corrected input");
  StandaloneSave save{source, FileVersion(source), FileVersion(source)};
  assert(PublishStandalone(draft, save).empty() && ReadFileBytes(source) == original);
  save.destination = copy;
  save.confirmedVersion = FileVersion(copy);
  auto error = PublishStandalone(draft, save);
  if (!error.empty()) std::cerr << error << '\n';
  assert(error.empty() && ReadFileBytes(copy.string()) == original);
  assert(draft.SetValue(F::ShortName, "Mini") && draft.SetValue(F::LongName, "Long name"));
  assert(draft.SetValue(F::Manufacturer, "Maker") && draft.SetValue(F::FixtureTypeName, "Name"));
  assert(draft.SetValue(F::FixtureTypeDescription, "Standalone"));
  assert(draft.SetValue(F::Weight, "0") && draft.SetValue(F::PowerConsumption, "0"));
  assert(ValidateStandalone(draft, save.openedVersion).empty());
  assert(draft.IsDirty() && ReadFileBytes(source) == original);
  assert(!PublishStandalone(draft, save).empty()); // Destination appeared after confirmation.
  save.confirmedVersion = FileVersion(copy);
  save.protectedRoots = {copy.parent_path()};
  assert(!PublishStandalone(draft, save).empty());
  save.protectedRoots.clear();
  save.backup = true;
  error = PublishStandalone(draft, save);
  if (!error.empty()) std::cerr << error << '\n';
  assert(error.empty() && ReadFileBytes(source) == original);
  assert(ReadFileBytes(copy.string() + ".bak") == original);
  const auto saved = LoadGdtfDocument(copy);
  const auto &s = saved.Description();
  assert(s.shortName == "Mini" && s.longName == "Long name" && s.manufacturer == "Maker");
  assert(s.fixtureTypeName == "Name" && s.description == "Standalone" && s.weightKgPresent && s.weightKg == 0);
  assert(s.electricalPower.planningW == 0 && s.electricalPower.beamTotalW == 60);
  assert(s.fixtureTypeId == draft.Document().Description().fixtureTypeId);
  assert(s.revisions.size() == draft.Document().Description().revisions.size() + 1);
  assert(ReadArchiveEntries(copy.string()).at("resources/sentinel.bin") == "sentinel-resource-bytes");
  assert(!PublishStandalone(draft, save).empty());
  draft.Reset();
  assert(!draft.IsDirty());
  auto other = BuildStandaloneGdtfEditSession(copy, GdtfWritePolicy::OverwriteOwnedFile);
  auto competing = other;
  const auto version = FileVersion(copy);
  StandaloneSave replace{copy, version, version};
  assert(other.SetValue(F::LongName, "Revision two"));
  auto lockPath = copy;
  lockPath += ".perastage-lock";
  assert(fs::create_directory(lockPath));
  assert(!PublishStandalone(other, replace).empty() && FileVersion(copy) == version);
  assert(fs::remove(lockPath));
  assert(PublishStandalone(other, replace).empty());
  assert(competing.SetValue(F::LongName, "Conflict"));
  assert(!PublishStandalone(competing, replace).empty());
  assert(LoadGdtfDocument(copy).Description().longName == "Revision two");
  tests::gdtf::WriteInvalidGuidArchive(copy);
  auto invalid = BuildStandaloneGdtfEditSession(copy, GdtfWritePolicy::OverwriteOwnedFile);
  const auto badId = FileVersion(copy);
  assert(!PublishStandalone(invalid, {source, badId, save.openedVersion}).empty());
  assert(ReadFileBytes(source) == original);
  tests::gdtf::WriteMalformedXmlArchive(copy);
  auto broken = BuildStandaloneGdtfEditSession(copy, GdtfWritePolicy::OverwriteOwnedFile);
  assert(!broken.Context().editingAllowed);
  const auto malformed = FileVersion(copy);
  assert(!PublishStandalone(broken, {copy, malformed, malformed}).empty());
  assert(FileVersion(copy) == malformed);
  fs::remove(copy);
  fs::remove(copy.string() + ".bak");
}

void VerifyBasicDefinitions(const fs::path &fallback);

int main(int argc, char **argv) {
  wxInitializer initializer;
  assert(initializer.IsOk());

  if (argc == 3 && std::string(argv[1]) == "--basic") {
    VerifyBasicDefinitions(argv[2]);
    return 0;
  }
  VerifyRouting();
  VerifyPassiveAndComplex();
  VerifyInjectedPublicationFailurePreservesOriginal();
  VerifyPhysicalMutationStandardizesLegacySymbols();
  const auto unsafePath = MakeBaseGdtf(false);
  const auto unsafeBefore = ReadFileBytes(unsafePath);
  GdtfDocumentMutationRequest unsafeRequest;
  unsafeRequest.weightSet = true; unsafeRequest.weightKg = 12;
  unsafeRequest.powerSet = true; unsafeRequest.powerW = 380;
  const auto unsafeResult = MutateGdtfDocumentWithResult(unsafePath, unsafeRequest, "Tests");
  assert(!unsafeResult.success && !unsafeResult.atomicReplacementCompleted);
  assert(!unsafeResult.errors.empty());
  assert(ReadFileBytes(unsafePath) == unsafeBefore);
  fs::remove(unsafePath);
  const std::string consumer =
      "<WiringObject Name='Input' ComponentType='Consumer' ConnectorType='PowerCON' VoltageRangeMax='240'/>";
  const auto wired = MakeBaseGdtf(false, consumer + "<Beam Name='Emitter' PowerConsumption='60'/>");
  auto correction = unsafeRequest;
  correction.descriptionSet = true;
  correction.description = "Corrected input";
  correction.powerW = 380.125f;
  assert(MutateGdtfDocumentWithResult(wired, correction, "Perastage Tests").success);
  VerifyStandalone(wired);
  const auto files = ReadArchiveEntries(wired);
  const auto &xml = files.at("description.xml");
  const auto snapshot = gdtf::ReadGdtfDescription(xml);
  assert(snapshot.electricalPower.planningW == 380.125f && snapshot.electricalPower.beamTotalW == 60);
  assert(snapshot.description == correction.description && snapshot.weightKg == 12);
  assert(files.at("resources/sentinel.bin") == "sentinel-resource-bytes");
  assert(xml.find("ConnectorType=\"PowerCON\"") != std::string::npos);
  assert(xml.find("VoltageRangeMax=\"240\"") != std::string::npos);
  using namespace perastage::inspection;
  const auto validation12 = ValidateXmlAgainstSchema(xml, Gdtf12Schema());
  for (const auto &finding : validation12.schema.diagnostics)
    std::cerr << finding.message << '\n';
  assert(validation12.schema.status == ValidationStatus::Valid);
  tinyxml2::XMLDocument verified;
  assert(verified.Parse(xml.c_str()) == tinyxml2::XML_SUCCESS);
  auto *first = verified.RootElement()->FirstChildElement("FixtureType")
      ->FirstChildElement("Revisions")->FirstChildElement("Revision");
  assert(first && !first->NextSiblingElement("Revision"));
  fs::remove(wired);
  const auto ambiguous = MakeBaseGdtf(true, consumer + consumer);
  const auto bytes = ReadFileBytes(ambiguous);
  assert(!MutateGdtfDocumentWithResult(ambiguous, correction, "Tests").success);
  assert(ReadFileBytes(ambiguous) == bytes);
  fs::remove(ambiguous);
  VerifyFiniteFloatSerialization(0.0f);

  VerifyFiniteFloatSerialization(12.345f);
  VerifyFiniteFloatSerialization(678.9f);
  VerifyFiniteFloatSerialization(1234567.0f);
  VerifyFiniteFloatSerialization(0.0001234567f);
  VerifyFiniteFloatSerialization(1234567000000.0f);
  VerifyNonFiniteFloatRejected(std::numeric_limits<float>::quiet_NaN());
  VerifyNonFiniteFloatRejected(std::numeric_limits<float>::infinity());
  VerifyNonFiniteFloatRejected(-std::numeric_limits<float>::infinity());

  const std::string gdtfPath = MakeBaseGdtf();
  GdtfDocumentMutationRequest request;
  request.weightSet = true;
  request.weightKg = 12.345f;
  request.powerSet = true;
  request.powerW = 678.9f;
  request.revisionText =
      "Updated fixture physical properties (Weight/PowerConsumption) from Perastage";
  const GdtfDocumentMutationResult mutation =
      MutateGdtfDocumentWithResult(gdtfPath, request, "Perastage Tests");
  assert(mutation.success);
  assert(mutation.changed);
  assert(mutation.errors.empty());
  assert(mutation.atomicReplacementCompleted);

  const auto entries = ReadArchiveEntries(gdtfPath);
  auto descriptionIt = entries.find("description.xml");
  assert(descriptionIt != entries.end());
  const std::string &descriptionXml = descriptionIt->second;
  auto sentinelIt = entries.find("resources/sentinel.bin");
  assert(sentinelIt != entries.end());
  assert(sentinelIt->second == "sentinel-resource-bytes");

  tinyxml2::XMLDocument doc;
  assert(doc.Parse(descriptionXml.c_str(), descriptionXml.size()) ==
         tinyxml2::XML_SUCCESS);

  tinyxml2::XMLElement *fixtureType = doc.FirstChildElement("GDTF");
  assert(fixtureType != nullptr);
  fixtureType = fixtureType->FirstChildElement("FixtureType");
  assert(fixtureType != nullptr);

  tinyxml2::XMLElement *properties = fixtureType->FirstChildElement("PhysicalDescriptions");
  assert(properties != nullptr);
  properties = properties->FirstChildElement("Properties");
  assert(properties != nullptr);

  tinyxml2::XMLElement *weight = properties->FirstChildElement("Weight");
  tinyxml2::XMLElement *power = properties->FirstChildElement("PowerConsumption");
  assert(weight != nullptr);
  assert(power != nullptr);
  AssertGdtfFloatRoundtrips(weight, 12.345f);
  AssertGdtfFloatRoundtrips(power, 678.9f);

  tinyxml2::XMLElement *revisions = fixtureType->FirstChildElement("Revisions");
  assert(revisions != nullptr);
  tinyxml2::XMLElement *revision = revisions->FirstChildElement("Revision");
  assert(revision != nullptr);
  const char *date = revision->Attribute("Date");
  const char *text = revision->Attribute("Text");
  const char *modifiedBy = revision->Attribute("ModifiedBy");
  const char *userId = revision->Attribute("UserID");
  assert(date != nullptr && std::string(date).size() > 0);
  assert(text != nullptr && std::string(text).size() > 0);
  assert(modifiedBy != nullptr && std::string(modifiedBy) == "Perastage Tests");
  assert(userId != nullptr && std::string(userId).size() > 0);

  std::vector<GdtfObject> objects;
  std::string loadError;
  assert(LoadGdtf(gdtfPath, objects, &loadError));
  assert(loadError.empty());
  assert(!objects.empty());

  VerifyRawArchiveNames(gdtfPath, {"description.xml", "resources/sentinel.bin"});

  const auto validation = GdtfCanonicalizer::ValidateArchive(gdtfPath);
  assert(validation.success);
  const std::string originalId = fixtureType->Attribute("FixtureTypeID");
  GdtfDocumentMutationRequest combined;
  combined.weightSet = combined.descriptionSet = true;
  combined.weightKg = 42;
  combined.description = "Revised fixture";
  auto checkRevision = [&](bool variant, int expectedCount) {
    combined.createFixtureVariant = variant;
    assert(MutateGdtfDocumentWithResult(gdtfPath, combined, "Perastage Tests").success);
    const auto files = ReadArchiveEntries(gdtfPath);
    assert(files.at("resources/sentinel.bin") == "sentinel-resource-bytes");
    tinyxml2::XMLDocument updated;
    assert(updated.Parse(files.at("description.xml").c_str()) == tinyxml2::XML_SUCCESS);
    auto *type = updated.RootElement()->FirstChildElement("FixtureType");
    assert(type && type->Attribute("Description", combined.description.c_str()));
    assert((originalId != type->Attribute("FixtureTypeID")) == variant);
    auto *history = type->FirstChildElement("Revisions");
    int count = 0;
    for (auto *r = history->FirstChildElement("Revision"); r; r = r->NextSiblingElement("Revision"))
      ++count;
    assert(count == expectedCount);
  };
  int oldCount = 0;
  for (auto *r = revision; r; r = r->NextSiblingElement("Revision")) ++oldCount;
  checkRevision(false, oldCount + 1);
  combined.description = "Variant";
  checkRevision(true, oldCount + 2);

  std::error_code ec;
  fs::remove(gdtfPath, ec);
  return 0;
}
