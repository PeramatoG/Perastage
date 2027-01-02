#include "gdtf/editor/basic_definition.h"
#include "gdtf/basic_fallback.h"
#include "gdtfloader.h"
#include "filesystem_path_utils.h"
#include "uuidutils.h"
#include "support/archive_entry_test_utils.h"
#include "support/gdtf_test_fixture_builder.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <tinyxml2.h>

namespace {
namespace fs = std::filesystem;
using namespace gdtf;

std::string Structure(const GdtfDocument &doc) {
  tinyxml2::XMLDocument xml;
  assert(xml.Parse(doc.Archive().descriptionXml.c_str()) == tinyxml2::XML_SUCCESS);
  auto *fixture = xml.RootElement()->FirstChildElement("FixtureType");
  auto *model = fixture->FirstChildElement("Models")->FirstChildElement("Model");
  assert(model && model->DoubleAttribute("Length") > 0);
  for (const auto *key : {"Length", "Width", "Height"}) model->DeleteAttribute(key);
  tinyxml2::XMLPrinter printer(nullptr, true);
  for (auto *child = fixture->FirstChildElement(); child; child = child->NextSiblingElement())
    child->Accept(&printer);
  return printer.CStr();
}

void Save(const DefinitionResult &draft, const fs::path &path) {
  const auto error = PublishStandalone(*draft.session, {path, draft.version, FileVersion(path)});
  if (!error.empty()) std::cerr << error << '\n';
  assert(error.empty());
}

void Clone(const fs::path &path, const fs::path &dest) {
  auto xml = LoadGdtfDocument(path).Archive().descriptionXml;
  const auto start = xml.find("<Wheels");
  assert(start != std::string::npos);
  xml.replace(start, xml.find("/>", start) + 2 - start,
              "<Wheels><Wheel Name='Color'><Slot Name='Blue' MediaFileName='blue'/></Wheel></Wheels>");
  xml.insert(xml.find("<Model ") + 7, "File='body' ");
  std::string error;
  const auto model = tests::gdtf::BuildMinimalValidGlb();
  assert(tests::archive::WriteStoredZipWithRawNames(path, {{"description.xml", xml},
         {"models/gltf/body.glb", model}, {"wheels/blue.png", "media"}}, error));
  const auto version = FileVersion(path);
  const auto source = BuildStandaloneGdtfEditSession(path, GdtfWritePolicy::OverwriteOwnedFile);
  auto copy = DuplicateDefinition(source, version);
  if (!copy.session) std::cerr << copy.error << '\n';
  assert(copy.session && copy.session->RequiresApply());
  assert(!PublishStandalone(*copy.session, {path, copy.version, version}).empty());
  Save(copy, dest);
  assert(FileVersion(path) == version);
  const auto clone = LoadGdtfDocument(dest);
  const auto &s = clone.Description();
  const auto &before = source.Document().Description();
  assert(s.fixtureTypeId != before.fixtureTypeId && IsValidUuid(s.fixtureTypeId));
  assert(s.fixtureTypeId == copy.session->Document().Description().fixtureTypeId);
  assert(s.revisions.size() == before.revisions.size() + 1);
  assert(s.revisions.front().text == before.revisions.front().text);
  assert(s.revisions.back().text.find(before.fixtureTypeId) != std::string::npos);
  assert(s.wheels.size() == 1 && s.dmxModeNames == before.dmxModeNames);
  const auto bytes = ReadGdtfArchiveResource(dest, "models/gltf/body.glb").bytes;
  assert(std::string(bytes.begin(), bytes.end()) == model);
  const auto media = ReadGdtfArchiveResource(dest, "wheels/blue.png").bytes;
  assert(std::string(media.begin(), media.end()) == "media");
}

void CheckLinks(const GdtfDocument &doc, int footprint) {
  tinyxml2::XMLDocument xml;
  assert(xml.Parse(doc.Archive().descriptionXml.c_str()) == tinyxml2::XML_SUCCESS);
  auto *fixture = xml.RootElement()->FirstChildElement("FixtureType");
  auto *model = fixture->FirstChildElement("Models")->FirstChildElement("Model");
  assert(model->DoubleAttribute("Length") == 0.125125);
  assert(model->DoubleAttribute("Height") == 0.25 && model->DoubleAttribute("Width") == 0.1);
  assert(model->Attribute("PrimitiveType", "Cube"));
  auto *root = fixture->FirstChildElement("Geometries")->FirstChildElement("Geometry");
  assert(root->Attribute("Name", "Root") && root->Attribute("Model", model->Attribute("Name")));
  auto *mode = fixture->FirstChildElement("DMXModes")->FirstChildElement("DMXMode");
  if (!footprint) { assert(!mode); return; }
  assert(mode && mode->Attribute("Geometry", "Root") && mode->Attribute("Name", "Default"));
  auto *channel = mode->FirstChildElement("DMXChannels")->FirstChildElement();
  auto *attr = fixture->FirstChildElement("AttributeDefinitions")->FirstChildElement("Attributes")->FirstChildElement();
  const char *names[] = {"Dimmer", "ColorAdd_R", "ColorAdd_G", "ColorAdd_B"};
  for (int i = 0; i < footprint; ++i) {
    assert(attr && attr->Attribute("Name", names[i]));
    assert(channel && channel->IntAttribute("Offset") == i + 1 && channel->Attribute("Geometry", "Root"));
    auto *logical = channel->FirstChildElement("LogicalChannel");
    assert(logical && logical->Attribute("Attribute", names[i]));
    assert(logical->FirstChildElement("ChannelFunction")->Attribute("Attribute", names[i]));
    channel = channel->NextSiblingElement();
    attr = attr->NextSiblingElement();
  }
  assert(!channel && !attr);
}
} // namespace

void VerifyBasicDefinitions(const fs::path &fallbackPath) {
  const auto fallbackDoc = LoadGdtfDocument(fallbackPath);
  const auto error = CheckDefinition(perastage::inspection::InspectGdtf(fallbackPath));
  if (!error.empty()) std::cerr << error << "\n";
  assert(fallbackDoc.Valid() && error.empty());
  BasicRequest request{BasicProfile::Dimmer, "Generic", "Test", "Short", "Long",
                       "Independent", 125.125, 100, 250, std::nullopt};
  const auto folder = fs::temp_directory_path() / GenerateUuid();
  assert(fs::create_directory(folder));
  const auto target = folder / "result.gdtf";
  std::set<std::string> ids{fallbackDoc.Description().fixtureTypeId};
  fs::path canceled;
  for (auto profile : {BasicProfile::Passive, BasicProfile::Dimmer, BasicProfile::DimmerRgb}) {
    request.profile = profile;
    if (profile == BasicProfile::DimmerRgb) request.weightKg = 0;
    auto draft = GenerateBasicDefinition(request);
    if (!draft.session) std::cerr << draft.error << '\n';
    assert(draft.session);
    auto &session = *draft.session;
    const auto &doc = session.Document();
    assert(session.RequiresApply() && !session.IsDirty() && doc.Description().revisions.empty());
    const auto id = doc.Description().fixtureTypeId;
    assert(IsValidUuid(id) && ids.insert(id).second);
    assert(!session.CurrentValues().powerConsumptionW && session.CurrentValues().weightKg == request.weightKg);
    const int footprint = profile == BasicProfile::Passive ? 0 : profile == BasicProfile::Dimmer ? 1 : 4;
    CheckLinks(doc, footprint);
    if (footprint == 1) assert(Structure(fallbackDoc) == Structure(doc));
    if (footprint == 0) {
      const auto passive = folder / "passive.gdtf";
      Save(draft, passive);
      const auto reopened = LoadGdtfDocument(passive);
      assert(HasEmptyModeCollection(reopened) && reopened.Description().fixtureTypeId == id);
      auto discarded = GenerateBasicDefinition(request);
      assert(discarded.session);
      canceled = discarded.session->Document().SourcePath();
      continue;
    }
    assert(!fs::exists(canceled));
    assert(GetGdtfModeChannelCount(PathUtils::PathToUtf8(doc.SourcePath()), "Default") == footprint);
    std::vector<GdtfObject> objects;
    assert(LoadGdtf(PathUtils::PathToUtf8(doc.SourcePath()), objects) && !objects.empty());
    if (footprint == 4) assert(session.SetValue(GdtfFieldId::Weight, "12.375"));
    assert(ValidateStandalone(session, draft.version).empty());
    assert(!PublishStandalone(session, {target, draft.version, FileVersion(target), {folder}}).empty());
    assert(!PublishStandalone(session, {target, draft.version, "stale"}).empty());
    Save(draft, target);
    auto opened = BuildStandaloneGdtfEditSession(target, GdtfWritePolicy::OverwriteOwnedFile);
    const auto &s = opened.Document().Description();
    assert(!opened.RequiresApply() && s.fixtureTypeId == id && s.revisions.size() == 1);
    assert(!s.revisions.front().date.empty() && !s.revisions.front().modifiedBy.empty());
    if (footprint == 4) assert(s.weightKg == 12.375f);
    const auto version = FileVersion(target);
    assert(PublishStandalone(opened, {target, version, version}).empty() && FileVersion(target) == version);
    const auto copy = folder / "copy.gdtf";
    assert(PublishStandalone(opened, {copy, version, FileVersion(copy)}).empty());
    assert(LoadGdtfDocument(copy).Description().fixtureTypeId == id);
    assert(opened.SetValue(GdtfFieldId::LongName, "Revised"));
    assert(PublishStandalone(opened, {target, version, version}).empty());
    assert(LoadGdtfDocument(target).Description().revisions.size() == 2);
    if (footprint == 4) Clone(target, folder / "clone.gdtf");
  }
  request.lengthMm = 0;
  assert(!GenerateBasicDefinition(request).session);
  request.lengthMm = 100;
  request.weightKg = -1;
  assert(!GenerateBasicDefinition(request).session);
  request.weightKg.reset();
  request.name.clear();
  assert(!GenerateBasicDefinition(request).session);
  fs::copy_file(fallbackPath, folder / fallback::legacy);
  assert(fallback::Resolve(folder).filename() == fallback::legacy);
  fs::copy_file(fallbackPath, folder / fallback::primary);
  assert(fallback::Resolve(folder).filename() == fallback::primary);
  fs::remove_all(folder);
}
