#include "layer_identity.h"
#include "layer_service.h"
#include "dimensions/DimensionDocument.h"

#include "configmanager.h"
#include "utf8_utils.h"
#include "organization/allocate_scene_uuid.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <vector>
#include <unordered_map>

namespace layerdomain {
namespace {

// Reports a layer-domain action in a concise structured form.
void LogLayerAction(const char *action, const LayerResult &result) {
  std::cerr << "layer action=" << action << " status=" << static_cast<int>(result.status)
            << " uuid=" << result.layerUuid << " name="
            << EscapeTextForDiagnostics(result.layerName) << " message="
            << result.message << '\n';
}

// Returns true when the color is a canonical #RRGGBB value.
bool IsCanonicalColor(const std::string &color) {
  if (color.empty())
    return true;
  if (color.size() != 7 || color[0] != '#')
    return false;
  return std::all_of(color.begin() + 1, color.end(), [](unsigned char c) {
    return std::isxdigit(c) != 0 && !std::islower(c);
  });
}

// Trims ASCII and common Unicode whitespace without changing interior text.
std::string TrimLayerName(const std::string &name) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  size_t first = 0;
  size_t last = name.size();
  while (first < last && isSpace(static_cast<unsigned char>(name[first])))
    ++first;
  while (last > first && isSpace(static_cast<unsigned char>(name[last - 1])))
    --last;
  return name.substr(first, last - first);
}

// Validates and normalizes a layer name for editable scene storage.
LayerResult NormalizeLayerName(const std::string &name, std::string &out) {
  if (!IsValidUtf8(name))
    return {LayerStatus::InvalidUtf8, "Layer name is not valid UTF-8"};
  out = TrimLayerName(name);
  if (out.empty())
    return {LayerStatus::ValidationFailure, "Layer name is empty"};
  if (out == DEFAULT_LAYER_NAME)
    return {LayerStatus::ValidationFailure, "Default layer is reserved"};
  if (out.size() > kMaxLayerNameBytes)
    return {LayerStatus::ValidationFailure, "Layer name is too long"};
  for (unsigned char c : out) {
    if (c < 0x20 || c == 0x7F)
      return {LayerStatus::ValidationFailure,
              "Layer name contains a control character"};
  }
  return {};
}

// Returns the presentation label for an existing UUID.
std::optional<std::string> FindLayerLabel(const MvrScene &scene,
                                         const std::string &uuid) {
  const auto it = scene.layers.find(uuid);
  if (it == scene.layers.end())
    return std::nullopt;
  return PresentationName(scene, uuid);
}

// Delete assigned objects and clean references once for the whole batch.
void DeleteLayerContents(ConfigManager &config, const std::unordered_set<std::string> &layers) {
  MvrScene &scene = config.GetScene();
  std::map<MvrNodeType, std::unordered_set<std::string>> removed;
  const auto eraseLayer = [&](auto &objects, MvrNodeType type) {
    auto &ids = removed[type];
    std::erase_if(objects, [&](const auto &entry) {
      if (!layers.contains(entry.second.layerUuid))
        return false;
      ids.insert(entry.first);
      return true;
    });
  };
  eraseLayer(scene.fixtures, MvrNodeType::Fixture);
  eraseLayer(scene.trusses, MvrNodeType::Truss);
  eraseLayer(scene.supports, MvrNodeType::Support);
  eraseLayer(scene.sceneObjects, MvrNodeType::SceneObject);
  eraseLayer(scene.groupObjects, MvrNodeType::GroupObject);

  for (auto &[id, layer] : scene.layers)
    std::erase_if(layer.childUUIDs, [&](const auto &child) {
      return std::ranges::any_of(removed, [&](const auto &bucket) { return bucket.second.contains(child); });
    });
  const auto rootSurvivors = [&](auto &objects) {
    for (auto &[id, object] : objects) {
      if (removed.at(MvrNodeType::GroupObject).contains(object.parentGroupUuid)) {
        object.parentGroupUuid.clear();
        scene_parent_transform::SynchronizeRootLocal(scene, object);
      }
    }
  };
  rootSurvivors(scene.fixtures);
  rootSurvivors(scene.trusses);
  rootSurvivors(scene.supports);
  rootSurvivors(scene.sceneObjects);
  rootSurvivors(scene.groupObjects);
  for (auto &[id, group] : scene.groupObjects)
    std::erase_if(group.children, [&](const auto &child) {
      const auto ids = removed.find(child.type);
      return ids != removed.end() && ids->second.contains(child.uuid);
    });
  for (auto &[id, support] : scene.supports)
    if (removed.at(MvrNodeType::Fixture).contains(support.motorFixtureUuid))
      support.motorFixtureUuid.clear();
  for (auto &[id, fixture] : scene.fixtures)
    if (removed.at(MvrNodeType::SceneObject).contains(fixture.focus))
      fixture.focus.clear();

  const auto keep = [&](auto selected, MvrNodeType type) {
    std::erase_if(selected, [&](const auto &id) { return removed.at(type).contains(id); });
    return selected;
  };
  config.SetSceneSelection({
      .fixtures = keep(config.GetSelectedFixtures(), MvrNodeType::Fixture),
      .trusses = keep(config.GetSelectedTrusses(), MvrNodeType::Truss),
      .supports = keep(config.GetSelectedSupports(), MvrNodeType::Support),
      .sceneObjects = keep(config.GetSelectedSceneObjects(), MvrNodeType::SceneObject),
      .groupObjects = keep(config.GetSelectedGroupObjects(), MvrNodeType::GroupObject)});
}

} // namespace

// Returns every canonical layer, including names inferred from all object types.
std::vector<LayerEntry> EnumerateLayers(const MvrScene &scene) {
  MvrScene snapshot = scene;
  MigrateLayerMembership(snapshot);
  EnsureDefaultLayer(snapshot);
  std::vector<LayerEntry> out;
  for (const auto &[uuid, layer] : snapshot.layers)
    out.push_back({uuid, PresentationName(snapshot, uuid), layer.color});
  const auto defaultUuid = DefaultLayerUuid();
  std::sort(out.begin(), out.end(), [&](const auto &a, const auto &b) {
    if ((a.uuid == defaultUuid) != (b.uuid == defaultUuid))
      return a.uuid == defaultUuid;
    return std::tie(a.name, a.uuid) < std::tie(b.name, b.uuid);
  });
  return out;
}

// Creates a validated layer through the undoable domain pipeline.
LayerResult CreateLayer(ConfigManager &config, const std::string &name) {
  std::string normalized;
  LayerResult result = NormalizeLayerName(name, normalized);
  if (result.status != LayerStatus::Success) { LogLayerAction("create", result); return result; }
  MvrScene &scene = config.GetScene();
  for (const auto &[uuid, layer] : scene.layers) {
    (void)uuid;
    if (layer.name == normalized)
      return {LayerStatus::DuplicateName, "Layer name already exists"};
  }
  const auto uuid = perastage::organization::AllocateSceneUuid(scene);
  if (uuid.empty())
    return {LayerStatus::InvalidUuid, "Could not generate a unique layer UUID"};
  config.PushUndoState("add layer");
  scene.layers.emplace(uuid, Layer{uuid, normalized, {}, {}});
  config.SetCurrentLayer(uuid);
  result = {LayerStatus::Success, {}, uuid, normalized, {}};
  result.changes.layerStructureChanged = true;
  result.changes.currentLayerChanged = true;
  LogLayerAction("create", result);
  return result;
}

// Renames presentation metadata; persistent object ownership never changes.
LayerResult RenameLayer(ConfigManager &config, const std::string &uuid,
                        const std::string &newName) {
  MvrScene &scene = config.GetScene();
  const auto oldName = scene.layers.contains(uuid)
      ? std::optional<std::string>(scene.layers.at(uuid).name) : std::nullopt;
  if (!oldName)
    return {LayerStatus::NotFound, "Layer UUID was not found", uuid};
  if (uuid == DefaultLayerUuid())
    return {LayerStatus::ValidationFailure, "Default layer cannot be renamed", uuid};
  std::string normalized;
  LayerResult result = NormalizeLayerName(newName, normalized);
  if (result.status != LayerStatus::Success)
    return result;
  if (normalized == *oldName)
    return {LayerStatus::NoChange, {}, uuid, normalized};
  for (const auto &[otherUuid, layer] : scene.layers) {
    if (otherUuid != uuid && layer.name == normalized)
      return {LayerStatus::DuplicateName, "Layer name already exists", uuid,
              normalized};
  }
  MvrScene candidate = scene;
  MigrateLayerMembership(candidate);
  candidate.layers[uuid].name = normalized;
  RefreshLayerLabels(candidate);
  result = ValidateSceneLayers(candidate);
  if (result.status != LayerStatus::Success)
    return result;
  config.PushUndoState("rename layer");
  scene = std::move(candidate);
  result = {LayerStatus::Success, {}, uuid, normalized, {}};
  result.changes.layerStructureChanged = true;
  result.changes.sceneContentChanged = true;
  LogLayerAction("rename", result);
  return result;
}

// Deletes one existing layer by UUID together with its assigned objects.
LayerResult DeleteLayer(ConfigManager &config, const std::string &uuid) {
  return DeleteLayers(config, {uuid});
}

LayerResult DeleteLayers(ConfigManager &config, const std::vector<std::string> &uuids) {
  MvrScene &scene = config.GetScene();
  if (uuids.empty()) return {LayerStatus::NoChange};
  const std::unordered_set<std::string> layers(uuids.begin(), uuids.end());
  for (const auto &id : uuids) {
    if (id == DefaultLayerUuid())
      return {LayerStatus::ValidationFailure, "Default layer cannot be deleted", id};
    if (!scene.layers.contains(id))
      return {LayerStatus::NotFound, "Layer UUID was not found", id};
  }
  for (const auto &source : scene.sourceStructures)
    if (source)
      for (const auto &node : source->nodes)
        if (!node.modeled && node.valid && layers.contains(node.layerUuid))
          return {LayerStatus::ValidationFailure, "Layer contains retained source objects", node.layerUuid};
  const auto removed = [&](const auto &object) {
    return layers.contains(ResolveLayerReference(scene, object.layerUuid.empty() ? object.layer : object.layerUuid));
  };
  for (const auto &[id, fixture] : scene.fixtures)
    if (!fixture.focus.empty() && !removed(fixture)) {
      const auto point = scene.sceneObjects.find(fixture.focus);
      if (point != scene.sceneObjects.end() && removed(point->second) &&
          point->second.kind == SceneObjectKind::FocusPoint)
        return {LayerStatus::ValidationFailure, "Layer contains focus points linked from another layer", point->second.layerUuid};
    }
  LayerResult result{LayerStatus::Success, {}, uuids.front(), PresentationName(scene, uuids.front()), {}};
  config.PushUndoState("delete layer");
  MigrateLayerMembership(scene);
  const bool deletingActive = layers.contains(config.GetCurrentLayer());
  DeleteLayerContents(config, layers);
  auto hidden = config.GetHiddenLayers();
  for (const auto &id : layers) {
    scene.layers.erase(id);
    hidden.erase(id);
  }
  RefreshLayerLabels(scene);
  config.SetHiddenLayers(hidden);
  if (deletingActive)
    config.SetCurrentLayer(DefaultLayerUuid());
  auto annotations = dimensions::Read(config.GetValue(dimensions::kProjectKey));
  const auto deleted = std::erase_if(annotations.records, [&](const auto &d) {
    return layers.contains(d.layerUuid);
  });
  result.changes.layerStructureChanged = true;
  result.changes.sceneContentChanged = true;
  result.changes.selectionChanged = true;
  if (deleted) {
    config.SetValue(dimensions::kProjectKey, dimensions::Write(annotations));
    config.NotifyChange(ConfigManager::Change::Dimensions);
  }
  config.NotifyChange(ConfigManager::Change::Scene);
  LogLayerAction("delete", result);
  return result;
}

// Changes an existing layer color by UUID without implicit layer creation.
LayerResult SetLayerColor(ConfigManager &config, const std::string &uuid,
                          const std::string &color) {
  if (!IsCanonicalColor(color))
    return {LayerStatus::InvalidColor, "Layer color must be #RRGGBB", uuid};
  MvrScene &scene = config.GetScene();
  const auto it = scene.layers.find(uuid);
  if (it == scene.layers.end())
    return {LayerStatus::NotFound, "Layer UUID was not found", uuid};
  if (it->second.color == color)
    return {LayerStatus::NoChange, {}, uuid, it->second.name};
  config.PushUndoState("change layer color");
  it->second.color = color;
  LayerResult result{LayerStatus::Success, {}, uuid, it->second.name, {}};
  result.changes.layerAppearanceChanged = true;
  LogLayerAction("color", result);
  return result;
}

// Changes layer visibility by UUID in the UUID-backed workspace state.
LayerResult SetLayerVisibility(ConfigManager &config, const std::string &uuid,
                               bool visible) {
  const auto name = FindLayerLabel(config.GetScene(), uuid);
  if (!name)
    return {LayerStatus::NotFound, "Layer UUID was not found", uuid};
  auto hidden = config.GetHiddenLayers();
  const bool wasVisible = hidden.count(uuid) == 0;
  if (wasVisible == visible)
    return {LayerStatus::NoChange, {}, uuid, *name};
  config.PushUndoState("change layer visibility");
  if (visible)
    hidden.erase(uuid);
  else
    hidden.insert(uuid);
  config.SetHiddenLayers(hidden);
  LayerResult result{LayerStatus::Success, {}, uuid, *name, {}};
  result.changes.layerVisibilityChanged = true;
  return result;
}

// Sets the current layer by UUID.
LayerResult SetCurrentLayer(ConfigManager &config, const std::string &uuid) {
  auto name = FindLayerLabel(config.GetScene(), uuid);
  if (!name && uuid == DefaultLayerUuid()) name = DEFAULT_LAYER_NAME;
  if (!name)
    return {LayerStatus::NotFound, "Layer UUID was not found", uuid};
  if (config.GetCurrentLayer() == uuid)
    return {LayerStatus::NoChange, {}, uuid, *name};
  config.SetCurrentLayer(uuid);
  LayerResult result{LayerStatus::Success, {}, uuid, *name, {}};
  result.changes.currentLayerChanged = true;
  return result;
}

// Repairs known legacy Windows-1252 layer-name corruption without merging valid layers.
LayerResult ReconcileLegacyLayers(MvrScene &scene) {
  struct RepairCandidate {
    std::string uuid;
    std::string originalName;
    std::string repairedName;
  };

  std::set<std::string> reservedNames;
  std::vector<RepairCandidate> repairs;
  for (const auto &[uuid, layer] : scene.layers) {
    if (IsValidUtf8(layer.name)) {
      reservedNames.insert(TrimLayerName(layer.name));
      continue;
    }
    const auto repairedName = RepairWindows1252AsUtf8(layer.name);
    if (!repairedName)
      return {LayerStatus::InvalidUtf8, "Layer name cannot be repaired", uuid};
    repairs.push_back({uuid, layer.name, TrimLayerName(*repairedName)});
  }

  if (repairs.empty())
    return {LayerStatus::NoChange, "No legacy repairs needed"};

  MigrateLayerMembership(scene);
  bool repaired = false;
  int recoveredSuffix = 2;
  for (const auto &repair : repairs) {
    auto layerIt = scene.layers.find(repair.uuid);
    if (layerIt == scene.layers.end())
      continue;

    std::string finalName = repair.repairedName;
    if (finalName.empty())
      return {LayerStatus::ValidationFailure, "Layer name is empty", repair.uuid};
    if (reservedNames.count(finalName) > 0) {
      do {
        finalName = repair.repairedName + " (Recovered " +
                    std::to_string(recoveredSuffix++) + ")";
      } while (reservedNames.count(finalName) > 0);
    }


    layerIt->second.name = finalName;
    reservedNames.insert(finalName);
    repaired = true;
  }

  RefreshLayerLabels(scene);
  const auto validation = ValidateSceneLayers(scene);
  if (validation.status != LayerStatus::Success)
    return validation;
  return {repaired ? LayerStatus::Success : LayerStatus::NoChange,
          repaired ? "Legacy layer data repaired" : "No legacy repairs needed"};
}

} // namespace layerdomain
