// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties/scene_property_edits.h"

#include "mvrscene.h"
#include "scene_node_operations.h"
#include "utf8_utils.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>

namespace perastage::query {
namespace {
struct Target {
  std::string *name;
  Matrix *transform;
  MvrNodeType kind;
};

std::optional<Target> ResolveTarget(MvrScene &scene,
                                    const scene_identity::ObjectReference &ref) {
  using scene_identity::ObjectKind;
  const auto lookup = [&](auto &rows, auto member, MvrNodeType kind) -> std::optional<Target> {
    const auto it = rows.find(ref.uuid);
    if (it == rows.end())
      return std::nullopt;
    return Target{&(it->second.*member), &it->second.transform, kind};
  };
  switch (ref.kind) {
  case ObjectKind::Fixture:
    return lookup(scene.fixtures, &Fixture::instanceName, MvrNodeType::Fixture);
  case ObjectKind::Truss:
    return lookup(scene.trusses, &Truss::name, MvrNodeType::Truss);
  case ObjectKind::Support:
    return lookup(scene.supports, &Support::name, MvrNodeType::Support);
  case ObjectKind::SceneObject:
    return lookup(scene.sceneObjects, &SceneObject::name, MvrNodeType::SceneObject);
  case ObjectKind::Group:
    return std::nullopt;
  }
  return std::nullopt;
}

struct PendingTarget {
  const scene_identity::ObjectReference *reference;
  Target target;
  std::optional<std::string> name;
  std::optional<Matrix> world;
  unsigned fields = 0;
};
} // namespace

PropertyEditResult ApplyPropertyEdits(MvrScene &scene,
                                     std::span<const PropertyEdit> edits,
                                     PropertyEditAccess access,
                                     const std::function<void()> &beforeChange) {
  using Key = std::pair<scene_identity::ObjectKind, std::string_view>;
  std::map<Key, std::size_t> targetIndices;
  std::vector<PendingTarget> changes;
  for (std::size_t index = 0; index < edits.size(); ++index) {
    const auto &edit = edits[index];
    const bool rename = edit.property == "object.name";
    const auto axis = TranslationAxis(edit.property);
    if (!rename && !axis)
      return {FindProperty(edit.property) ? PropertyStatus::Unsupported
                                          : PropertyStatus::UnknownProperty, index};
    if (edit.target.kind == scene_identity::ObjectKind::Group)
      return {PropertyStatus::NotApplicable, index};
    const auto target = ResolveTarget(scene, edit.target);
    if (!target)
      return {PropertyStatus::EntityNotFound, index};
    const auto [entry, inserted] = targetIndices.try_emplace(
        Key{edit.target.kind, edit.target.uuid}, changes.size());
    if (inserted)
      changes.push_back({&edit.target, *target, {}, {}});
    auto &candidate = changes[entry->second];
    const unsigned bit = rename ? 1u : 2u << *axis;
    if (candidate.fields & bit)
      return {PropertyStatus::Invalid, index};
    candidate.fields |= bit;

    if (rename) {
      const auto *name = std::get_if<std::string>(&edit.value);
      if (!name || name->find('\0') != std::string::npos || !IsValidUtf8(*name))
        return {PropertyStatus::Invalid, index};
      if (*name != *target->name)
        candidate.name = *name;
      continue;
    }
    const auto *mm = std::get_if<double>(&edit.value);
    if (!mm || !std::isfinite(*mm) || std::abs(*mm) > std::numeric_limits<float>::max())
      return {PropertyStatus::Invalid, index};
    const auto stored = static_cast<float>(*mm);
    if (target->transform->o[*axis] != stored) {
      if (!candidate.world)
        candidate.world = *target->transform;
      candidate.world->o[*axis] = stored;
    }
  }

  PropertyEditResult result;
  for (const auto &candidate : changes) {
    if (!candidate.name && !candidate.world)
      continue;
    if (const auto *project =
            std::get_if<std::reference_wrapper<const scene_access::Index>>(&access)) {
      if (auto rejection = project->get().Validate(
              std::span(candidate.reference, 1), false, false)) {
        const auto first = std::ranges::find_if(edits, [&](const auto &edit) {
          return edit.target == *candidate.reference;
        });
        return {.status = PropertyStatus::AccessDenied,
                .rejectedEdit = static_cast<std::size_t>(first - edits.begin()),
                .accessRejection = std::move(rejection)};
      }
    }
    result.affected.push_back(*candidate.reference);
    result.nameChanged |= candidate.name.has_value();
    result.worldTransformChanged |= candidate.world.has_value();
  }
  if (result.affected.empty())
    return result;
  beforeChange();
  for (auto &candidate : changes) {
    if (candidate.name)
      *candidate.target.name = std::move(*candidate.name);
    if (candidate.world)
      scene_node_operations::ApplyExactWorldTransform(
          scene, candidate.target.kind, candidate.reference->uuid, *candidate.world);
  }
  return result;
}
} // namespace perastage::query
