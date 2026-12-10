#pragma once

#include "sceneobject.h"

namespace viewport_interaction_scope {

inline constexpr const char *kCrossTableActionsConfigKey =
    "viewport_cross_table_actions_enabled";

// Returns the default state for cross-table viewport interactions.
inline constexpr bool CrossTableActionsDefaultEnabled() { return false; }

enum class SceneObjectScope { All, Objects, FocusPoints, Video };

inline constexpr bool AcceptsSceneObject(SceneObjectScope scope, SceneObjectKind kind) {
  switch (scope) {
  case SceneObjectScope::All: return true;
  case SceneObjectScope::Objects: return kind == SceneObjectKind::SceneObject;
  case SceneObjectScope::FocusPoints: return kind == SceneObjectKind::FocusPoint;
  case SceneObjectScope::Video: return IsVideoDevice(kind);
  }
  return false;
}

} // namespace viewport_interaction_scope
