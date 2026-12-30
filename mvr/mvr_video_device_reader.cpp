// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mvr_video_device_reader.h"

#include "archive_entry_path.h"
#include "mvr_import_types.h"
#include "mvr_binding_content.h"
#include "mvr_model_resource_closure.h"
#include "filesystem_path_utils.h"
#include "mvr_fixture_addresses.h"
#include "mvr_identifier_preservation.h"
#include "mvr_source_structure_internal.h"

#include <algorithm>
#include <string_view>
#include <unordered_set>
#include <tinyxml2.h>

namespace mvr {
namespace {
using Element = tinyxml2::XMLElement;

bool SafeDeclaredPath(const std::string &path) {
  return !path.empty() && path.find('\\') == std::string::npos &&
         !perastage::archive::IsUnsafeNormalizedEntryPath(path);
}

bool ExistingArchiveResource(const MvrScene &scene, const std::string &reference) {
  if (reference.empty()) return false;
  std::error_code error;
  return std::filesystem::is_regular_file(PathUtils::ResolveSceneResourcePath(
      reference, PathUtils::PathFromUtf8(scene.basePath)), error);
}

bool ReadSources(const Element &parent, std::vector<MvrVideoSource> &sources,
                 const MvrScene &scene,
                 const std::function<std::string(const std::string &)> &remap) {
  for (auto *element = parent.FirstChildElement("Source"); element;
       element = element->NextSiblingElement("Source")) {
    const std::string_view type = element->Attribute("type");
    constexpr MvrVideoSourceType types[] = {MvrVideoSourceType::Ndi,
        MvrVideoSourceType::File, MvrVideoSourceType::Citp, MvrVideoSourceType::CaptureDevice};
    const auto match = std::ranges::find_if(types, [type](auto option) {
      return type == MvrVideoSourceName(option);
    });
    if (match == std::end(types)) return false;
    std::string value = element->GetText() ? element->GetText() : "";
    if (*match == MvrVideoSourceType::File) {
      if (!SafeDeclaredPath(value)) return false;
      value = remap(value);
      if (!ExistingArchiveResource(scene, value)) return false;
    }
    sources.push_back({*match, element->Attribute("linkedGeometry"), std::move(value)});
  }
  return true;
}

bool Blank(const Element &field) {
  if (field.FirstAttribute()) return false;
  for (auto *part = field.FirstChild(); part; part = part->NextSibling())
    if (!part->ToComment() && (!part->ToText() || HasBindingContent(part->Value())))
      return false;
  return true;
}

bool ValidField(const Element &field, const char *type) {
  return source_structure::ValidateType(source_structure::Xml(field), field.Name(), type);
}

// Keep the working DOM consistent with the typed fields for the subsequent
// preservation scan. Retain rejected XML separately for recovery archives.
void RecoverScreen(Element &node, const std::string &uuid, MvrImportResult &result,
                   const std::function<std::string(const std::string &)> &remap) {
  auto &scene = result.scene;
  const auto preserve = [&](Element &field, const std::string &reason) {
    const std::string location = std::string("VideoScreen/") + field.Name();
    scene.preservationIssues.push_back({field.Name(), uuid, location,
        source_structure::Xml(field), reason, "Correct the field in the source MVR."});
    result.diagnostics.push_back({"invalid_video_screen_field", uuid + " " + location + ": " + reason});
  };
  const auto reject = [&](Element &field, const std::string &reason) {
    preserve(field, reason);
    field.Parent()->DeleteChild(&field);
  };
  const auto available = [&](const std::string &file) {
    return SafeDeclaredPath(file) && ExistingArchiveResource(scene, remap(file));
  };
  const bool conforming = ValidField(node, "VideoScreen");
  if (!conforming) {
    constexpr std::string_view fields[] = {
        "Matrix", "Classing", "Geometries", "Sources", "Function", "GDTFSpec",
        "GDTFMode", "CastShadow", "Addresses", "FixtureID", "FixtureIDNumeric",
        "UnitNumber", "CustomIdType", "CustomId"};
    std::unordered_set<std::string_view> seen;
    for (auto *field = node.FirstChildElement(); field;) {
      auto *next = field->NextSiblingElement();
      if (std::ranges::find(fields, field->Name()) == std::end(fields))
        reject(*field, "Invalid or unsupported screen field.");
      else if (!seen.insert(field->Name()).second)
        reject(*field, "Duplicate screen field.");
      field = next;
    }
  }
  auto *geometry = node.FirstChildElement("Geometries");
  for (auto *part = geometry->FirstChildElement(); part;) {
    auto *next = part->NextSiblingElement();
    const std::string_view kind = part->Name();
    if ((kind != "Geometry3D" && kind != "Symbol") ||
        (!conforming && !ValidField(*part, part->Name()))) {
      reject(*part, "Invalid geometry reference.");
    } else if (kind == "Geometry3D") {
      const std::string file = part->Attribute("fileName");
      if (!available(file)) {
        reject(*part, "Unsafe or unavailable model: " + file);
      } else {
        const auto root = PathUtils::PathFromUtf8(scene.basePath);
        const auto model = PathUtils::ResolveSceneResourcePath(remap(file), root);
        const auto closure = DiscoverModelResourceClosure(model, root);
        if (!closure.error.empty())
          result.diagnostics.push_back({"video_model_dependency", uuid + " " + file + ": " + closure.error});
      }
    }
    part = next;
  }
  if (auto *sources = node.FirstChildElement("Sources")) {
    if (sources->FirstAttribute() || HasBindingContent(sources->GetText()))
      preserve(*sources, "Unexpected attributes or text in Sources.");
    for (auto *source = sources->FirstChildElement(); source;) {
      auto *next = source->NextSiblingElement();
      if (std::string_view(source->Name()) != "Source" || (!conforming && !ValidField(*source, "Source")))
        reject(*source, "Invalid source type, linkedGeometry or content.");
      else if (source->Attribute("type", "File") &&
               !available(source->GetText() ? source->GetText() : ""))
        reject(*source, "Unsafe or unavailable source file.");
      source = next;
    }
    if (!sources->FirstChildElement()) node.DeleteChild(sources);
  }
  for (auto name : {"GDTFSpec", "GDTFMode", "FixtureIDNumeric", "UnitNumber",
                    "CustomIdType", "CustomId", "CastShadow"})
    if (auto *field = node.FirstChildElement(name); field && Blank(*field))
      node.DeleteChild(field);

  for (auto name : {"FixtureIDNumeric", "UnitNumber", "CustomIdType", "CustomId"}) {
    if (auto *field = node.FirstChildElement(name)) {
      const auto number = mvr_identifiers::ReadOptionalInteger(node, name);
      const bool nonnegative = std::string_view(name) == "FixtureIDNumeric" ||
                               std::string_view(name) == "UnitNumber";
      if (!conforming && !ValidField(*field, nonnegative ? "positiveinteger" : "xs:integer")) {
        reject(*field, "Invalid programming identifier.");
      } else if (!number) {
        // Keep the XML for ScanSource, after occurrence UUIDs are resolved.
        result.diagnostics.push_back({"video_identifier_range", uuid + " VideoScreen/" +
            name + ": " + mvr_identifiers::kLexicalIntegerReason});
      }
    }
  }
  if (!conforming) {
    for (auto [name, type] : {std::pair{"Function", "xs:string"}, {"CastShadow", "xs:boolean"},
                              {"FixtureID", "xs:string"}, {"Addresses", "Addresses"},
                              {"Classing", "guidtype"}, {"GDTFSpec", "FileName"},
                              {"GDTFMode", "xs:string"}})
      if (auto *field = node.FirstChildElement(name); field && !ValidField(*field, type))
        reject(*field, "Invalid field content.");
  }
  auto *spec = node.FirstChildElement("GDTFSpec");
  auto *mode = node.FirstChildElement("GDTFMode");
  if (!spec || !mode || !spec->GetText() || !available(spec->GetText())) {
    if (spec) reject(*spec, "Unsafe, unavailable or incomplete GDTF binding.");
    if (mode) reject(*mode, "No usable GDTFSpec for this mode.");
  }
  // Match creation::Screen for an unassigned device. Preserve the optional
  // numeric field's absence on authored 1.6 screens with a textual ID.
  if (!node.FirstChildElement("FixtureID"))
    node.InsertNewChildElement("FixtureID");
  if (Blank(*node.FirstChildElement("FixtureID")) && !node.FirstChildElement("FixtureIDNumeric"))
    node.InsertNewChildElement("FixtureIDNumeric")->SetText(0);
}
} // namespace

std::optional<MvrVideoDevice> ReadEditableVideoDevice(Element &node,
    const std::string &uuid, MvrImportResult &importResult,
    const std::function<std::string(const std::string &)> &remap) {
  const std::string kind = node.Name();
  // Keep nested ownership and valid, unmodeled relationships on the
  // source-only path. Malformed optional data is isolated by RecoverScreen.
  if (node.Attribute("multipatch") || node.FirstChildElement("ChildList")) return {};
  for (auto name : {"Connections", "Alignments", "CustomCommands", "Overwrites", "FixtureTypeId"}) {
    auto *field = node.FirstChildElement(name);
    if (!field) continue;
    if (kind != "VideoScreen") return {};
    if (Blank(*field))
      node.DeleteChild(field);
    else if (ValidField(*field, std::string_view(name) == "FixtureTypeId" ? "positiveinteger" : name))
      return {};
  }
  auto &scene = importResult.scene;
  const auto *geometries = node.FirstChildElement("Geometries");
  if (!geometries) return {};
  // Without geometry to recover, keep the original source-only fallback
  // for unavailable media instead of creating an empty editable object.
  const bool recover = kind == "VideoScreen" &&
      (geometries->FirstChildElement("Geometry3D") || geometries->FirstChildElement("Symbol"));
  if (recover) {
    RecoverScreen(node, uuid, importResult, remap);
  } else {
    if (!source_structure::ValidateType(source_structure::Xml(node), kind, kind)) return {};
    for (auto *geometry = geometries->FirstChildElement("Geometry3D"); geometry;
         geometry = geometry->NextSiblingElement("Geometry3D")) {
      const std::string file = geometry->Attribute("fileName");
      if (!SafeDeclaredPath(file) || !ExistingArchiveResource(scene, remap(file))) return {};
    }
  }

  MvrVideoDevice result;
  if (auto *sources = node.FirstChildElement("Sources"))
    if (!ReadSources(*sources, result.sources.emplace(), scene, remap)) return {};
  if (auto *projections = node.FirstChildElement("Projections"))
    for (auto *entry = projections->FirstChildElement("Projection"); entry;
         entry = entry->NextSiblingElement("Projection")) {
      auto &projection = result.projections.emplace_back();
      if (!ReadSources(*entry, projection.sources, scene, remap)) return {};
      for (auto *scale = entry->FirstChildElement("ScaleHandeling"); scale;
           scale = scale->NextSiblingElement("ScaleHandeling")) {
        const auto *value = scale->Attribute("Enum");
        if (!value) projection.scaling.emplace_back();
        else if (std::string_view(value) == "ScaleKeepRatio")
          projection.scaling.emplace_back(MvrProjectionScale::KeepRatio);
        else if (std::string_view(value) == "ScaleIgnoreRatio")
          projection.scaling.emplace_back(MvrProjectionScale::IgnoreRatio);
        else if (std::string_view(value) == "KeepSizeCenter")
          projection.scaling.emplace_back(MvrProjectionScale::KeepSizeCenter);
        else return {};
      }
    }
  for (auto [name, field] : {std::pair{"Function", &result.function},
                            std::pair{"GDTFSpec", &result.gdtfSpec},
                            std::pair{"GDTFMode", &result.gdtfMode}}) {
    if (auto *element = node.FirstChildElement(name)) {
      *field = element->GetText() ? element->GetText() : "";
      if (field == &result.gdtfSpec && !(*field)->empty()) {
        if (!SafeDeclaredPath(**field)) return {};
        **field = remap(**field);
        if (!ExistingArchiveResource(scene, **field)) return {};
      }
    }
  }
  if (auto *shadow = node.FirstChildElement("CastShadow")) {
    bool value = false;
    if (shadow->QueryBoolText(&value) == tinyxml2::XML_SUCCESS) {
      result.castShadow = value;
    } else if (kind == "VideoScreen") {
      // The XSD boolean type collapses surrounding XML whitespace.
      const std::string_view text = shadow->GetText() ? shadow->GetText() : "";
      const auto start = text.find_first_not_of(" \t\r\n");
      if (start != text.npos)
        result.castShadow = text[start] == 't' || text[start] == '1';
    } else return {};
  }
  for (auto [name, field] : {std::pair{"FixtureIDNumeric", &result.fixtureIdNumeric},
      std::pair{"UnitNumber", &result.unitNumber}, std::pair{"CustomId", &result.customId},
      std::pair{"CustomIdType", &result.customIdType}}) {
    if (node.FirstChildElement(name)) {
      *field = mvr_identifiers::ReadOptionalInteger(node, name);
      if (!*field && !recover) return {};
    }
  }
  Truss addresses;
  addresses.uuid = uuid;
  ReadTrussAddresses(node, addresses, scene);
  result.addresses = std::move(addresses.dmxAddresses);
  return result;
}
} // namespace mvr
