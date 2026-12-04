/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "layer_identity.h"
#include "mvr_merge_applier.h"
#include "mvr_standard_field_projection.h"
#include "mvr_source_structure_service.h"
#include "fixture_network_reference.h"
#include "filesystem_path_utils.h"

#include "mvr_merge_resource_rewriter.h"
#include "runtime_storage.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace mvr {
namespace {

// Trims leading and trailing ASCII whitespace from a value.
std::string TrimAscii(std::string value) {
  auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
  while (!value.empty() && isSpace(static_cast<unsigned char>(value.front())))
    value.erase(value.begin());
  while (!value.empty() && isSpace(static_cast<unsigned char>(value.back())))
    value.pop_back();
  return value;
}

// Converts a string to lowercase ASCII for stable comparisons.
std::string ToLowerAscii(std::string value) {
  std::transform(
      value.begin(), value.end(), value.begin(),
      [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return value;
}

// Ensures imported resources have a target base path before merge rewriting.
void EnsureMergeResourceBasePath(MvrScene &target, const MvrScene &imported) {
  if (!target.basePath.empty() || imported.basePath.empty())
    return;

  runtime_storage::TemporaryWorkspace workspace("mvr-merge");
  if (!workspace.IsValid())
    return;
  target.basePath = workspace.Path().string();
  target.runtimeResourceLeases.push_back(workspace.TransferToSceneLease());
}

// Normalizes fixture type names for merge decision lookup.
std::string NormalizeFixtureTypeName(const std::string &typeName) {
  return ToLowerAscii(TrimAscii(typeName));
}

// Adds imported lookup-table entries with prepared UUID remaps.
template <typename T>
void MergeLookupTable(std::unordered_map<std::string, T> &target,
                      const std::unordered_map<std::string, T> &imported,
                      const MvrMergeAnalysis &analysis) {
  for (const auto &[uuid, value] : imported) {
    if (ShouldSkipImportedUuid(uuid, analysis))
      continue;
    target[RemapImportedUuidReference(uuid, analysis)] = value;
  }
}

// Adds imported objects after updating each object UUID.
template <typename T>
std::size_t MergeObjectTable(std::unordered_map<std::string, T> &target,
                             const std::unordered_map<std::string, T> &imported,
                             const MvrMergeAnalysis &analysis) {
  std::size_t added = 0;
  for (const auto &[uuid, object] : imported) {
    if (ShouldSkipImportedUuid(uuid, analysis))
      continue;
    const std::string resolvedUuid = RemapImportedUuidReference(uuid, analysis);
    T merged = object;
    merged.uuid = resolvedUuid;
    target[resolvedUuid] = std::move(merged);
    ++added;
  }
  return added;
}

// Applies the prepared Layer UUID remap to object ownership.
template <typename T>
void RemapObjectLayerUuids(std::unordered_map<std::string, T> &objects,
                           const MvrMergeAnalysis &analysis) {
  for (auto &[uuid, object] : objects) {
    object.classing = RemapImportedUuidReference(object.classing, analysis);
    const auto layerIt = analysis.layerUuidMap.find(object.layerUuid);
    if (layerIt != analysis.layerUuidMap.end())
      object.layerUuid = layerIt->second;
  }
}

// Adds imported layers after applying layer-specific UUID rules.
std::size_t
MergeLayerTable(std::unordered_map<std::string, Layer> &target,
                const std::unordered_map<std::string, Layer> &imported,
                const MvrMergeAnalysis &analysis) {
  std::size_t added = 0;
  for (const auto &[uuid, layer] : imported) {
    if (analysis.skippedIncomingLayerUuids.contains(uuid))
      continue;
    const auto uuidIt = analysis.layerUuidMap.find(uuid);
    const std::string resolvedUuid = uuidIt == analysis.layerUuidMap.end()
                                         ? uuid
                                         : uuidIt->second;
    Layer merged = layer;
    merged.uuid = resolvedUuid;

    target[resolvedUuid] = std::move(merged);
    ++added;
  }
  return added;
}

// Applies selected fixture type conflict decisions to imported fixtures.
void ApplyFixtureTypeDecisions(MvrScene &scene,
                               const MvrMergeAnalysis &analysis) {
  for (auto &[uuid, fixture] : scene.fixtures) {
    const std::string normalized = NormalizeFixtureTypeName(fixture.typeName);
    const auto decisionIt = analysis.fixtureTypeDecisions.find(normalized);
    if (decisionIt == analysis.fixtureTypeDecisions.end())
      continue;
    if (decisionIt->second ==
        MvrMergeFixtureTypeDecision::UseCurrentDefinition) {
      const auto currentIt = analysis.currentFixtureTypes.find(normalized);
      if (currentIt == analysis.currentFixtureTypes.end())
        continue;
      fixture.typeName = currentIt->second.typeName;
      fixture.gdtfSpec = currentIt->second.gdtfSpec;
      fixture.gdtfMode = currentIt->second.gdtfMode;
    } else if (decisionIt->second ==
               MvrMergeFixtureTypeDecision::RenameIncomingType) {
      const auto renameIt =
          analysis.incomingFixtureTypeRenames.find(normalized);
      if (renameIt != analysis.incomingFixtureTypeRenames.end())
        fixture.typeName = renameIt->second;
    }
  }
}

// Updates imported scene references after building the UUID remap table.
void RemapImportedReferences(MvrScene &scene,
                             const MvrMergeAnalysis &analysis) {
  for (auto &[uuid, fixture] : scene.fixtures) {
    fixture.position = RemapImportedUuidReference(fixture.position, analysis);
    fixture.focus = RemapImportedUuidReference(fixture.focus, analysis);
    fixture.parentGroupUuid =
        RemapImportedUuidReference(fixture.parentGroupUuid, analysis);
  }

  for (auto &[uuid, truss] : scene.trusses) {
    truss.position = RemapImportedUuidReference(truss.position, analysis);
    truss.sourceSymbolUuid = RemapImportedUuidReference(truss.sourceSymbolUuid, analysis);
    truss.sourceSymdefUuid =
        RemapImportedUuidReference(truss.sourceSymdefUuid, analysis);
    truss.parentGroupUuid =
        RemapImportedUuidReference(truss.parentGroupUuid, analysis);
  }

  for (auto &[uuid, support] : scene.supports) {
    support.position = RemapImportedUuidReference(support.position, analysis);
    support.motorFixtureUuid =
        RemapImportedUuidReference(support.motorFixtureUuid, analysis);
    support.parentGroupUuid =
        RemapImportedUuidReference(support.parentGroupUuid, analysis);
    for (auto &geometry : support.geometries) {
      geometry.sourceSymdefUuid =
          RemapImportedUuidReference(geometry.sourceSymdefUuid, analysis);
      geometry.sourceSymbolUuid =
          RemapImportedUuidReference(geometry.sourceSymbolUuid, analysis);
    }
  }

  for (auto &[uuid, object] : scene.sceneObjects) {
    object.parentGroupUuid =
        RemapImportedUuidReference(object.parentGroupUuid, analysis);
    for (auto &geometry : object.geometries) {
      geometry.sourceSymdefUuid =
          RemapImportedUuidReference(geometry.sourceSymdefUuid, analysis);
      geometry.sourceSymbolUuid =
          RemapImportedUuidReference(geometry.sourceSymbolUuid, analysis);
    }
  }

  for (auto &[uuid, group] : scene.groupObjects) {
    group.parentGroupUuid =
        RemapImportedUuidReference(group.parentGroupUuid, analysis);
    for (auto &child : group.children)
      child.uuid = RemapImportedUuidReference(child.uuid, analysis);
  }

  RemapObjectLayerUuids(scene.fixtures, analysis);
  RemapObjectLayerUuids(scene.trusses, analysis);
  RemapObjectLayerUuids(scene.supports, analysis);
  RemapObjectLayerUuids(scene.sceneObjects, analysis);
  RemapObjectLayerUuids(scene.groupObjects, analysis);

  for (auto &[uuid, layer] : scene.layers) {
    for (auto &childUuid : layer.childUUIDs)
      childUuid = RemapImportedUuidReference(childUuid, analysis);
  }
}

} // namespace

// Applies an analyzed imported scene merge into the target scene.
static MvrSceneMergeResult ApplyMerge(MvrScene &target, const MvrScene &imported,
                                      const MvrMergeAnalysis &analysis,
                                      bool publishResources) {
  MvrSceneMergeResult result;
  result.uuidCollisionsResolved = analysis.uuidCollisionsResolved;
  result.nonObjectLookupConflictsResolved =
      analysis.nonObjectLookupConflictsResolved;
  if (HasBlockingFixtureTypeConflicts(analysis)) {
    result.fixtureTypeConflictsBlocked = analysis.fixtureTypeConflicts.size();
    return result;
  }
  for (const auto &[uuid, fixture] : imported.fixtures) {
    const auto type = NormalizeFixtureTypeName(fixture.typeName);
    const auto decision = analysis.fixtureTypeDecisions.find(type);
    const auto current = analysis.currentFixtureTypes.find(type);
    if (decision == analysis.fixtureTypeDecisions.end() || current == analysis.currentFixtureTypes.end() ||
        decision->second != MvrMergeFixtureTypeDecision::UseCurrentDefinition) continue;
    const auto check = fixture_network::InspectReferences(fixture,
        PathUtils::PathFromUtf8(current->second.resolvedGdtfSpec));
    if (!check) result.networkConflicts.push_back({
        MvrExportDiagnosticCode::StandardDataPreservationBlocked,
        MvrExportDiagnosticSeverity::Error, MvrExportDiagnosticImpact::ExportFailed,
        true, "Fixture", {}, uuid, "Fixture/Addresses/Network", check.detail});
  }
  if (!result.networkConflicts.empty()) {
    result.fixtureTypeConflictsBlocked = result.networkConflicts.size();
    return result;
  }
  result.fixtureUuidRemap = analysis.fixtureUuidRemap;

  if (publishResources)
    EnsureMergeResourceBasePath(target, imported);
  layerdomain::MigrateLayerMembership(target);
  MvrScene importedCopy = imported;
  layerdomain::MigrateLayerMembership(importedCopy);
  if (publishResources)
    RewriteImportedSceneResourceReferences(target, importedCopy);


  ApplyFixtureTypeDecisions(importedCopy, analysis);
  RemapImportedReferences(importedCopy, analysis);
  ReconcileStandardSourceFields(importedCopy, [&](const std::string &uuid) {
    return RemapImportedUuidReference(uuid, analysis);
  }, {});
  ReconcileSourceStructure(importedCopy,
                           [&](const std::string &uuid) {
                             return RemapImportedUuidReference(uuid, analysis);
                           },
                           {});
  for (const auto &incoming : importedCopy.sourceStructures)
    if (incoming) {
      auto retained = std::make_shared<MvrSourceStructure>(*incoming);
      std::erase_if(retained->nodes, [&](const auto &node) {
        return FindSourceNode(target, node.uuid) != nullptr ||
               (node.modeled &&
                analysis.skippedIncomingUuids.contains(node.uuid));
      });
      IndexSourceStructure(*retained);
      if (!retained->nodes.empty())
        target.sourceStructures.push_back(std::move(retained));
    }
  for (auto &[id, definition] : importedCopy.symdefs)
    for (auto &symbol : definition.symbols) {
      symbol.uuid = RemapImportedUuidReference(symbol.uuid, analysis);
      symbol.symdef = RemapImportedUuidReference(symbol.symdef, analysis);
    }
  for (const auto &issue : importedCopy.preservationIssues)
    if (std::find(target.preservationIssues.begin(), target.preservationIssues.end(),
                  issue) == target.preservationIssues.end())
      target.preservationIssues.push_back(issue);

  for (const MvrOpaqueUserDataBlock &block : importedCopy.opaqueUserDataBlocks) {
    if (std::find(target.opaqueUserDataBlocks.begin(),
                  target.opaqueUserDataBlocks.end(), block) ==
        target.opaqueUserDataBlocks.end())
      target.opaqueUserDataBlocks.push_back(block);
  }

  // Equivalent absent/empty names share identity; retain the target spelling.
  for (const auto &[uuid, definition] : importedCopy.classes)
    target.classes.try_emplace(RemapImportedUuidReference(uuid, analysis), definition);
  MergeLookupTable(target.positions, importedCopy.positions, analysis);
  // A shared definition keeps its original resource ownership and spelling.
  for (const auto &[uuid, definition] : importedCopy.symdefs)
    target.symdefs.try_emplace(RemapImportedUuidReference(uuid, analysis), definition);

  result.fixturesAdded =
      MergeObjectTable(target.fixtures, importedCopy.fixtures, analysis);
  result.trussesAdded =
      MergeObjectTable(target.trusses, importedCopy.trusses, analysis);
  result.supportsAdded =
      MergeObjectTable(target.supports, importedCopy.supports, analysis);
  result.sceneObjectsAdded = MergeObjectTable(
      target.sceneObjects, importedCopy.sceneObjects, analysis);
  result.groupObjectsAdded = MergeObjectTable(
      target.groupObjects, importedCopy.groupObjects, analysis);
  result.layersAdded =
      MergeLayerTable(target.layers, importedCopy.layers, analysis);

  if (target.provider.empty())
    target.provider = imported.provider;
  if (target.providerVersion.empty())
    target.providerVersion = imported.providerVersion;
  layerdomain::MigrateLayerMembership(target);
  return result;
}

MvrSceneMergeResult ProjectImportedSceneMerge(MvrScene &target, const MvrScene &imported,
                                              const MvrMergeAnalysis &analysis) {
  return ApplyMerge(target, imported, analysis, false);
}

MvrSceneMergeResult ApplyImportedSceneMerge(MvrScene &target, const MvrScene &imported,
                                            const MvrMergeAnalysis &analysis) {
  return ApplyMerge(target, imported, analysis, true);
}

} // namespace mvr
