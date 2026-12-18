#pragma once

#include "../../viewer_common/viewport_mouse_navigation.h"

#include <optional>

namespace viewer3d::interaction {

enum class NavigationMode { None, Orbit, Pan };

class NavigationSession {
public:
  // Starts a navigation gesture and clears movement from any prior gesture.
  void Begin(NavigationMode mode);
  // Records that the active pointer gesture produced movement.
  void MarkMoved();
  // Ends navigation while retaining movement for click suppression.
  void End();
  // Clears movement without changing whether navigation is active.
  void ClearMoved();
  // Clears all transient navigation state after completion or cancellation.
  void Reset();

  bool IsActive() const { return m_active; }
  bool HasMoved() const { return m_moved; }
  NavigationMode GetMode() const { return m_mode; }

private:
  NavigationMode m_mode = NavigationMode::None;
  bool m_active = false;
  bool m_moved = false;
};

struct PointerPosition {
  int x = 0;
  int y = 0;
};

struct OrbitPreferences {
  bool invertHorizontal = false;
  bool invertVertical = false;
};

// World units per logical pixel at the initial depth. Orthographic cameras
// supply the visible vertical extent instead of a perspective field of view.
float PanScale(double depth, double target, double logicalHeight,
               double orthographicHeight = 0);
struct CameraDragInput {
  NavigationMode mode = NavigationMode::None;
  PointerPosition previous;
  PointerPosition current;
  bool orbitButtonDown = false;
  bool panGestureActive = false;
  OrbitPreferences orbitPreferences;
  float panScale = 0.01f;
};

struct CameraDragIntent {
  enum class Action { Orbit, Pan };

  Action action = Action::Orbit;
  float horizontal = 0.0f;
  float vertical = 0.0f;
};

enum class CameraDirection { Left, Right, Up, Down };

struct KeyboardCameraInput {
  CameraDirection direction = CameraDirection::Left;
  bool shiftDown = false;
  bool altDown = false;
};

struct KeyboardCameraIntent {
  enum class Action { Orbit, Pan, Zoom };

  Action action = Action::Orbit;
  float horizontal = 0.0f;
  float vertical = 0.0f;
};

// Resolves a pointer movement into a camera action without widget dependencies.
std::optional<CameraDragIntent> ResolveCameraDrag(const CameraDragInput &input);

// Resolves an arrow-key gesture into the established camera action and delta.
KeyboardCameraIntent
ResolveKeyboardCameraInput(const KeyboardCameraInput &input);

// Converts a platform wheel report into the established signed zoom step count.
std::optional<float> ResolveWheelZoomSteps(int rotation, int wheelDelta);

} // namespace viewer3d::interaction
