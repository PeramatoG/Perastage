/* This file is part of Perastage. */
#include "project_recovery.h"

#include "json.hpp"

#include <algorithm>

namespace nlohmann {
template <class T>
struct adl_serializer<std::optional<T>> {
  static void to_json(json &target, const std::optional<T> &value) {
    if (value)
      target = *value;
    else
      target = nullptr;
  }

  static void from_json(const json &source, std::optional<T> &value) {
    value = source.is_null() ? std::nullopt
                             : std::optional<T>{source.get<T>()};
  }
};
} // namespace nlohmann

// These are recovery schema fields. Runtime leases and caches are acquired on
// reopen. Source XML and its indexes are preserved as provenance.
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Matrix, u, v, w, o)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrMatrixSource, values, projection)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrIdentifierSource, selectionIdAtImport,
                                  unitNumberPresent, customIdPresent,
                                  customIdTypePresent)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FixtureDmxAddress, breakId, value)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FixtureNetworkAssignment, geometry, ipv4,
                                  subnetmask, ipv6, dhcp, hostname)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FixtureDmxAddresses, entries, networks)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GeometryBounds, minMm, maxMm)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Fixture,
    uuid, classing, instanceName, typeName, requestedFixtureName, gdtfSpec,
    projectSymbolDefinitionId, originalMvrGdtfSpec, gdtfMode, focus, function,
    layer, layerUuid, position, positionName, address, dmxAddresses, matrixRaw,
    transform, localTransform, matrixSource, hasLocalTransform, parentGroupUuid,
    visualColorHex, visualColorState, automaticVisualColorHex, mvrFixtureColorHex,
    mvrFixtureColorCie, mvrFixtureColorAtImport, identifierSource, fixtureIdText,
    fixtureId, fixtureIdNumeric, unitNumber, customId, customIdType, dmxInvertPan,
    dmxInvertTilt, powerConsumptionW, powerConsumptionWPresent,
    sourcePowerConsumptionW, planningPowerOverrideW, weightKg,
    physicalPropertiesSource, physicalPropertiesDirty, category, categorySource,
    categorySourceReason)

namespace {
using Json = nlohmann::json;
}
inline void to_json(Json &target, const Truss::GdtfSourceMetadata &source) {
  target = Json{{"manufacturer", source.manufacturer}, {"model", source.model},
                {"description", source.description}, {"crossSectionType", source.crossSectionType},
                {"crossSection", source.crossSection}, {"physical", source.physical}};
}

inline void from_json(const Json &source, Truss::GdtfSourceMetadata &target) {
  source.at("manufacturer").get_to(target.manufacturer);
  source.at("model").get_to(target.model);
  source.at("description").get_to(target.description);
  source.at("crossSectionType").get_to(target.crossSectionType);
  source.at("crossSection").get_to(target.crossSection);
  source.at("physical").get_to(target.physical);
}

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Truss,
    uuid, classing, name, gdtfSpec, gdtfMode, symbolFile, modelFile, function,
    layer, layerUuid, manufacturer, model, lengthMm, widthMm, heightMm,
    localGeometryBounds, dimensionSource, weightKg, gdtfDescription,
    crossSectionType, crossSection, calculatedLoadKg, manualLoadKg,
    hasManualLoadOverride, position, positionName, identifierSource,
    fixtureIdText, fixtureIdNumeric, unitNumber, customId, customIdType,
    transform, localTransform, matrixSource, sourceSymbolMatrix,
    sourceGeometryMatrix, hasLocalTransform, sourceRepresentation,
    sourceSymbolUuid, sourceSymdefUuid, sourceGeometryType, parentGroupUuid,
    perastageTypeKey, perastageAuxGdtfArchivePath, dmxAddresses, boundGdtfMetadata)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GeometryInstance, modelFile, instanceKey,
    sourceSymbolUuid, sourceSymdefUuid, localTransform)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrVideoSource, type, linkedGeometry, value)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrVideoProjection, sources, scaling)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrVideoDevice, sources, projections, function,
    gdtfSpec, gdtfMode, castShadow, fixtureIdNumeric, unitNumber, customId,
    customIdType, addresses)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SceneObject, kind, uuid, classing, name,
    layer, layerUuid, modelFile, geometries, transform, localTransform,
    matrixSource, hasLocalTransform, parentGroupUuid, identifierSource,
    fixtureIdText, fixtureIdNumeric, unitNumber, video)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Support, identifierSource, fixtureIdText,
    fixtureIdNumeric, unitNumber, uuid, classing, name, gdtfSpec, gdtfMode,
    function, chainLength, position, positionName, layer, layerUuid, modelFile,
    geometries, capacityKg, weightKg, loadKg, loadSource, motorName,
    motorManufacturer, motorModel, motorFixtureUuid, useMotorDefaults,
    dummyProfileId, dummyPreset, hoistDataSource, motorNameSource,
    motorManufacturerSource, motorModelSource, capacitySource, weightSource,
    hoistFunctionSource, hoistFunction, transform, localTransform, matrixSource,
    hasLocalTransform, parentGroupUuid, dmxAddresses, customId, customIdType)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GroupObjectChildRef, type, uuid)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GroupObject, uuid, classing, name, layer,
    layerUuid, parentGroupUuid, transform, localTransform, matrixSource, children)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Layer, uuid, name, color, childUUIDs,
                                  transform, matrixSource)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrClass, name)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SymdefGeometry, file, transform, matrixSource)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrSymbolInstance, uuid, symdef, transform,
                                  matrixSource)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SymdefDefinition, name, geometries, symbols,
                                  sourceComplete)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrOpaqueUserDataBlock, provider, version, xml)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrPreservationIssue, node, objectUuid,
    sourceLocation, originalInformation, reason, recommendedAction, kind)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrSourceNode, uuid, kind, parentUuid,
    layerUuid, projectedParentUuid, xml, authoredWorld, displayedWorld,
    localSource, projectedGeometries, projectedModel, modeled, valid,
    geometryAuthority, editedGeometry)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrSourceStructure, version, nodes, nodeIndex,
                                  symbolOwnerIndex)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MvrScene, basePath, opaqueUserDataBlocks,
    preservationIssues, fixtures, trusses, supports, sceneObjects, groupObjects,
    layers, classes, positions, symdefs, provider, providerVersion,
    versionMajor, versionMinor)

namespace project_recovery {
namespace {
constexpr int kSchemaVersion = 1;
constexpr std::string_view kFormat = "PerastageEditableProjectRecovery";
}

std::vector<std::uint8_t> Encode(const Snapshot &snapshot) {
  auto sources = Json::array();
  for (const auto &source : snapshot.scene.sourceStructures) {
    if (source)
      sources.push_back(*source);
    else
      sources.push_back(nullptr);
  }
  return Json::to_cbor(Json{
      {"format", std::string(kFormat)},
      {"version", kSchemaVersion},
      {"intendedPath", snapshot.intendedPath},
      {"revision", snapshot.revision},
      {"saveFailure", snapshot.saveFailure},
      {"scene", snapshot.scene},
      {"sourceStructures", std::move(sources)},
      {"assetBindings", snapshot.assetBindings},
      {"assetFindings", snapshot.assetFindings}});
}

bool Decode(const std::vector<std::uint8_t> &bytes, Snapshot &snapshot,
            std::string &error) {
  try {
    const auto document = Json::from_cbor(bytes);
    const auto &format = document.at("format").get_ref<const std::string &>();
    const auto &version = document.at("version");
    if (format != kFormat || !version.is_number_integer() ||
        version.get<int>() != kSchemaVersion) {
      error = "Unsupported project recovery format or version.";
      return false;
    }
    Snapshot parsed;
    document.at("intendedPath").get_to(parsed.intendedPath);
    document.at("revision").get_to(parsed.revision);
    document.at("saveFailure").get_to(parsed.saveFailure);
    document.at("scene").get_to(parsed.scene);
    document.at("assetBindings").get_to(parsed.assetBindings);
    document.at("assetFindings").get_to(parsed.assetFindings);
    const auto &sources = document.at("sourceStructures");
    if (!sources.is_array())
      return false;
    for (const auto &source : sources) {
      if (source.is_null()) {
        parsed.scene.sourceStructures.push_back(nullptr);
        continue;
      }
      auto retained = source.get<MvrSourceStructure>();
      const auto indexIsBounded = [&](const auto &index) {
        return std::ranges::all_of(index, [&](const auto &entry) {
          return entry.second < retained.nodes.size();
        });
      };
      if (!indexIsBounded(retained.nodeIndex) ||
          !indexIsBounded(retained.symbolOwnerIndex)) {
        error = "Recovery source index refers to a missing node.";
        return false;
      }
      parsed.scene.sourceStructures.push_back(
          std::make_shared<const MvrSourceStructure>(std::move(retained)));
    }
    snapshot = std::move(parsed);
    return true;
  } catch (const std::exception &exception) {
    error = exception.what();
    return false;
  }
}
} // namespace project_recovery
