/* This file is part of Perastage. */
#include "recovery_profile.h"
#include "uuidutils.h"
#include "json.hpp"
#include <tinyxml2.h>

namespace mvr::recovery {
namespace {
constexpr char prefix[] = "Provisional profile, unknown DMX footprint. Source ";
std::string Metadata(const Definition &d) {
  return prefix + nlohmann::json::array({d.reference, d.mode, d.type}).dump();
}
}
std::string Definition::Identity() const {
  return DeriveDeterministicUuid(Metadata(*this));
}

std::string Definition::DescriptionXml() const {
  // A virtual mode with no channels makes no claim about patch occupancy.
  tinyxml2::XMLDocument doc;
  doc.Parse(R"(<GDTF DataVersion="1.2">
<FixtureType ShortName="Provisional" LongName="Unresolved fixture" Manufacturer="Unknown" Thumbnail="" RefFT="">
<AttributeDefinitions><ActivationGroups/><FeatureGroups/><Attributes/></AttributeDefinitions>
<Models><Model Name="Placeholder" Length="0.2" Width="0.2" Height="0.2" PrimitiveType="Cube"/></Models>
<Geometries><Geometry Name="Body" Model="Placeholder" Position="{1,0,0,0}{0,1,0,0}{0,0,1,0}{0,0,0,1}"/></Geometries>
<DMXModes><DMXMode Name="Provisional" Geometry="Body" Description="Unknown footprint"><DMXChannels/><Relations/><FTMacros/></DMXMode></DMXModes>
</FixtureType></GDTF>)");
  auto *fixture = doc.RootElement()->FirstChildElement();
  fixture->SetAttribute("FixtureTypeID", Identity().c_str());
  fixture->SetAttribute("Name", ("Provisional " + Identity()).c_str());
  fixture->SetAttribute("Description", Metadata(*this).c_str());
  tinyxml2::XMLPrinter printer;
  doc.Print(&printer);
  return printer.CStr();
}

std::optional<Definition> Recognize(const std::string &xml) {
  if (xml.find(prefix) == std::string::npos) return {};
  tinyxml2::XMLDocument doc;
  if (doc.Parse(xml.c_str()) != tinyxml2::XML_SUCCESS || !doc.RootElement()) return {};
  auto *type = doc.RootElement()->FirstChildElement("FixtureType");
  if (!type || !type->Attribute("Description")) return {};
  const std::string description = type->Attribute("Description");
  if (!description.starts_with(prefix)) return {};
  const auto data = nlohmann::json::parse(description.substr(sizeof(prefix)-1), nullptr, false);
  if (!data.is_array() || data.size() != 3 || !data[0].is_string() ||
      !data[1].is_string() || !data[2].is_string()) return {};
  Definition result{data[0], data[1], data[2]};
  if (!type->Attribute("FixtureTypeID", result.Identity().c_str())) return {};
  return result;
}
} // namespace mvr::recovery
