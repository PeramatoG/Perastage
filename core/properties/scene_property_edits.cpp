// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties/scene_property_edits.h"

#include "matrixutils.h"
#include "mvrscene.h"
#include "scene_node_operations.h"
#include "utf8_utils.h"

#include <algorithm>
#include <array>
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
  std::string *function = nullptr;
};

std::optional<Target> ResolveTarget(MvrScene &scene,
                                    const scene_identity::ObjectReference &ref) {
  using scene_identity::ObjectKind;
  const auto lookup = [&](auto &rows, auto member, MvrNodeType kind) -> std::optional<Target> {
    const auto it = rows.find(ref.uuid);
    if (it == rows.end())
      return std::nullopt;
    Target target{&(it->second.*member), &it->second.transform, kind};
    if constexpr (requires { it->second.function; })
      target.function = &it->second.function;
    return target;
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
  std::array<std::optional<float>, 3> coordinates;
  std::optional<std::pair<int, double>> rotation;
  bool moved = false;
  unsigned fields = 0;
  std::optional<std::string> function;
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
    const auto rotation = RotationComponent(edit.property);
    const bool function = edit.property == "fixture.function" ||
        edit.property == "truss.function" || edit.property == "support.type";
    const auto *descriptor = FindProperty(edit.property);
    if (function && (!descriptor || !AppliesTo(*descriptor, edit.target.kind)))
      return {PropertyStatus::NotApplicable, index};
    if (!rename && !function && !axis && !rotation)
      return {descriptor ? PropertyStatus::Unsupported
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
    const unsigned bit = function ? 32u : rename ? 1u : rotation ? 16u : 2u << *axis;
    if (candidate.fields & bit)
      return {PropertyStatus::Invalid, index};
    candidate.fields |= bit;

    if (rename || function) {
      const auto *name = std::get_if<std::string>(&edit.value);
      if (!name || name->find('\0') != std::string::npos || !IsValidUtf8(*name))
        return {PropertyStatus::Invalid, index};
      if (function) {
        if (!target->function) return {PropertyStatus::NotApplicable, index};
        if (*name != *target->function) candidate.function = *name;
      } else if (*name != *target->name)
        candidate.name = *name;
      continue;
    }
    if (rotation) {
      const auto *degrees = std::get_if<double>(&edit.value);
      if (edit.property != edits.front().property ||
          (edits.size() > 1 && edit.target.kind != scene_identity::ObjectKind::SceneObject))
        return {PropertyStatus::Unsupported, index};
      if (!degrees || !HasFiniteBasis(*target->transform) || !std::isfinite(*degrees) ||
          std::abs(*degrees) > (*rotation == 1 ? 90.0 : 180.0))
        return {PropertyStatus::Invalid, index};
      if (MatrixUtils::MatrixToEuler(*target->transform)[*rotation] != *degrees)
        candidate.rotation.emplace(*rotation, *degrees);
      continue;
    }
    const auto *mm = std::get_if<double>(&edit.value);
    if (!mm || !std::isfinite(*mm) || std::abs(*mm) > std::numeric_limits<float>::max())
      return {PropertyStatus::Invalid, index};
    const auto stored = static_cast<float>(*mm);
    if (target->transform->o[*axis] != stored) {
      candidate.coordinates[*axis] = stored;
      candidate.moved = true;
    }
  }

  PropertyEditResult result;
  for (const auto &candidate : changes) {
    if (!candidate.name && !candidate.function && !candidate.moved && !candidate.rotation)
      continue;
    if (const auto *project =
            std::get_if<std::reference_wrapper<const scene_access::Index>>(&access)) {
      if (auto rejection = project->get().Validate(
              std::span(candidate.reference, 1), candidate.moved || candidate.rotation.has_value(), false)) {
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
    result.worldTransformChanged |= candidate.moved || candidate.rotation.has_value();
  }
  if (result.affected.empty())
    return result;
  beforeChange();
  for (auto &candidate : changes) {
    if (candidate.function)
      *candidate.target.function = std::move(*candidate.function);
    if (candidate.name)
      *candidate.target.name = std::move(*candidate.name);
    if (candidate.moved || candidate.rotation) {
      // History preparation may settle a provisional gesture before publication.
      Matrix world = *candidate.target.transform;
      for (std::size_t axis = 0; axis < candidate.coordinates.size(); ++axis)
        if (candidate.coordinates[axis]) world.o[axis] = *candidate.coordinates[axis];
      if (candidate.rotation) {
        auto angles = MatrixUtils::MatrixToEuler(world);
        angles[candidate.rotation->first] = candidate.rotation->second;
        world = MatrixUtils::ReplaceOrientation(world,
            MatrixUtils::EulerToMatrix(angles[0], angles[1], angles[2]));
      }
      scene_node_operations::ApplyExactWorldTransform(
          scene, candidate.target.kind, candidate.reference->uuid, world);
    }
  }
  return result;
}
} // namespace perastage::query
