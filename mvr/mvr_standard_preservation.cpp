#include "mvr_identifier_preservation.h"
#include "mvr_binding_content.h"
#include "mvr_standard_preservation.h"
#include "mvr_standard_field_projection.h"
#include "mvr_source_structure_service.h"
#include "mvr_fixture_addresses.h"
#include "mvr_truss_address_preservation.h"
#include "fixture_patch_service.h"
#include "fixture_network_reference.h"
#include "mvr_class_preservation.h"
#include "mvr_symdef_preservation.h"

#include "filesystem_path_utils.h"
#include "mvr_matrix_precision.h"
#include "primitive_model_resources.h"
#include "uuidutils.h"

#include <tinyxml2.h>

#include <filesystem>
#include <algorithm>
#include <cctype>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace mvr {
namespace {
using Names = std::unordered_set<std::string>;

// Only known discarded structures are rejected; absence is never an error.
const std::unordered_map<std::string, Names> unsupportedChildren = {
    {"AUXData", {"MappingDefinition"}},
    {"Fixture", {"CastShadow", "ChildPosition", "Protocols",
                 "Alignments", "CustomCommands", "Overwrites", "Connections",
                 "Mappings", "Gobo"}},
    {"SceneObject", {"GDTFSpec", "GDTFMode", "CastShadow",
                     "Addresses", "Alignments", "CustomCommands", "Overwrites",
                     "Connections", "CustomId", "CustomIdType"}},
    {"Truss", {"CastShadow", "Alignments",
               "CustomCommands", "Overwrites", "Connections", "ChildPosition"}},
    {"Support", {"CastShadow", "Alignments",
                 "CustomCommands", "Overwrites", "Connections"}}};

// Character references and CDATA can encode insignificant XML whitespace.
bool IsEmptyAssignment(const tinyxml2::XMLElement &element) {
  if (element.FirstAttribute()) return false;
  for (auto *node = element.FirstChild(); node; node = node->NextSibling()) {
    if (node->ToComment()) continue;
    const auto *text = node->ToText();
    if (!text || std::string_view(text->Value()).find_first_not_of(" \t\r\n") !=
                     std::string_view::npos)
      return false;
  }
  return true;
}

void Record(MvrScene &scene, tinyxml2::XMLElement &element,
            const std::string &owner, const std::string &location,
            const std::string &reason) {
  tinyxml2::XMLPrinter printer(nullptr, true);
  element.Accept(&printer);
  scene.preservationIssues.push_back(
      {element.Name(), owner, location, printer.CStr(), reason,
       "Keep the original MVR; use an application that preserves this structure."});
}

void Scan(tinyxml2::XMLElement &element, MvrScene &scene,
          std::string owner, const std::string &location,
          const std::string &geometricOwner = {}) {
  const std::string name = element.Name();
  mvr_identifiers::ScanSource(element, scene, location);
  if (const char *uuid = element.Attribute("uuid")) owner = uuid;
  if (name == "Fixture" || name == "Support" || name == "Truss") ScanFixtureAddresses(element, scene);
  if (name == "Truss" && element.FirstChildElement("GDTFSpec") &&
      HasBindingContent(element.FirstChildElement("GDTFSpec")->GetText()) &&
      (!element.FirstChildElement("GDTFMode") ||
       !HasBindingContent(element.FirstChildElement("GDTFMode")->GetText())))
    Record(scene, element, owner, location + "/GDTFMode", "MVR 1.6 Table 28 requires an authored mode with GDTFSpec.");
  if (name == "Layer") {
    const auto source = ReadMatrixSource(element, scene);
    if (source && !CanonicalLayerMatrixIsElevation(source->projection, source))
      Record(scene, *element.FirstChildElement("Matrix"), owner, location + "/Matrix",
             "MVR 1.6 Layer Matrix permits vertical elevation only.");
  }
  if (name == "FixtureTypeId") {
    Record(scene, element, owner, location,
           "Legacy FixtureTypeId has no preserved canonical equivalent.");
    return;
  }
  if (name == "VideoScreen" || name == "Projector") {
    Record(scene, element, owner, location, "This scene node has no durable representation.");
  }
  if (element.Attribute("multipatch")) {
    Record(scene, element, owner, location + "/@multipatch",
           "Multipatch ownership is not retained.");
  }
  // Root UserData already has a dedicated validated preservation service.
  if (name == "UserData") {
    if (location != "/GeneralSceneDescription/UserData")
      for (auto *data = element.FirstChildElement("Data"); data;
           data = data->NextSiblingElement("Data"))
      {
        std::string provider = data->Attribute("provider") ? data->Attribute("provider") : "";
        std::transform(provider.begin(), provider.end(), provider.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (provider != "perastage")
          Record(scene, *data, owner, location,
                 "Foreign object-level UserData has no preservation path.");
      }
    return;
  }
  if (name == "FocusPoint" && !element.FirstChildElement("Geometries"))
    Record(scene, element, owner, location, "FocusPoint requires a Geometries container.");
  std::string geometryOwner = geometricOwner;
  if (name == "FocusPoint" || name == "SceneObject" || name == "Support")
    geometryOwner = name;
  if (name == "Symbol" && !geometryOwner.empty()) {
    Record(scene, element, owner, location,
           "Geometry expansion would discard Symbol identity and Symdef relationships.");
    return;
  }
  if (name == "Addresses" && (!element.Parent()->ToElement() ||
      (std::string_view(element.Parent()->ToElement()->Name()) != "Fixture" &&
       std::string_view(element.Parent()->ToElement()->Name()) != "Support" &&
       std::string_view(element.Parent()->ToElement()->Name()) != "Truss" &&
       std::string_view(element.Parent()->ToElement()->Name()) != "VideoScreen" &&
       std::string_view(element.Parent()->ToElement()->Name()) != "Projector"))) {
    auto *address = element.FirstChildElement("Address");
    if (element.FirstChildElement("Network") ||
        (address && (address->NextSiblingElement("Address") ||
                     address->IntAttribute("break", 0) != 0)))
      Record(scene, element, owner, location,
             "Network assignments and multiple or nonzero DMX breaks are not retained.");
  }
  for (auto *child = element.FirstChildElement(); child;
       child = child->NextSiblingElement()) {
    const std::string childName = child->Name();
    const std::string childLocation = location + "/" + childName;
    const auto rule = unsupportedChildren.find(name);
    if (rule != unsupportedChildren.end() && rule->second.contains(childName)) {
      if ((childName == "GDTFSpec" || childName == "GDTFMode") &&
          name != "Fixture") {
        const auto *spec = element.FirstChildElement("GDTFSpec");
        const auto *mode = element.FirstChildElement("GDTFMode");
        if ((!spec || IsEmptyAssignment(*spec)) &&
            (!mode || IsEmptyAssignment(*mode)))
          continue;
      }
      static const Names emptyContainers = {"Alignments", "Protocols", "CustomCommands",
          "Overwrites", "Connections", "Mappings", "Addresses"};
      if (emptyContainers.contains(childName) && IsEmptyAssignment(*child) &&
          !(name == "SceneObject" && childName == "Addresses"))
        continue;
      Record(scene, *child, owner, childLocation,
             "The current serializer omits or changes this standard field.");
      continue;
    }
    if (childName == "ChildList" && child->FirstChildElement() &&
        name != "Layer" && name != "GroupObject" && name != "Symdef") {
      Record(scene, *child, owner, childLocation,
             "Children of parametric objects would be reparented.");
    }
    if (name == "Symdef" && childName == "ChildList" && child->FirstChildElement("Symbol"))
      Record(scene, *child, owner, childLocation,
             "Nested Symdef references are not retained.");
    Scan(*child, scene, owner, childLocation, geometryOwner);
  }
}

MvrExportDiagnostic Block(const std::string &type, const std::string &uuid,
                          const std::string &location, const std::string &reason) {
  return {MvrExportDiagnosticCode::StandardDataPreservationBlocked,
          MvrExportDiagnosticSeverity::Error, MvrExportDiagnosticImpact::ExportFailed,
          true, type, {}, uuid, location,
          "MVR preservation blocked at " + location + " (uuid=" + uuid + "): " +
              reason + " Keep the original MVR; no lossy override is available."};
}
} // namespace

void RecordStandardPreservationRisks(tinyxml2::XMLElement &root, MvrScene &scene) {
  ReadMvrClasses(root, scene);
  Scan(root, scene, {}, "/GeneralSceneDescription");
}

std::vector<MvrExportDiagnostic> CheckStandardPreservation(const MvrScene &scene) {
  auto result = CheckMvrClasses(scene);
  const auto structure = CheckSourceStructure(scene);
  result.insert(result.end(), structure.begin(), structure.end());
  const auto symbols = CheckMvrSymdefs(scene);
  result.insert(result.end(), symbols.begin(), symbols.end());
  if (scene.versionMajor != 1 || scene.versionMinor > 6)
    result.push_back(Block("GeneralSceneDescription", {}, "/@verMajor,verMinor",
                           "Unsupported MVR version cannot be downgraded safely."));
  for (const auto &issue : scene.preservationIssues) {
    if (CanProjectStandardSourceField(issue) ||
        CanRestoreSourceIssue(scene, issue))
      continue;
    auto diagnostic = Block(issue.node, issue.objectUuid, issue.sourceLocation,
                            issue.reason + " " + issue.recommendedAction);
    if (issue.kind == MvrPreservationIssueKind::ResourceFailure) {
      diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
      diagnostic.resourceName = issue.originalInformation;
    }
    result.push_back(std::move(diagnostic));
  }
  for (const auto &[uuid, layer] : scene.layers)
    if (!CanonicalLayerMatrixIsElevation(layer.transform, layer.matrixSource))
      result.push_back(Block("Layer", uuid, "Layer/Matrix",
                             "MVR 1.6 Layer Matrix permits finite vertical elevation only."));
  std::unordered_set<std::string> focusUuids;
  for (const auto &[uuid, object] : scene.sceneObjects) {
    if (object.kind != SceneObjectKind::FocusPoint) continue;
    if (const auto canonical = CanonicalizeUuid(uuid); !canonical.empty())
      focusUuids.insert(canonical);
    auto checkGeometry = [&](const std::string &file, bool requiresSymbol) {
      auto path = PathUtils::ResolveSceneResourcePath(file, PathUtils::PathFromUtf8(scene.basePath));
      std::error_code error;
      // Internal primitives are materialized as GLB resources by the exporter.
      std::string primitive;
      const bool generated = file.starts_with("primitive:") &&
          ResolvePrimitiveTokenFromModelRef(file, primitive);
      const bool available = generated || std::filesystem::is_regular_file(path, error);
      if ((requiresSymbol && !SourceOwnsGeometry(scene, uuid)) || !available) {
        auto diagnostic = Block("FocusPoint", uuid, "Geometries",
                                "Focus geometry cannot be preserved: " + file);
        if (!available) {
          diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
          diagnostic.resourceName = file;
        }
        result.push_back(std::move(diagnostic));
      }
    };
    for (const auto &geometry : object.geometries)
      checkGeometry(geometry.modelFile, !geometry.sourceSymdefUuid.empty());
    if (object.geometries.empty() && !object.modelFile.empty())
      checkGeometry(object.modelFile, false);
  }
  std::unordered_map<std::string, std::optional<fixture_network::WireNames>> networkEvidence;
  for (const auto &[uuid, fixture] : scene.fixtures) {
    if (const auto patch = perastage::patch::ResolveFixturePatch(fixture); !patch)
      result.push_back(Block("Fixture", uuid, "Fixture/Addresses", patch.detail));
    // An imported definition is authored information, even without Network.
    // A dummy profile cannot repair missing source bytes without data loss.
    if (!fixture.originalMvrGdtfSpec.empty()) {
      const auto &spec = fixture.gdtfSpec.empty() ? fixture.originalMvrGdtfSpec : fixture.gdtfSpec;
      auto path = PathUtils::ResolveSceneResourcePath(spec, PathUtils::PathFromUtf8(scene.basePath));
      std::error_code error;
      if (!std::filesystem::is_regular_file(path, error)) {
        auto diagnostic = Block("Fixture", uuid, "Fixture/GDTFSpec",
            "The authored GDTF resource is unavailable; no fallback is substituted.");
        diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
        diagnostic.resourceName = spec;
        result.push_back(std::move(diagnostic));
      }
    }
    if (fixture.dmxAddresses && !fixture.dmxAddresses->networks.empty()) {
      const auto &networkSpec = fixture.gdtfSpec.empty() ? fixture.originalMvrGdtfSpec : fixture.gdtfSpec;
      auto gdtfPath = PathUtils::ResolveSceneResourcePath(networkSpec, PathUtils::PathFromUtf8(scene.basePath));
      auto [evidence, inserted] = networkEvidence.try_emplace(PathUtils::PathToUtf8(gdtfPath));
      if (inserted) evidence->second = fixture_network::ReadWireNames(gdtfPath);
      const auto network = fixture_network::CheckReferences(fixture, evidence->second);
      if (!network) {
        auto diagnostic = Block("Fixture", uuid, "Fixture/Addresses/Network", network.detail);
        if (network.conflict == fixture_network::Conflict::UnavailableGdtf) {
          diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
          diagnostic.resourceName = networkSpec;
        }
        result.push_back(std::move(diagnostic));
      }
    }
    if (!fixture.focus.empty() &&
        !focusUuids.contains(CanonicalizeUuid(fixture.focus)))
      result.push_back(Block("Fixture", uuid, "Focus",
                             "Unresolved FocusPoint reference: " + fixture.focus));
  }
  for (const auto &[uuid, support] : scene.supports) {
    if (const auto addresses = perastage::patch::InspectFixtureAddresses(support); !addresses)
      result.push_back(Block("Support", uuid, "Support/Addresses", addresses.detail));
    auto path = PathUtils::ResolveSceneResourcePath(support.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath));
    if (!support.gdtfSpec.empty()) {
      if (support.gdtfMode.empty()) {
        result.push_back(Block("Support", uuid, "Support/GDTFMode",
            "A linked GDTF requires an explicit mode; no replacement is guessed."));
        continue;
      }
      std::error_code error;
      if (!std::filesystem::is_regular_file(path, error)) {
        auto diagnostic = Block("Support", uuid, "Support/GDTFSpec",
            "The authored GDTF resource is unavailable; no fallback is substituted.");
        diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
        diagnostic.resourceName = support.gdtfSpec;
        result.push_back(std::move(diagnostic));
        continue;
      }
    } else if (!support.gdtfMode.empty()) {
      result.push_back(Block("Support", uuid, "Support/GDTFSpec",
          "The authored GDTF mode has no linked definition and cannot be omitted."));
      continue;
    }
    if (!support.dmxAddresses || support.dmxAddresses->networks.empty()) continue;
    if (const auto binding = fixture_network::CheckBindingReference(support, support.gdtfSpec); !binding) {
      result.push_back(Block("Support", uuid, "Support/GDTFSpec", binding.detail));
      continue;
    }
    auto [evidence, inserted] = networkEvidence.try_emplace(PathUtils::PathToUtf8(path));
    if (inserted) evidence->second = fixture_network::ReadWireNames(path);
    const auto network = fixture_network::CheckReferences(support, evidence->second);
    if (!network) {
      auto diagnostic = Block("Support", uuid, "Support/Addresses/Network", network.detail);
      if (network.conflict == fixture_network::Conflict::UnavailableGdtf) {
        diagnostic.code = MvrExportDiagnosticCode::ResourceMissing;
        diagnostic.resourceName = support.gdtfSpec;
      }
      result.push_back(std::move(diagnostic));
    }
  }
  const auto trussAddresses = CheckTrussAddressBindings(scene);
  result.insert(result.end(), trussAddresses.begin(), trussAddresses.end());
  return result;
}
} // namespace mvr
