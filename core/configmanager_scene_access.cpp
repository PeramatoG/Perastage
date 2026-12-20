// This file is part of Perastage. License: GPL-3.0-or-later.
#include "configmanager.h"
#include "creation_layer.h"

#include "organization/scene_access_persistence.h"

#include <algorithm>

namespace {
namespace access = perastage::scene_access;

access::DecodedMetadata ReadFlags(const ConfigManager &config) {
  const auto metadata = config.GetValue(access::kProjectAccessKey);
  auto decoded = metadata ? access::DecodeProjectFlags(*metadata) : access::DecodedMetadata{};
  for (const auto &uuid : config.GetHiddenLayers())
    decoded.flags.hidden.insert({access::OrganizationKind::Layer, uuid});
  return decoded;
}
} // namespace

bool ConfigManager::CanTransformSceneTargets(
    std::span<const scene_grouping::SceneTransformTarget> targets, bool viewportGesture) const {
  if (targets.empty())
    return false;
  if (!HasSceneAccessFilters())
    return true;
  const auto &index = GetSceneAccessIndex();
  const bool restricted = viewportGesture ? index.HasRestrictions() : index.HasLocks();
  return !restricted || !index.ValidateTransform(targets, viewportGesture);
}

bool ConfigManager::HasSceneAccessFilters() const {
  return !provisionalSceneNodes.empty() || layerVisibilityState.HasHiddenLayers() ||
         HasKey(access::kProjectAccessKey);
}

access::Flags ConfigManager::GetSceneAccessFlags() const {
  return ReadFlags(*this).flags;
}

const access::Index &ConfigManager::GetSceneAccessIndex() const {
  const std::array version{GetSceneEpoch(), GetRenderRevision(), GetSceneAccessRevision()};
  if (!accessIndex || version != accessIndexVersion) {
    accessIndex = std::make_unique<access::Index>(GetScene(), GetSceneAccessFlags(), provisionalSceneNodes);
    accessIndexVersion = version;
    const auto &hidden = accessIndex->Hidden();
    if (hidden.Empty())
      sceneVisibility.reset();
    else if (!sceneVisibility || *sceneVisibility != hidden)
      sceneVisibility = std::make_shared<const access::HiddenObjects>(hidden);
  }
  return *accessIndex;
}

access::VisibilitySnapshot ConfigManager::GetSceneVisibility() const {
  if (!HasSceneAccessFilters())
    return {};
  GetSceneAccessIndex();
  return sceneVisibility;
}

access::ChangeResult ConfigManager::SetSceneAccess(const access::ScopeSelection &selection,
                                                   access::Action action) {
  auto decoded = ReadFlags(*this);
  const auto *scope = std::get_if<access::OrganizationReference>(&selection);
  const auto *dimension = std::get_if<access::OrganizationKind>(&selection);
  const bool layerVisibilityOnly =
      (action == access::Action::Show || action == access::Action::Hide) &&
      ((scope && scope->kind == access::OrganizationKind::Layer) ||
       (dimension && *dimension == access::OrganizationKind::Layer));
  // Keep opaque future project data intact until a deliberate migration.
  if (decoded.status != access::MetadataStatus::Ok && !layerVisibilityOnly)
    return access::ChangeResult::InvalidMetadata;
  auto hiddenTypes = GetHiddenFixtureTypes();
  const auto previousTypes = hiddenTypes;
  const auto result = [&] {
    if (scope)
      return access::SetScopes(GetScene(), decoded.flags, std::span(scope, 1), action);
    if (dimension)
      return access::SetDimension(GetScene(), decoded.flags, *dimension, action);
    return access::SetEntireScene(GetScene(), decoded.flags, hiddenTypes, action);
  }();
  if (result != access::ChangeResult::Changed)
    return result;

  std::unordered_set<std::string> layers;
  for (const auto &scope : decoded.flags.hidden) {
    if (scope.kind == access::OrganizationKind::Layer)
      layers.insert(scope.uuid);
  }
  const auto metadata = layerVisibilityOnly ? GetValue(access::kProjectAccessKey)
      : std::optional(access::EncodeProjectFlags(decoded.flags));
  CancelScenePreview();
  auto selected = selectionState.GetOrderedSelection();
  const auto selectedCount = selected.size();
  if (action == access::Action::Hide && !selected.empty()) {
    const auto &previous = GetSceneAccessIndex();
    const access::Index next(GetScene(), decoded.flags);
    std::erase_if(selected, [&](const auto &target) {
      return previous.IsVisibleForGesture(target.type, target.uuid) &&
             !next.IsVisibleForGesture(target.type, target.uuid);
    });
  }
  PublishSceneAccess(metadata, layers, hiddenTypes, hiddenTypes != previousTypes);
  if (selected.size() != selectedCount) {
    scene_grouping::ObjectSelection filtered;
    for (const auto &target : selected) {
      switch (target.type) {
      case MvrNodeType::Fixture: filtered.fixtures.push_back(target.uuid); break;
      case MvrNodeType::Truss: filtered.trusses.push_back(target.uuid); break;
      case MvrNodeType::Support: filtered.supports.push_back(target.uuid); break;
      case MvrNodeType::SceneObject: filtered.sceneObjects.push_back(target.uuid); break;
      case MvrNodeType::GroupObject: filtered.groupObjects.push_back(target.uuid); break;
      }
    }
    selectionState.SetSelectedFixtures(filtered.fixtures);
    selectionState.SetSelectedTrusses(filtered.trusses);
    selectionState.SetSelectedSupports(filtered.supports);
    selectionState.SetSelectedSceneObjects(filtered.sceneObjects);
    selectionState.SetSelectedGroupObjects(filtered.groupObjects);
    selectionState.RestoreOrderedSelection(selected);
    NotifyChange(Change::Selection);
  }
  layerdomain::CreationLayer(*this);
  NotifyChange(Change::SceneAccess);
  return result;
}
