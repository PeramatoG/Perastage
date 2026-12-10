// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvrscene.h"
#include "organization/scene_access.h"

#include <functional>
#include <unordered_map>

namespace perastage::organization {

using FocusLinks = std::unordered_map<std::string, std::vector<std::string>>;

inline FocusLinks IndexFixtureFocus(const MvrScene &scene) {
  FocusLinks links;
  for (const auto &[id, fixture] : scene.fixtures)
    if (!fixture.focus.empty()) links[fixture.focus].push_back(id);
  return links;
}

inline bool SetFixtureFocus(MvrScene &scene, const scene_access::Index &access,
    std::span<const scene_identity::ObjectReference> fixtures, const std::string &focus,
    const std::function<void()> &beforeChange) {
  using scene_identity::ObjectKind;
  if (fixtures.empty() || access.Validate(fixtures, false, false)) return false;
  if (!focus.empty()) {
    const auto target = scene.sceneObjects.find(focus);
    const scene_identity::ObjectReference ref{ObjectKind::SceneObject, focus};
    if (target == scene.sceneObjects.end() || target->second.kind != SceneObjectKind::FocusPoint ||
        access.Validate(std::span(&ref, 1), false, false)) return false;
  }
  std::vector<Fixture *> edited;
  for (const auto &fixture : fixtures) {
    if (fixture.kind != ObjectKind::Fixture) return false;
    const auto entry = scene.fixtures.find(fixture.uuid);
    if (entry == scene.fixtures.end()) return false;
    if (entry->second.focus != focus) edited.push_back(&entry->second);
  }
  if (!edited.empty()) {
    beforeChange();
    for (auto *fixture : edited) fixture->focus = focus;
  }
  return true;
}
} // namespace perastage::organization
