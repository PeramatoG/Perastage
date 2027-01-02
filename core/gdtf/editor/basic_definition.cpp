#include "basic_definition.h"
#include "basic_dimmer.h"
#include "gdtf_canonicalizer.h"
#include "gdtf_mutation_audit.h"
#include "uuidutils.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace gdtf {
namespace {
using namespace perastage::inspection;
using Element = tinyxml2::XMLElement;

DefinitionResult Failure(std::string error) {
  DefinitionResult result;
  result.error = std::move(error);
  return result;
}

bool Positive(double mm) { return std::isfinite(mm) && mm > 0 && mm / 1000 > 0; }

std::string Metres(double mm) {
  char buffer[64];
  const auto number = std::to_chars(buffer, buffer + sizeof(buffer), mm / 1000.0, std::chars_format::general);
  return {buffer, number.ptr};
}

// GDTF 1.2 Annex A, additive RGB components. Inherit geometry, DMXFrom
// and logical structure from the shared single-channel definition.
void AddRgb(Element &fixture) {
  auto *definitions = fixture.FirstChildElement("AttributeDefinitions");
  definitions->FirstChildElement("ActivationGroups")->InsertNewChildElement("ActivationGroup")
      ->SetAttribute("Name", "ColorRGB");
  auto *group = definitions->FirstChildElement("FeatureGroups")->InsertNewChildElement("FeatureGroup");
  group->SetAttribute("Name", "Color");
  group->SetAttribute("Pretty", "Color");
  group->InsertNewChildElement("Feature")->SetAttribute("Name", "RGB");
  auto *attrs = definitions->FirstChildElement("Attributes");
  auto *channels = fixture.FirstChildElement("DMXModes")->FirstChildElement("DMXMode")
                       ->FirstChildElement("DMXChannels");
  int offset = 2;
  for (const char *component : {"R", "G", "B"}) {
    const std::string name = std::string("ColorAdd_") + component;
    auto *attribute = attrs->InsertNewChildElement("Attribute");
    attribute->SetAttribute("Name", name.c_str());
    attribute->SetAttribute("Pretty", component);
    attribute->SetAttribute("ActivationGroup", "ColorRGB");
    attribute->SetAttribute("Feature", "Color.RGB");
    attribute->SetAttribute("PhysicalUnit", "ColorComponent");
    auto *channel = channels->FirstChildElement("DMXChannel")->DeepClone(fixture.GetDocument())->ToElement();
    channel->SetAttribute("Offset", offset++);
    auto *logical = channel->FirstChildElement("LogicalChannel");
    logical->SetAttribute("Attribute", name.c_str());
    auto *function = logical->FirstChildElement("ChannelFunction");
    function->SetAttribute("Attribute", name.c_str());
    function->SetAttribute("Name", name.c_str());
    channels->InsertEndChild(channel);
  }
}

DefinitionResult OpenDraft(std::shared_ptr<NewDefinition> draft, const std::string &id,
                           const GdtfCanonicalizer::Result &written) {
  if (!written.success)
    return Failure(written.errors.empty() ? "Could not write draft." : written.errors.front());
  const auto path = draft->workspace.Path() / "definition.gdtf";
  DefinitionResult result;
  result.inspection = InspectGdtf(path);
  if (auto error = CheckDefinition(result.inspection); !error.empty()) return Failure(error);
  if (result.inspection.document->Description().fixtureTypeId != id)
    return Failure("Draft FixtureTypeID could not be verified.");
  result.version = FileVersion(path);
  if (result.version.empty() || result.version == "absent") return Failure("Draft unavailable.");
  auto context = MakeStandaloneContext(std::move(*result.inspection.document),
                                       GdtfWritePolicy::SaveAsNewStandaloneFile);
  if (!context.editingAllowed) return Failure("Unsupported GDTF version.");
  context.creation = std::move(draft);
  result.session.emplace(std::move(context));
  return result;
}
} // namespace

DefinitionResult GenerateBasicDefinition(const BasicRequest &r) {
  if (r.name.find_first_not_of(" \t\r\n") == std::string::npos ||
      r.manufacturer.find_first_not_of(" \t\r\n") == std::string::npos)
    return Failure("Name and manufacturer are required.");
  for (const auto *value : {&r.name, &r.shortName, &r.longName, &r.manufacturer, &r.description})
    if (value->find('\0') != std::string::npos) return Failure("Invalid metadata.");
  if (!Positive(r.lengthMm) || !Positive(r.widthMm) || !Positive(r.heightMm))
    return Failure("Dimensions must be finite and positive.");
  tinyxml2::XMLDocument xml;
  if (xml.Parse(basicDimmerXml) != tinyxml2::XML_SUCCESS) return Failure("Invalid dimmer template.");
  auto *fixture = xml.RootElement()->FirstChildElement("FixtureType");
  const auto id = GenerateUuid();
  fixture->SetAttribute("FixtureTypeID", id.c_str());
  fixture->SetAttribute("Manufacturer", r.manufacturer.c_str());
  fixture->SetAttribute("Name", r.name.c_str());
  fixture->SetAttribute("ShortName", r.shortName.c_str());
  fixture->SetAttribute("LongName", r.longName.c_str());
  fixture->SetAttribute("Description", r.description.c_str());
  auto *model = fixture->FirstChildElement("Models")->FirstChildElement("Model");
  model->SetAttribute("Length", Metres(r.lengthMm).c_str());
  model->SetAttribute("Width", Metres(r.widthMm).c_str());
  model->SetAttribute("Height", Metres(r.heightMm).c_str());
  if (r.weightKg && !GdtfMutationAudit::ApplyPhysicalProperties(fixture, xml, r.weightKg, std::nullopt))
    return Failure("Weight must be finite and non-negative.");
  auto draft = std::make_shared<NewDefinition>();
  if (!draft->workspace.IsValid()) return Failure("Could not allocate draft workspace.");
  switch (r.profile) {
  case BasicProfile::Passive:
    fixture->FirstChildElement("DMXModes")->DeleteChildren();
    fixture->FirstChildElement("AttributeDefinitions")->FirstChildElement("Attributes")->DeleteChildren();
    fixture->FirstChildElement("AttributeDefinitions")->FirstChildElement("FeatureGroups")->DeleteChildren();
    draft->revision = "Created passive device";
    break;
  case BasicProfile::Dimmer: draft->revision = "Created generic 1ch dimmer"; break;
  case BasicProfile::DimmerRgb:
    AddRgb(*fixture);
    draft->revision = "Created generic dimmer + RGB";
    break;
  default: return Failure("Unsupported basic profile.");
  }
  const auto path = draft->workspace.Path() / "definition.gdtf";
  return OpenDraft(draft, id, GdtfCanonicalizer::WriteNewDefinition(xml, path));
}

DefinitionResult DuplicateDefinition(const GdtfEditSession &source, const std::string &version) {
  const auto &context = source.Context();
  const auto &original = source.Document().Description();
  if (context.kind != GdtfEditorContextKind::StandaloneFile || source.RequiresApply() ||
      !source.Document().Valid() || !IsValidUuid(original.fixtureTypeId) ||
      version.empty() || FileVersion(context.sourcePath) != version)
    return Failure("Reopen the saved source before duplicating.");
  auto draft = std::make_shared<NewDefinition>();
  if (!draft->workspace.IsValid()) return Failure("Could not allocate draft workspace.");
  draft->original = context.sourcePath;
  draft->revision = "Created from " + original.fixtureTypeName + " (" + original.fixtureTypeId + ")";
  const auto id = GenerateUuid();
  const auto written = GdtfCanonicalizer::RewriteArchiveDescription(
      draft->original, draft->workspace.Path() / "definition.gdtf", [&](auto &xml) {
        auto *root = xml.FirstChildElement("GDTF");
        auto *fixture = root ? root->FirstChildElement("FixtureType") : nullptr;
        if (!fixture) return false;
        fixture->SetAttribute("FixtureTypeID", id.c_str());
        return true;
      });
  if (FileVersion(context.sourcePath) != version) return Failure("Source changed during duplication.");
  return OpenDraft(draft, id, written);
}
} // namespace gdtf
