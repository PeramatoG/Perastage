#include "interaction/selection_work_plane.h"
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
/*
 * File: viewer3dpanel.cpp
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: Implementation of the 3D viewer panel using OpenGL.
 */

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#include <GL/glew.h>
#include "gl_context_utils.h"
// macOS ships OpenGL headers in the framework; include them conditionally.
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#else
#include <GL/gl.h>
#include <GL/glu.h>
#endif

#include "viewer3dpanel.h"
#include "picking/selectionsystem.h"
#include "performance_metrics.h"
#include "../core/pixel_coordinate_math.h"
#include "mainwindow.h"
#include "../gui/mainwindow/ids/tools_ids.h"
#include "editable_focus_utils.h"
#include "consolepanel.h"
#include "fixturetablepanel.h"
#include "trusstablepanel.h"
#include "supporttablepanel.h"
#include "sceneobjecttablepanel.h"
#include "scene_entity_table.h"
#include "scene_object_primitive_editing.h"
#include "../gui/selection_origin_token.h"
#include "project_fixture_identity.h"
#include "configmanager.h"
#include "organization/continuous_placement_scene.h"
#include "clipboard_placement_confirmation.h"
#include "selection_movement_settings.h"
#include "interaction/navigation_interaction_policy.h"
#include "interaction/selection_interaction_policy.h"
#include "interaction/scene_selection_policy.h"
#include "interaction/selection_drag_activation.h"
#include "../viewer_common/screen_line_projection.h"
#include "viewport_interaction_scope.h"
#include "magnet_snap.h"
#include "scene_grouping.h"
#include "../gui/viewport_context_menu.h"
#include "../gui/viewport_scene_editing.h"
#include "viewer2dpanel.h"
#include "viewer3dviewfit.h"
#include "../viewer_common/dimension_snapshot.h"
#include "viewer3d_render_style.h"
#include "gl_state_guard.h"
#include "navigation_diagnostics.h"
#include "ui_render_size.h"
#include "../viewer_common/gl_canvas_config.h"
#include "../viewer_common/measure_overlay_style.h"
#include "../viewer_common/magnet_anchor_overlay.h"
#include "units/units.h"
#include <wx/dcclient.h>
#include <wx/debug.h>
#include <wx/event.h>
#include <wx/filedlg.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <chrono>
#include <array>
#include <algorithm>
#include <memory>
#include <cmath>
#include <set>
#include <cstdint>
#include <utility>
#include <limits>
#include "../viewer_common/viewport_mouse_navigation.h"

wxDEFINE_EVENT(wxEVT_VIEWER_REFRESH, wxThreadEvent);
wxBEGIN_EVENT_TABLE(Viewer3DPanel, wxGLCanvas)
EVT_PAINT(Viewer3DPanel::OnPaint)
EVT_SIZE(Viewer3DPanel::OnResize)
EVT_LEFT_DOWN(Viewer3DPanel::OnMouseDown)
EVT_LEFT_UP(Viewer3DPanel::OnMouseUp)
EVT_MIDDLE_DOWN(Viewer3DPanel::OnMouseDown)
EVT_MIDDLE_UP(Viewer3DPanel::OnMouseUp)
EVT_MOTION(Viewer3DPanel::OnMouseMove)
EVT_LEFT_DCLICK(Viewer3DPanel::OnMouseDClick)
EVT_MOUSEWHEEL(Viewer3DPanel::OnMouseWheel)
EVT_RIGHT_DOWN(Viewer3DPanel::OnRightDown) EVT_RIGHT_UP(Viewer3DPanel::OnRightUp)
EVT_KEY_DOWN(Viewer3DPanel::OnKeyDown)
EVT_ENTER_WINDOW(Viewer3DPanel::OnMouseEnter)
EVT_LEAVE_WINDOW(Viewer3DPanel::OnMouseLeave)
EVT_MOUSE_CAPTURE_LOST(Viewer3DPanel::OnCaptureLost)
wxEND_EVENT_TABLE()


namespace {
constexpr int kExportImageWidth = 1920;
constexpr int kExportImageHeight = 1080;
constexpr double kDefaultFovYDegrees = 45.0;

struct ScopedBoolFlag {
    // Sets a boolean flag for a scope and restores it when the scope exits.
    explicit ScopedBoolFlag(bool& flagRef) : flag(flagRef) { flag = true; }
    // Clears the scoped boolean flag during unwinding or normal return.
    ~ScopedBoolFlag() { flag = false; }

    bool& flag;
};

void ValidateGlStateAfterRender(const char* stage, int expectedWidth,
                                int expectedHeight) {
    GLint framebuffer = 0;
    GLint viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
    glGetIntegerv(GL_VIEWPORT, viewport);

    const bool validFramebuffer = framebuffer == 0;
    const bool validViewport = viewport[0] == 0 && viewport[1] == 0 &&
                               viewport[2] == expectedWidth &&
                               viewport[3] == expectedHeight;
    if (!validFramebuffer || !validViewport) {
        wxLogTrace("viewer3d_gl_state",
                 "%s left unexpected GL state (fbo=%d viewport=%d,%d,%d,%d "
                 "expected=0,0,%d,%d).",
                   stage, framebuffer, viewport[0], viewport[1], viewport[2],
                   viewport[3], expectedWidth, expectedHeight);
    }
    wxASSERT_MSG(validFramebuffer,
                 "Unexpected non-default framebuffer after 3D render.");
    wxASSERT_MSG(validViewport, "Unexpected viewport after 3D render.");
}

// Resets transient OpenGL state before drawing a new 3D frame.
void ApplyKnownViewer3DFrameState(int width, int height) {
    glstate::ApplyKnownBaseOnscreenState(width, height);

    if (GLEW_VERSION_2_0)
        glUseProgram(0);
    if (GLEW_VERSION_3_0 || GLEW_ARB_vertex_array_object)
        glBindVertexArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);

    glDisable(GL_BLEND);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_LINE_SMOOTH);

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glEnable(GL_DEPTH_TEST);

    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glShadeModel(GL_SMOOTH);
}

bool IsFastInteractionModeEnabled()
{
    return ConfigManager::Get().GetFloat("viewer3d_fast_interaction_mode") >= 0.5f;
}

// Returns whether horizontal 3D orbit movement is inverted.
bool IsHorizontalOrbitInversionEnabled()
{
    return viewport_navigation::ReadBooleanPreference(
        ConfigManager::Get().GetValue(std::string(
            user_navigation_preferences::kHorizontalOrbitInversionConfigKey)));
}

// Returns whether vertical 3D orbit movement is inverted.
bool IsVerticalOrbitInversionEnabled()
{
    return viewport_navigation::ReadBooleanPreference(
        ConfigManager::Get().GetValue(std::string(
            user_navigation_preferences::kVerticalOrbitInversionConfigKey)));
}

bool Is2DDarkModeEnabled() {
    return ConfigManager::Get().GetFloat("view2d_dark_mode") >= 0.5f;
}

using HoverTableHighlights = viewer3d::interaction::TypedSelection;

// Builds a typed selection snapshot from the current configuration state.
HoverTableHighlights BuildCurrentSelectionHighlights(const ConfigManager& cfg) {
    HoverTableHighlights selection;
    selection.fixtures = cfg.GetSelectedFixtures();
    selection.trusses = cfg.GetSelectedTrusses();
    selection.supports = cfg.GetSelectedSupports();
    selection.sceneObjects = cfg.GetSelectedSceneObjects();
    return selection;
}

template <typename T>
void HashCombine(size_t& seed, const T& value) {
    seed ^= std::hash<T>{}(value) + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}

size_t ComputeCameraFingerprint(const Viewer3DCamera& camera) {
    size_t cameraFingerprint = 0;
    HashCombine(cameraFingerprint, camera.GetYaw());
    HashCombine(cameraFingerprint, camera.GetPitch());
    HashCombine(cameraFingerprint, camera.GetDistance());
    HashCombine(cameraFingerprint, camera.GetTargetX());
    HashCombine(cameraFingerprint, camera.GetTargetY());
    HashCombine(cameraFingerprint, camera.GetTargetZ());
    HashCombine(cameraFingerprint, camera.targetYaw);
    HashCombine(cameraFingerprint, camera.targetPitch);
    HashCombine(cameraFingerprint, camera.targetDistance);
    HashCombine(cameraFingerprint, camera.targetTargetX);
    HashCombine(cameraFingerprint, camera.targetTargetY);
    HashCombine(cameraFingerprint, camera.targetTargetZ);
    return cameraFingerprint;
}

wxPoint ToFramebufferPoint(wxWindow* window, const wxPoint& logicalPoint) {
    if (window == nullptr)
        return logicalPoint;
    const double contentScale =
        static_cast<double>(window->GetContentScaleFactor());
    const auto converted = pixel_coordinates::LogicalToFramebuffer(
        {static_cast<double>(logicalPoint.x),
         static_cast<double>(logicalPoint.y)}, contentScale);
    if (!converted)
        return logicalPoint;
    return wxPoint((*converted)[0], (*converted)[1]);
}

// Converts a logical point while preserving conversion failure for placement.
std::optional<wxPoint> TryToFramebufferPoint(wxWindow* window,
                                             const wxPoint& logicalPoint) {
    if (window == nullptr)
        return std::nullopt;
    const auto converted = pixel_coordinates::LogicalToFramebuffer(
        {static_cast<double>(logicalPoint.x),
         static_cast<double>(logicalPoint.y)},
        static_cast<double>(window->GetContentScaleFactor()));
    if (!converted)
        return std::nullopt;
    return wxPoint((*converted)[0], (*converted)[1]);
}

// Converts framebuffer pixel coordinates back to logical client-space pixels.
wxPoint FromFramebufferPoint(wxWindow* window, const wxPoint& framebufferPoint) {
    if (window == nullptr)
        return framebufferPoint;
    const double contentScale =
        static_cast<double>(window->GetContentScaleFactor());
    const auto converted = pixel_coordinates::FramebufferToLogical(
        {static_cast<double>(framebufferPoint.x),
         static_cast<double>(framebufferPoint.y)}, contentScale);
    if (!converted)
        return framebufferPoint;
    return wxPoint((*converted)[0], (*converted)[1]);
}

// Normalizes label rotation so text remains readable while staying parallel to the measure line.
float NormalizeMeasureLabelAngleDegrees(float angleDegrees) {
    while (angleDegrees > 90.0f)
        angleDegrees -= 180.0f;
    while (angleDegrees < -90.0f)
        angleDegrees += 180.0f;
    return angleDegrees;
}

Viewer3DRenderStyle ResolveRenderStyleFromPreferences() {
    return ResolveViewer3DRenderStyle(ConfigManager::Get());
}

bool IsWireframeRenderStyle(Viewer3DRenderStyle style) {
    return style == Viewer3DRenderStyle::Wireframe;
}

Viewer2DRenderMode ToSceneRenderMode(Viewer3DRenderStyle style) {
    switch (style) {
        case Viewer3DRenderStyle::Wireframe:
            return Viewer2DRenderMode::Wireframe;
        case Viewer3DRenderStyle::ByDeviceType:
            return Viewer2DRenderMode::ByFixtureType;
        case Viewer3DRenderStyle::ByLayer:
            return Viewer2DRenderMode::ByLayer;
        case Viewer3DRenderStyle::ByUniverse:
            return Viewer2DRenderMode::ByUniverse;
        case Viewer3DRenderStyle::White:
        case Viewer3DRenderStyle::WhiteModel:
        case Viewer3DRenderStyle::Textured:
        case Viewer3DRenderStyle::Standard:
        default:
            return Viewer2DRenderMode::White;
    }
}

double ComputeExpandedFovYDegrees(int sourceWidth, int sourceHeight,
                                  int targetWidth, int targetHeight) {
    constexpr double kPi = 3.14159265358979323846;
    if (sourceWidth <= 0 || sourceHeight <= 0 || targetWidth <= 0 ||
        targetHeight <= 0)
        return kDefaultFovYDegrees;

    const double sourceAspect =
        static_cast<double>(sourceWidth) / static_cast<double>(sourceHeight);
    const double targetAspect =
        static_cast<double>(targetWidth) / static_cast<double>(targetHeight);
    if (sourceAspect <= targetAspect)
        return kDefaultFovYDegrees;

    const double baseHalfFovRadians = (kDefaultFovYDegrees * 0.5) * kPi / 180.0;
    const double expandedHalfFovRadians =
        std::atan(std::tan(baseHalfFovRadians) * (sourceAspect / targetAspect));
    const double expandedFovDegrees =
        expandedHalfFovRadians * 2.0 * 180.0 / kPi;
    return std::clamp(expandedFovDegrees, kDefaultFovYDegrees, 170.0);
}

void ApplyViewer3DClearColorForStyle(Viewer3DRenderStyle style) {
    if (IsWhiteModelRenderStyle(style)) {
        glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        return;
    }
    if (style == Viewer3DRenderStyle::Wireframe) {
        if (Is2DDarkModeEnabled())
            glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
        else
            glClearColor(0.95f, 0.95f, 0.95f, 1.0f);
        return;
    }
    if (style == Viewer3DRenderStyle::Textured) {
        glClearColor(0.05f, 0.04f, 0.08f, 1.0f);
        return;
    }
    glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
}

float ComputeGridPlaneHorizonNdcY() {
    GLdouble model[16] = {0.0};
    GLdouble projection[16] = {0.0};
    GLint viewport[4] = {0, 0, 0, 0};
    glGetDoublev(GL_MODELVIEW_MATRIX, model);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);
    glGetIntegerv(GL_VIEWPORT, viewport);

    if (viewport[3] <= 0)
        return -0.05f;

    constexpr int kSamples = 48;
    constexpr double kProbeRadius = 2000.0;
    bool found = false;
    double topMostY = -1e9;
    for (int i = 0; i < kSamples; ++i) {
      const double angle =
          (static_cast<double>(i) / static_cast<double>(kSamples)) * 2.0 *
          3.14159265358979323846;
        const double x = std::cos(angle) * kProbeRadius;
        const double y = std::sin(angle) * kProbeRadius;
        GLdouble sx = 0.0, sy = 0.0, sz = 0.0;
      if (gluProject(x, y, 0.0, model, projection, viewport, &sx, &sy, &sz) ==
              GL_TRUE &&
            sz >= 0.0 && sz <= 1.0) {
            topMostY = std::max(topMostY, sy);
            found = true;
        }
    }

    if (!found)
        return -0.05f;

    const double ndcY =
        (topMostY / static_cast<double>(viewport[3])) * 2.0 - 1.0;
    return static_cast<float>(std::clamp(ndcY, -0.85, 0.85));
}

void DrawTexturedStyleBackgroundGradient(float horizonNdcY) {
    const GLboolean depthTestWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean lightingWasEnabled = glIsEnabled(GL_LIGHTING);
    const GLboolean cullFaceWasEnabled = glIsEnabled(GL_CULL_FACE);
    const GLboolean texture2DWasEnabled = glIsEnabled(GL_TEXTURE_2D);
    GLint shadeModel = GL_SMOOTH;
    glGetIntegerv(GL_SHADE_MODEL, &shadeModel);

    glDisable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(-1.0, 1.0, -1.0, 1.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const std::array<std::pair<float, std::array<float, 3>>, 6> bands = {{
        {1.0f, {0.02f, 0.05f, 0.18f}},
        {0.55f, {0.10f, 0.20f, 0.40f}},
        {horizonNdcY + 0.16f, {0.42f, 0.28f, 0.48f}},
        {horizonNdcY, {0.96f, 0.56f, 0.26f}},
        {horizonNdcY - 0.28f, {0.62f, 0.28f, 0.19f}},
        {-1.0f, {0.18f, 0.09f, 0.11f}},
    }};
    for (size_t i = 0; i + 1 < bands.size(); ++i) {
        glBegin(GL_QUADS);
        glColor3f(bands[i].second[0], bands[i].second[1], bands[i].second[2]);
        glVertex2f(-1.0f, bands[i].first);
        glVertex2f(1.0f, bands[i].first);
      glColor3f(bands[i + 1].second[0], bands[i + 1].second[1],
                bands[i + 1].second[2]);
        glVertex2f(1.0f, bands[i + 1].first);
        glVertex2f(-1.0f, bands[i + 1].first);
        glEnd();
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    if (lightingWasEnabled)
        glEnable(GL_LIGHTING);
    if (depthTestWasEnabled)
        glEnable(GL_DEPTH_TEST);
    if (cullFaceWasEnabled)
        glEnable(GL_CULL_FACE);
    if (texture2DWasEnabled)
        glEnable(GL_TEXTURE_2D);
    glShadeModel(shadeModel);
}

void DrawTexturedGroundPlaneBackdrop() {
    const GLboolean depthTestWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean lightingWasEnabled = glIsEnabled(GL_LIGHTING);
    const GLboolean cullFaceWasEnabled = glIsEnabled(GL_CULL_FACE);
    const GLboolean texture2DWasEnabled = glIsEnabled(GL_TEXTURE_2D);
    GLint shadeModel = GL_SMOOTH;
    glGetIntegerv(GL_SHADE_MODEL, &shadeModel);

    glDisable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);

    constexpr int kSegments = 64;
    constexpr float kRadius = 2500.0f;
    constexpr float kPi = 3.14159265358979323846f;

    glBegin(GL_TRIANGLE_FAN);
    glColor3f(0.22f, 0.16f, 0.14f);
    glVertex3f(0.0f, 0.0f, 0.0f);
    for (int i = 0; i <= kSegments; ++i) {
      const float angle =
          (static_cast<float>(i) / static_cast<float>(kSegments)) * 2.0f * kPi;
        const float x = std::cos(angle) * kRadius;
        const float y = std::sin(angle) * kRadius;
        glColor3f(0.54f, 0.33f, 0.24f);
        glVertex3f(x, y, 0.0f);
    }
    glEnd();

    if (lightingWasEnabled)
        glEnable(GL_LIGHTING);
    if (depthTestWasEnabled)
        glEnable(GL_DEPTH_TEST);
    if (cullFaceWasEnabled)
        glEnable(GL_CULL_FACE);
    if (texture2DWasEnabled)
        glEnable(GL_TEXTURE_2D);
    glShadeModel(shadeModel);
}



// Applies cross-table scene selections to config, viewport, and table panels.
void ApplyObjectSelectionToUi(const HoverTableHighlights& selection,
                              Viewer3DPanel* panel)
{
    selection::ScopedOrigin selectionOrigin(selection::Origin::Viewer3D);
    ConfigManager::Get().SetSceneSelection({
        .fixtures = selection.fixtures, .trusses = selection.trusses,
        .supports = selection.supports, .sceneObjects = selection.sceneObjects});

    const auto visible = viewer3d::interaction::FlattenTypedSelection(selection);
    if (panel)
        panel->SetSelectedFixtures(visible);
    if (Viewer2DPanel::Instance())
        Viewer2DPanel::Instance()->SetSelectedUuids(visible);
    if (FixtureTablePanel::Instance())
        FixtureTablePanel::Instance()->SelectByUuid(selection.fixtures, false);
    if (TrussTablePanel::Instance())
        TrussTablePanel::Instance()->SelectByUuid(selection.trusses, false);
    if (SupportTablePanel::Instance())
        SupportTablePanel::Instance()->SelectByUuid(selection.supports, false);
    if (SceneObjectTablePanel::Instance())
        SceneObjectTablePanel::Instance()->SelectByUuid(selection.sceneObjects,
                                                       false);
}

// Resolves which table should receive hover and pick queries.
Viewer3DPanel::HoverTargetTable ResolveActiveHoverTargetTable()
{
    if (FixtureTablePanel::Instance() && FixtureTablePanel::Instance()->IsActivePage())
        return Viewer3DPanel::HoverTargetTable::Fixtures;
    if (TrussTablePanel::Instance() && TrussTablePanel::Instance()->IsActivePage())
        return Viewer3DPanel::HoverTargetTable::Trusses;
    if (gui::SceneEntityTable::ActiveSceneObjectScope() !=
        viewport_interaction_scope::SceneObjectScope::All)
        return Viewer3DPanel::HoverTargetTable::SceneObjects;
    return Viewer3DPanel::HoverTargetTable::None;
}

// Converts panel hover target types into controller picking target types.
Viewer3DController::HoverPickTarget ToHoverPickTarget(Viewer3DPanel::HoverTargetTable target)
{
    switch (target) {
    case Viewer3DPanel::HoverTargetTable::Fixtures:
        return Viewer3DController::HoverPickTarget::Fixture;
    case Viewer3DPanel::HoverTargetTable::Trusses:
        return Viewer3DController::HoverPickTarget::Truss;
    case Viewer3DPanel::HoverTargetTable::SceneObjects:
        return Viewer3DController::HoverPickTarget::SceneObject;
    case Viewer3DPanel::HoverTargetTable::None:
    default:
        return Viewer3DController::HoverPickTarget::Fixture;
    }
}

// Reports whether viewport interactions should ignore the active table scope.
bool IsCrossTableViewportActionsEnabled()
{
    return ConfigManager::Get().GetValue(
               viewport_interaction_scope::kCrossTableActionsConfigKey) == "1";
}

// Runs a guarded hover pick query for the requested target table.
bool QueryHoverUuid(Viewer3DController& controller,
                    Viewer3DPanel::HoverTargetTable target,
                    int mouseX, int mouseY, int width, int height,
                    std::string& outUuid,
                    bool confirmDepth = false,
                    bool crossTable = false)
{
    if (target == Viewer3DPanel::HoverTargetTable::None)
        return false;
    if (width <= 0 || height <= 0) {
        viewer3d::diagnostics::Log("Hover picking skipped because viewport dimensions are invalid.");
        wxASSERT_MSG(false, "Invalid viewport size passed to hover picking.");
        outUuid.clear();
        return false;
    }
    viewer3d::diagnostics::Logf(
        "Hover picking start target=%d mouse=(%d,%d) size=(%d,%d)",
        static_cast<int>(target), mouseX, mouseY, width, height);
    const auto scope = crossTable ? viewport_interaction_scope::SceneObjectScope::All
                                  : gui::SceneEntityTable::ActiveSceneObjectScope();
    const bool found = controller.GetHoverUuidAt(mouseX, mouseY, width, height,
                                                 ToHoverPickTarget(target),
                                                 outUuid, confirmDepth, scope);
    viewer3d::diagnostics::Logf("Hover picking end found=%d uuid=%s",
                                found ? 1 : 0, outUuid.c_str());
    if (!found)
        outUuid.clear();
    return found;
}

  // Runs hover pick queries across all selectable object tables in priority
  // order.
  bool QueryHoverUuidAcrossTables(
      Viewer3DController & controller, int mouseX, int mouseY, int width,
      int height, std::string &outUuid,
      Viewer3DPanel::HoverTargetTable &outTarget, bool confirmDepth = false) {
    const Viewer3DPanel::HoverTargetTable targets[] = {
        Viewer3DPanel::HoverTargetTable::Fixtures,
        Viewer3DPanel::HoverTargetTable::Trusses,
        Viewer3DPanel::HoverTargetTable::SceneObjects};
    for (const auto target : targets) {
        if (QueryHoverUuid(controller, target, mouseX, mouseY, width, height,
                           outUuid, confirmDepth, true)) {
            outTarget = target;
            return true;
        }
    }
    outTarget = Viewer3DPanel::HoverTargetTable::None;
    outUuid.clear();
    return false;
}

// Projects a world-space point to framebuffer-space pixels using current GL matrices.
std::optional<std::array<float, 2>> ProjectWorldToFramebuffer(
    const std::array<float, 3>& worldMeters) {
    GLdouble model[16] = {};
    GLdouble projection[16] = {};
    GLint viewport[4] = {};
    glGetDoublev(GL_MODELVIEW_MATRIX, model);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);
    glGetIntegerv(GL_VIEWPORT, viewport);

    GLdouble winX = 0.0;
    GLdouble winY = 0.0;
    GLdouble winZ = 0.0;
    if (gluProject(static_cast<GLdouble>(worldMeters[0]),
                   static_cast<GLdouble>(worldMeters[1]),
                   static_cast<GLdouble>(worldMeters[2]), model, projection,
                   viewport, &winX, &winY, &winZ) != GL_TRUE) {
        return std::nullopt;
    }
    if (!std::isfinite(winX) || !std::isfinite(winY) ||
        !std::isfinite(winZ) || winZ < 0.0 || winZ > 1.0) {
        return std::nullopt;
    }
    return std::array<float, 2>{static_cast<float>(winX),
                                static_cast<float>(winY)};
}

// Runs a label pick query used to arm selection dragging.
bool QueryDragLabelUuid(Viewer3DController& controller,
                        Viewer3DPanel::HoverTargetTable target, int mouseX,
                        int mouseY, int width, int height, std::string& outUuid) {
    wxString label;
    wxPoint labelPos;
    switch (target) {
    case Viewer3DPanel::HoverTargetTable::Fixtures:
        return controller.GetFixtureLabelAt(mouseX, mouseY, width, height, label,
                                            labelPos, &outUuid);
    case Viewer3DPanel::HoverTargetTable::Trusses:
        return controller.GetTrussLabelAt(mouseX, mouseY, width, height, label,
                                          labelPos, &outUuid);
    case Viewer3DPanel::HoverTargetTable::SceneObjects:
        return controller.GetSceneObjectLabelAt(mouseX, mouseY, width, height,
                                                label, labelPos, &outUuid, false,
                                                gui::SceneEntityTable::ActiveSceneObjectScope());
    case Viewer3DPanel::HoverTargetTable::None:
    default:
        return false;
    }
}

// Returns the world-space unit vector for a selection drag axis.
std::array<float, 3> AxisVectorFromSelectionDragAxis(
    viewer3d::SelectionDragAxis axis) {
    switch (axis) {
    case viewer3d::SelectionDragAxis::X:
        return {1.0f, 0.0f, 0.0f};
    case viewer3d::SelectionDragAxis::Y:
        return {0.0f, 1.0f, 0.0f};
    case viewer3d::SelectionDragAxis::Z:
        return {0.0f, 0.0f, 1.0f};
    case viewer3d::SelectionDragAxis::None:
    default:
        return {0.0f, 0.0f, 0.0f};
    }
}

// Computes two perpendicular unit vectors around an axis for cone rendering.
std::pair<std::array<float, 3>, std::array<float, 3>> BuildAxisConeBasis(
    const std::array<float, 3>& axis) {
    const std::array<float, 3> reference =
        std::abs(axis[2]) < 0.9f ? std::array<float, 3>{0.0f, 0.0f, 1.0f}
                                : std::array<float, 3>{0.0f, 1.0f, 0.0f};
    std::array<float, 3> u{
        axis[1] * reference[2] - axis[2] * reference[1],
        axis[2] * reference[0] - axis[0] * reference[2],
        axis[0] * reference[1] - axis[1] * reference[0],
    };
    const float uLength = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (uLength > 1e-5f) {
        u[0] /= uLength;
        u[1] /= uLength;
        u[2] /= uLength;
    }
    const std::array<float, 3> v{
        axis[1] * u[2] - axis[2] * u[1],
        axis[2] * u[0] - axis[0] * u[2],
        axis[0] * u[1] - axis[1] * u[0],
    };
    return {u, v};
}

// Draws a filled cone arrowhead aligned to a selection drag axis.
void DrawSelectionDragArrowhead(const std::array<float, 3>& origin,
                                const std::array<float, 3>& axis,
                                float length, float radius) {
    constexpr int kSegments = 24;
    constexpr float kPi = 3.14159265358979323846f;
    const auto [u, v] = BuildAxisConeBasis(axis);
    const std::array<float, 3> tip{
        origin[0] + axis[0] * length,
        origin[1] + axis[1] * length,
        origin[2] + axis[2] * length,
    };
    const std::array<float, 3> base{
        tip[0] - axis[0] * length,
        tip[1] - axis[1] * length,
        tip[2] - axis[2] * length,
    };

    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(tip[0], tip[1], tip[2]);
    for (int i = 0; i <= kSegments; ++i) {
      const float angle =
          (static_cast<float>(i) / static_cast<float>(kSegments)) * 2.0f * kPi;
        const float ca = std::cos(angle);
        const float sa = std::sin(angle);
        glVertex3f(base[0] + (u[0] * ca + v[0] * sa) * radius,
                   base[1] + (u[1] * ca + v[1] * sa) * radius,
                   base[2] + (u[2] * ca + v[2] * sa) * radius);
    }
    glEnd();

    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(base[0], base[1], base[2]);
    for (int i = kSegments; i >= 0; --i) {
      const float angle =
          (static_cast<float>(i) / static_cast<float>(kSegments)) * 2.0f * kPi;
        const float ca = std::cos(angle);
        const float sa = std::sin(angle);
        glVertex3f(base[0] + (u[0] * ca + v[0] * sa) * radius,
                   base[1] + (u[1] * ca + v[1] * sa) * radius,
                   base[2] + (u[2] * ca + v[2] * sa) * radius);
    }
    glEnd();
}

  int GetRequestedViewerAASamples() {
    const int quality =
        std::clamp(static_cast<int>(std::lround(
                       ConfigManager::Get().GetFloat("viewer3d_aa_quality"))),
                   0, 2);
    switch (quality) {
    case 2:
        return 4;
    case 1:
        return 2;
    default:
        return 0;
    }
}

}

// Creates the 3D panel, OpenGL context, and refresh worker.
Viewer3DPanel::Viewer3DPanel(wxWindow* parent)
    : wxGLCanvas(parent, wxID_ANY, gl_lifecycle::GetMsaaCanvasAttributes(GetRequestedViewerAASamples()),
                 wxDefaultPosition, wxDefaultSize,
                 wxFULL_REPAINT_ON_RESIZE | wxWANTS_CHARS),
    m_glContext(new wxGLContext(this))
{
    m_controller.SetSceneVisibilityProvider([] { return ConfigManager::Get().GetSceneVisibility(); });
    m_magnetEnabled = ConfigManager::Get().GetValue(
                          magnet_snap::kMagnetEnabledConfigKey) == "1";
    m_leftDragSelectionMovementEnabled =
        selection_movement_settings::IsLeftDragSelectionMovementEnabled(
            ConfigManager::Get());
    m_axisConstrainedMovementEnabled =
        selection_movement_settings::IsAxisConstrainedMovementEnabled(
            ConfigManager::Get());
    SetBackgroundStyle(wxBG_STYLE_CUSTOM);
  Bind(wxEVT_VIEWER_REFRESH, &Viewer3DPanel::OnThreadRefresh, this);
    m_zoomInteractionTimer.SetOwner(this);
    Bind(wxEVT_TIMER, &Viewer3DPanel::OnZoomInteractionTimeout, this,
         m_zoomInteractionTimer.GetId());
    Bind(wxEVT_SHOW, [this](wxShowEvent& event) {
        if (event.IsShown()) {
            m_controller.MarkResourceSyncPending();
            UpdateScene();
            Refresh();
        }
        event.Skip();
    });
    m_threadRunning = true;
    m_runtimeState.InitializeResourceSyncCadence(
        std::chrono::steady_clock::now());
    m_refreshThread = std::thread(&Viewer3DPanel::RefreshLoop, this);
}

// Stops refresh work and releases OpenGL-owned panel resources.
Viewer3DPanel::~Viewer3DPanel() {
  if (m_selectionPreviewEpoch == ConfigManager::Get().GetSceneEpoch())
    m_selectionPreview.Restore(ConfigManager::Get().GetScene());
  ConfigManager::Get().ReleaseScenePreview(this);
    m_shuttingDown = true;
  Unbind(wxEVT_VIEWER_REFRESH, &Viewer3DPanel::OnThreadRefresh, this);
    Unbind(wxEVT_TIMER, &Viewer3DPanel::OnZoomInteractionTimeout, this,
           m_zoomInteractionTimer.GetId());
    m_zoomInteractionTimer.Stop();
    DeletePendingEvents();
    if (m_mouseCapture.IsOwned())
        m_mouseCapture.Release("destructor");
    StopRefreshThread();
    delete m_glContext;
    m_glContext = nullptr;
    SetInstance(nullptr);
}

// Binds the OpenGL context for interaction work when the panel can safely pick.
bool Viewer3DPanel::TryBindGlContextForInteraction(const char* caller)
{
    performance::Scope metric(performance::Work::PlacementContext, performance::PlacementEnabled());
    const char* callerName = caller != nullptr ? caller : "unknown";
    const char* reason = nullptr;
    if (!m_glContext)
        reason = "missing context";
    else if (!IsShownOnScreen())
        reason = "panel hidden";
    else if (m_modalDialogActive)
        reason = "modal dialog active";
    else if (IsBeingDeleted())
        reason = "panel being deleted";

    if (reason != nullptr) {
        viewer3d::diagnostics::Logf("%s skipped GL interaction binding: %s.",
                                    callerName, reason);
        return false;
    }

    if (!gl_lifecycle::TrySetCurrent(*this, m_glContext, "Viewer3DPanel",
                                      callerName)) {
    viewer3d::diagnostics::Logf(
        "%s skipped GL interaction binding: SetCurrent failed.", callerName);
        return false;
    }

    return true;
}

// Prepares initialized OpenGL state before scene resource synchronization.
bool Viewer3DPanel::PrepareGlResourceSync(const char* caller)
{
    if (!InitGL()) {
        const char* callerName = caller != nullptr ? caller : "unknown";
        viewer3d::diagnostics::Logf("%s skipped resource sync because GL initialization is not complete.",
                                    callerName);
        return false;
    }
    return true;
}

// Stops and joins the background refresh signal thread.
void Viewer3DPanel::StopRefreshThread() {
    m_threadRunning = false;
    if (m_refreshThread.joinable())
        m_refreshThread.join();
}

// Binds the 3D context before touching either frame state or mesh resources.
bool Viewer3DPanel::InitGL() {
    if (!TryBindGlContextForInteraction("InitGL")) {
        return false;
    }
    if (!m_glInitialized) {
        const GLEWInitResult initResult =
            gl_lifecycle::InitializeGlew(*this, *m_glContext, "Viewer3DPanel");
        if (!initResult.success) {
            wxLogError("%s", initResult.message);
            return false;
        }
        if (initResult.isWarningOnly) {
            wxLogDebug("%s", initResult.message);
        }

        GLint sampleBuffers = 0;
        glGetIntegerv(GL_SAMPLE_BUFFERS, &sampleBuffers);
        m_hasSampleBuffers = sampleBuffers > 0;

        m_controller.InitializeGL();
        m_glInitialized = true;
    }

    glEnable(GL_DEPTH_TEST);
    if (m_hasSampleBuffers)
        glEnable(GL_MULTISAMPLE);
    else
        glDisable(GL_MULTISAMPLE);
    ApplyViewer3DClearColorForStyle(ResolveRenderStyleFromPreferences());
    return m_glInitialized;
}

// Paint event handler
void Viewer3DPanel::OnPaint(wxPaintEvent &event) {
    (void)event;
    wxPaintDC dc(this);
    if (m_paintInProgress) {
    viewer3d::diagnostics::Log(
        "Viewer3DPanel::OnPaint skipped re-entrant paint.");
        wxASSERT_MSG(false, "Re-entrant 3D paint event detected.");
        return;
    }
    m_transformPresentation.BeginPaint();
    ScopedBoolFlag paintScope(m_paintInProgress);
    using Clock = std::chrono::steady_clock;
    const bool placementProfile = performance::PlacementEnabled();
    const auto frameStart = placementProfile ? Clock::now() : Clock::time_point{};
    viewer3d::diagnostics::Log("OpenGL render frame start.");
    if (!IsShownOnScreen() || !IsEnabled() || m_modalDialogActive) {
    viewer3d::diagnostics::Log("OpenGL render frame skipped because the panel "
                               "is hidden or modal-blocked.");
        return;
    }
    if (!m_glContext) {
    viewer3d::diagnostics::Log(
        "OpenGL render frame skipped because the GL context is null.");
        wxASSERT_MSG(false, "Viewer3DPanel has no GL context during paint.");
        return;
    }
    if (!InitGL()) {
    viewer3d::diagnostics::Log("OpenGL render frame skipped because GL "
                               "initialization is not complete.");
        return;
    }

    m_controller.ResetDebugPerFrameCounters();
    performance::Scope frameMetric(performance::Work::Frame);

    const bool pauseHeavyTasks = ShouldPauseHeavyTasks();
    m_controller.UpdateFrameStateLightweight();
    const bool initialPlacementFrame = m_transformPresentation.TakeInitialPlacementFrame();
    if ((initialPlacementFrame || (!pauseHeavyTasks && !m_runtimeState.IsCameraMoving())) &&
        m_controller.ConsumeResourceSyncPending()) {
        m_controller.UpdateResourcesIfDirty(true);
    }
    if (!pauseHeavyTasks && !m_runtimeState.IsCameraMoving())
        m_controller.SynchronizeResourceBounds();

    const std::uint64_t highlightRevisionAtFrameStart =
        m_runtimeState.HighlightRevision();
    const bool highlightRefreshPendingAtFrameStart =
        m_runtimeState.HighlightRefreshPending();
    const std::uint64_t selectionRevisionAtFrameStart =
        m_runtimeState.SelectionRevision();
    const size_t cameraFingerprint = ComputeCameraFingerprint(m_camera);
    const auto hiddenLayers = ConfigManager::Get().GetHiddenLayers();

    const int updateResourcesCallsPerFrame =
        m_controller.GetDebugUpdateResourcesCallsPerFrame();
    if (updateResourcesCallsPerFrame > 1) {
        wxLogTrace("viewer3d_perf",
                   "UpdateResourcesIfDirty called %d times in a frame",
                   updateResourcesCallsPerFrame);
    }

    static auto s_lastCameraUpdate = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
  const float dt =
      std::chrono::duration<float>(now - s_lastCameraUpdate).count();
    s_lastCameraUpdate = now;
    const auto cameraStateBeforeUpdate = m_camera.GetStateForDiagnostics();
    m_camera.Update(dt);
    if (cameraStateBeforeUpdate != m_camera.GetStateForDiagnostics()) {
        m_continuousPlacementSession.InvalidateView();
    }
  wxASSERT_MSG(m_camera.IsValid(),
               "3D camera state became invalid during paint update.");

    const RenderSize renderSize = ResolveRenderSize(this);
    if (!renderSize.IsValid()) {
        return;
    }
    if (m_continuousPlacementSession.IsActive() && m_hasLastMousePos &&
        m_continuousPlacementSession.NeedsAlignment())
        AlignContinuousElementToPointer(m_lastMousePos);

    wxLogTrace("viewer3d_perf", "Viewer3DPanel frame render mode=full");
    const auto fullRenderStart = std::chrono::steady_clock::now();
    Render(renderSize);
    const auto fullRenderElapsedMs =
        std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - fullRenderStart)
            .count();
    m_runtimeState.RecordFullRender(fullRenderElapsedMs);

    // Ensure the OpenGL context is current before drawing overlays.
    if (!gl_lifecycle::TrySetCurrent(*this, m_glContext, "Viewer3DPanel",
                                      "OnPaint overlays")) {
        return;
    }

    const int w = renderSize.width;
    const int h = renderSize.height;

    wxString newLabel;
    wxPoint newPos;
    std::string newUuid;
    const std::string oldHoverUuid = m_hoverUuid;
    const bool oldHasHover = m_hasHover;
    bool found = false;
    bool hoverQueryRan = false;

    const bool skipLabelsWhenMoving =
        ConfigManager::Get().GetFloat("viewer3d_skip_labels_when_moving") >= 0.5f;
  const bool skipLabelWork =
      m_runtimeState.IsCameraMoving() &&
        (IsFastInteractionModeEnabled() || skipLabelsWhenMoving);

    m_runtimeState.ObserveCameraFingerprint(cameraFingerprint);

    size_t hiddenLayersFingerprint = 0;
    for (const std::string& layer : hiddenLayers)
        HashCombine(hiddenLayersFingerprint, layer);
    m_runtimeState.ObserveHiddenLayersFingerprint(hiddenLayersFingerprint);

  const HoverTargetTable activeTable = IsCrossTableViewportActionsEnabled()
                                           ? HoverTargetTable::Fixtures
                                           : ResolveActiveHoverTargetTable();
    const wxPoint pickPos = ToFramebufferPoint(this, m_lastMousePos);
    const auto nowForHover = std::chrono::steady_clock::now();
    const viewer3d::interaction::HoverQueryInput hoverQueryInput{
        {pickPos.x, pickPos.y}, activeTable, m_hasHover, skipLabelWork,
        m_navigationSession.IsActive(), m_selectionDragActivation.IsArmed(),
        nowForHover};
    const auto hoverDecision =
        m_runtimeState.EvaluateHoverQuery(hoverQueryInput);
    if (hoverDecision.paused &&
        (hoverDecision.stateChanged || m_runtimeState.IsHoverQueryForced()))
      viewer3d::diagnostics::Log(
          "Hover picking paused during active interaction.");

    if (hoverDecision.shouldRun) {
        const auto hoverQueryStart = std::chrono::steady_clock::now();
        HoverTargetTable pickedTable = activeTable;
        if (IsCrossTableViewportActionsEnabled())
      found = QueryHoverUuidAcrossTables(m_controller, pickPos.x, pickPos.y, w,
                                         h, newUuid, pickedTable);
        else
      found = QueryHoverUuid(m_controller, activeTable, pickPos.x, pickPos.y, w,
                             h, newUuid);
        const auto hoverQueryElapsedMs =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - hoverQueryStart)
                .count();
        m_runtimeState.RecordHoverQuery(hoverQueryElapsedMs);
        hoverQueryRan = true;
        if (found) {
            if (!skipLabelWork && activeTable != HoverTargetTable::Fixtures) {
                wxString tooltipLabel;
                wxPoint tooltipPos;
                if (activeTable == HoverTargetTable::Trusses) {
          m_controller.GetTrussLabelAt(pickPos.x, pickPos.y, w, h, tooltipLabel,
                                       tooltipPos, nullptr);
                } else if (activeTable == HoverTargetTable::SceneObjects) {
          m_controller.GetSceneObjectLabelAt(pickPos.x, pickPos.y, w, h,
                                             tooltipLabel, tooltipPos, nullptr, false,
                                             gui::SceneEntityTable::ActiveSceneObjectScope());
                }
                newLabel = tooltipLabel;
                newPos = tooltipPos;
            } else {
                newLabel.clear();
            }
        }
    }

    if (hoverQueryRan)
        m_runtimeState.CompleteHoverQuery(hoverQueryInput);

    if (hoverQueryRan && found) {
        m_hasHover = true;
        m_hoverUuid = newUuid;
        if (!skipLabelWork) {
            m_hoverText = newLabel;
            m_hoverPos = newPos;
        } else {
            m_hoverText.clear();
        }
  } else if (hoverQueryRan && !skipLabelWork) {
        m_hasHover = false;
        m_hoverUuid.clear();
        m_hoverText.clear();
    } else if (hoverDecision.shouldClearStaleHover) {
        m_hasHover = false;
        m_hoverUuid.clear();
        m_hoverText.clear();
    }

    bool highlightChanged = false;
    if (oldHoverUuid != m_hoverUuid || oldHasHover != m_hasHover) {
        const auto highlightUpdateStart = std::chrono::steady_clock::now();
        highlightChanged = true;
        SynchronizeHoverHighlight();
        const auto highlightUpdateElapsedMs =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - highlightUpdateStart)
                .count();
        m_runtimeState.RecordHighlightUpdate(highlightUpdateElapsedMs);
    }
    m_runtimeState.CompletePointerFrame();

    // Draw labels before swapping buffers to avoid losing them.
    if ((!pauseHeavyTasks || m_runtimeState.IsTransformActive()) && !skipLabelWork) {
    if (FixtureTablePanel::Instance() &&
        FixtureTablePanel::Instance()->IsActivePage()) {
        m_controller.DrawFixtureLabels(
            w, h, &m_transformPresentation.ProvisionalFixtures());
    } else if (TrussTablePanel::Instance() &&
             TrussTablePanel::Instance()->IsActivePage())
            m_controller.DrawTrussLabels(w, h);
    else if (SceneObjectTablePanel::Instance() &&
             SceneObjectTablePanel::Instance()->IsActivePage())
            m_controller.DrawSceneObjectLabels(w, h);
    }

    if (m_rectSelecting)
        DrawSelectionRectangle(w, h);
    if (m_selectionDragActivation.IsArmed() && !m_linePointSelectionSession.IsActive())
        DrawSelectionDragGizmo(renderSize);
    if (m_linePointSelectionSession.IsActive()) {
        const auto lineStart =
            ProjectWorldToFramebuffer(m_linePointSelectionSession.Start());
        const auto lineEnd = ProjectWorldToFramebuffer(m_linePointSelectionSession.End());
        if (lineStart && lineEnd) {
            viewer_common::FixtureAttachmentScreenPath path;
            path.points = {*lineStart, *lineEnd};
            viewer_common::DrawFixtureAttachmentPathOverlay(
                {path}, renderSize.width, renderSize.height);
            std::vector<viewer_common::MagnetAnchorScreenReference> markers;
            std::vector<const std::array<float, 3> *> markerPoints;
            if (m_linePointSelectionSession.First())
                markerPoints.push_back(&*m_linePointSelectionSession.First());
            if (m_linePointSelectionSession.Preview())
                markerPoints.push_back(&*m_linePointSelectionSession.Preview());
            for (const auto *point : markerPoints) {
                const auto screen = ProjectWorldToFramebuffer(*point);
                if (!screen)
                    continue;
                viewer_common::MagnetAnchorScreenReference marker{
                    (*screen)[0], (*screen)[1]};
                const float lineDx = (*lineEnd)[0] - (*lineStart)[0];
                const float lineDy = (*lineEnd)[1] - (*lineStart)[1];
                marker.directionX = -lineDy;
                marker.directionY = lineDx;
                marker.hasDirection = true;
                markers.push_back(marker);
            }
            viewer_common::DrawHangLinePointSelectionOverlay(
                markers, renderSize.width, renderSize.height);
        }
    }
    const auto magnetReferences = ConfigManager::Get().GetValue(
        magnet_snap::kShowAnchorReferencesConfigKey);
    const auto magnetSource = BuildActiveMagnetSource();
    if (!m_linePointSelectionSession.IsActive() && magnetSource && m_selectionDragActivation.IsArmed() &&
        (!magnetReferences || *magnetReferences != "0")) {
        auto toMeters = [](const std::array<float, 3> &pointMm) {
            return std::array<float, 3>{pointMm[0] / 1000.0f,
                                        pointMm[1] / 1000.0f,
                                        pointMm[2] / 1000.0f};
        };
        std::vector<viewer_common::MagnetAnchorScreenReference> screenReferences;
        if (magnetSource->type == magnet_snap::ObjectType::Fixture) {
            const auto hidden = m_controller.GetSceneVisibility();
            std::vector<viewer_common::FixtureAttachmentScreenPath> screenPaths;
            for (const auto &path : magnet_snap::BuildFixtureAttachmentPathReferences(
                     ConfigManager::Get().GetScene(),
                     &m_trussAttachmentPathResolver, &m_fixtureMagnetTargets,
                     ConfigManager::Get().GetRenderRevision(), [&](const std::string &uuid) {
                       return !hidden || !hidden->Contains(MvrNodeType::Truss, uuid);
                     })) {
                viewer_common::FixtureAttachmentScreenPath screenPath;
                for (const auto &point : path.worldPointsMm) {
                    const auto position = ProjectWorldToFramebuffer(toMeters(point));
                    if (position)
                        screenPath.points.push_back(*position);
                }
                if (screenPath.points.size() >= 2)
                    screenPaths.push_back(std::move(screenPath));
            }
            viewer_common::DrawFixtureAttachmentPathOverlay(
                screenPaths, renderSize.width, renderSize.height);
        }
        const auto references = magnet_snap::BuildAnchorReferences(
            ConfigManager::Get().GetScene(), *magnetSource,
            m_trussCandidateResolver, &m_trussAttachmentPathResolver);
        for (const auto &reference : references) {
            const auto position =
                ProjectWorldToFramebuffer(toMeters(reference.positionMm));
            if (!position)
                continue;
            if ((*position)[0] < 0.0f || (*position)[0] > renderSize.width ||
                (*position)[1] < 0.0f || (*position)[1] > renderSize.height)
                continue;
            viewer_common::MagnetAnchorScreenReference screen{
                (*position)[0], (*position)[1]};
            if (reference.direction) {
                auto directionEndMm = reference.positionMm;
                for (int axis = 0; axis < 3; ++axis)
                    directionEndMm[axis] +=
                        (*reference.direction)[axis] * 200.0f;
                const auto directionEnd =
                    ProjectWorldToFramebuffer(toMeters(directionEndMm));
                if (directionEnd) {
                    screen.directionX = (*directionEnd)[0] - screen.x;
                    screen.directionY = (*directionEnd)[1] - screen.y;
                    screen.hasDirection = true;
                }
            }
            screenReferences.push_back(screen);
        }
        viewer_common::DrawMagnetAnchorOverlay(
            screenReferences, renderSize.width, renderSize.height);
    }
    DrawDimensions3D(renderSize.width, renderSize.height);
    DrawMeasureOverlay(renderSize);

    const auto telemetryNow = std::chrono::steady_clock::now();
    if (const auto telemetry =
            m_runtimeState.TakeTelemetrySnapshot(telemetryNow)) {
      wxLogDebug("Viewer3DPanel refreshes/s full=%d highlight=%d "
                 "full_render_ms=%.3f hover_query_ms=%.3f "
                 "highlight_update_ms=%.3f hover_samples=%d highlight_samples=%d",
                 telemetry->fullRefreshes, telemetry->highlightRefreshes,
                 telemetry->averageFullRenderMs,
                 telemetry->averageHoverQueryMs,
                 telemetry->averageHighlightUpdateMs,
                 telemetry->hoverQuerySamples,
                 telemetry->highlightUpdateSamples);
    }

    if (!highlightChanged && highlightRefreshPendingAtFrameStart)
        m_runtimeState.CompleteHighlightRefresh(highlightRevisionAtFrameStart);
    if (highlightChanged)
        Refresh(false);
    if (m_runtimeState.SelectionRefreshPending())
        m_runtimeState.CompleteSelectionRefresh(selectionRevisionAtFrameStart);

    const auto submitted = placementProfile ? Clock::now() : Clock::time_point{};
    const bool swapped = SwapBuffers();
    if (swapped && m_transformPresentation.TakePresentedFeedback()) {
        m_placementPerformance.Presented("Viewer3D", frameStart, submitted);
        UpdateSelectionDragStatusPosition();
        performance::Scope metric(performance::Work::PlacementPreviewListeners, placementProfile);
        ConfigManager::Get().NotifyChange(ConfigManager::Change::TransformPreview);
    }
    m_controller.FinishPresentedFrame(m_runtimeState.IsCameraMoving());
    ResourceLoadingPresented(pauseHeavyTasks);
    viewer3d::diagnostics::Log("OpenGL render frame end.");
}

// Resize event handler
// Schedules a redraw when the 3D panel is resized.
void Viewer3DPanel::OnResize(wxSizeEvent &event) {
    (void)event;
    m_continuousPlacementSession.InvalidateView();
    Refresh();
}

// Renders the full 3D scene
void Viewer3DPanel::Render(const RenderSize &renderSize) {
    viewer3d::diagnostics::Log("Viewer3DPanel::Render start.");
    if (!IsShownOnScreen()) {
    viewer3d::diagnostics::Log(
        "Viewer3DPanel::Render skipped because the panel is hidden.");
        return;
    }
  if (!m_glContext || !gl_lifecycle::TrySetCurrent(*this, m_glContext,
                                                   "Viewer3DPanel", "Render")) {
    viewer3d::diagnostics::Log(
        "Viewer3DPanel::Render skipped because SetCurrent failed.");
        wxASSERT_MSG(false, "Unable to make 3D GL context current for render.");
        return;
    }

    static unsigned long long s_renderFrameId = 0;
    const int width = renderSize.width;
    const int height = renderSize.height;
    ApplyKnownViewer3DFrameState(width, height);
  const RenderSize viewportSize{width, height,
                                "ApplyKnownViewer3DFrameState(framebuffer-px)"};

    const Viewer3DRenderStyle renderStyle = ResolveRenderStyleFromPreferences();
    ApplyViewer3DClearColorForStyle(renderStyle);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    ApplyCameraMatrices(renderSize);
  const RenderSize projectionSize{
      width, height, "ApplyCameraMatrices::projection(framebuffer-px)"};

    ++s_renderFrameId;
    ValidateRenderSizeContract("Viewer3DPanel", s_renderFrameId, renderSize,
                               viewportSize, projectionSize, &renderSize);
    if (renderStyle == Viewer3DRenderStyle::Textured) {
        DrawTexturedStyleBackgroundGradient(ComputeGridPlaneHorizonNdcY());
        DrawTexturedGroundPlaneBackdrop();
    }

    m_controller.SetCameraMoving(m_runtimeState.IsCameraMoving());
    const bool movingObjectsWithCachedBounds = m_runtimeState.IsTransformActive() &&
        std::any_of(m_activeTransformTargets.begin(), m_activeTransformTargets.end(),
                    [](const auto &target) { return target.type != MvrNodeType::Fixture; });
    m_controller.RenderScene(IsWireframeRenderStyle(renderStyle),
                             ToSceneRenderMode(renderStyle), movingObjectsWithCachedBounds, true);

    glFlush();
    ValidateGlStateAfterRender("Viewer3DPanel::Render", width, height);
    viewer3d::diagnostics::Log("Viewer3DPanel::Render end.");
}

// Exports the current 3D view to a PNG image chosen by the user.
bool Viewer3DPanel::ExportCurrentViewToPng() {
    if (!IsShownOnScreen()) {
    wxMessageBox(_("Cannot export while the 3D viewer is hidden."), _("Export image"),
                 wxOK | wxICON_WARNING, this);
        return false;
    }

  wxFileDialog saveDialog(this, _("Export image"), wxEmptyString,
                          "viewer3d_export.png", "PNG files (*.png)|*.png",
                            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (saveDialog.ShowModal() != wxID_OK)
        return false;

    std::string path = saveDialog.GetPath().ToStdString();
    if (path.empty())
        return false;

    if (!InitGL()) {
        wxMessageBox(_("OpenGL is not initialized yet."), _("Export image"),
                     wxOK | wxICON_ERROR, this);
        return false;
    }

    const RenderSize sourceRenderSize = ResolveRenderSize(this);
    int sourceWidth = sourceRenderSize.width;
    int sourceHeight = sourceRenderSize.height;
  const double exportFovYDegrees = ComputeExpandedFovYDegrees(
      sourceWidth, sourceHeight, kExportImageWidth, kExportImageHeight);

    GLuint fbo = 0;
    GLuint colorTex = 0;
    GLuint depthRb = 0;
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &colorTex);
    glGenRenderbuffers(1, &depthRb);

    glstate::ScopedFramebufferViewportScissorState stateGuard;

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, kExportImageWidth, kExportImageHeight);

    glBindTexture(GL_TEXTURE_2D, colorTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kExportImageWidth,
               kExportImageHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           colorTex, 0);

    glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, kExportImageWidth,
                          kExportImageHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, depthRb);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteRenderbuffers(1, &depthRb);
        glDeleteTextures(1, &colorTex);
        glDeleteFramebuffers(1, &fbo);
        wxMessageBox(_("Failed to create an offscreen framebuffer for export."),
                     _("Export image"), wxOK | wxICON_ERROR, this);
        return false;
    }

    const Viewer3DRenderStyle renderStyle = ResolveRenderStyleFromPreferences();
    ApplyViewer3DClearColorForStyle(renderStyle);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  const RenderSize exportRenderSize{kExportImageWidth, kExportImageHeight,
                                    "export-fbo"};
    ApplyCameraMatrices(exportRenderSize, exportFovYDegrees);
    if (renderStyle == Viewer3DRenderStyle::Textured) {
        DrawTexturedStyleBackgroundGradient(ComputeGridPlaneHorizonNdcY());
        DrawTexturedGroundPlaneBackdrop();
    }

    const bool previousCameraMoving = m_runtimeState.IsCameraMoving();
    m_controller.SetCameraMoving(false);
    m_controller.RenderScene(IsWireframeRenderStyle(renderStyle),
                             ToSceneRenderMode(renderStyle));
    glFlush();

    std::vector<unsigned char> rgba(static_cast<size_t>(kExportImageWidth) *
                                    static_cast<size_t>(kExportImageHeight) * 4u);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, kExportImageWidth, kExportImageHeight, GL_RGBA,
                 GL_UNSIGNED_BYTE, rgba.data());

    glDeleteRenderbuffers(1, &depthRb);
    glDeleteTextures(1, &colorTex);
    glDeleteFramebuffers(1, &fbo);
    m_controller.SetCameraMoving(previousCameraMoving);

    wxImage image(kExportImageWidth, kExportImageHeight);
    unsigned char *rgb = image.GetData();
    for (int y = 0; y < kExportImageHeight; ++y) {
        const int srcY = kExportImageHeight - 1 - y;
        for (int x = 0; x < kExportImageWidth; ++x) {
            const size_t srcIndex =
                (static_cast<size_t>(srcY) * kExportImageWidth + x) * 4u;
            const size_t dstIndex =
                (static_cast<size_t>(y) * kExportImageWidth + x) * 3u;
            rgb[dstIndex + 0] = rgba[srcIndex + 0];
            rgb[dstIndex + 1] = rgba[srcIndex + 1];
            rgb[dstIndex + 2] = rgba[srcIndex + 2];
        }
    }

    if (!image.SaveFile(saveDialog.GetPath(), wxBITMAP_TYPE_PNG)) {
        wxMessageBox(_("Failed to save PNG image."), _("Export image"),
                     wxOK | wxICON_ERROR, this);
        return false;
    }

    return true;
}

// Applies viewport, projection, and camera matrices for the current 3D view.
void Viewer3DPanel::ApplyCameraMatrices(const RenderSize &renderSize,
                                        double fovYDegrees) {
    if (!renderSize.IsValid()) {
    viewer3d::diagnostics::Log(
        "ApplyCameraMatrices rejected invalid render size.");
        wxASSERT_MSG(false, "Invalid render size passed to 3D camera matrices.");
        return;
    }
  if (!std::isfinite(fovYDegrees) || fovYDegrees <= 0.0 ||
      fovYDegrees >= 179.0) {
    viewer3d::diagnostics::Log(
        "ApplyCameraMatrices replaced invalid field of view.");
        wxASSERT_MSG(false, "Invalid field of view passed to 3D camera matrices.");
        fovYDegrees = kDefaultFovYDegrees;
    }
  wxASSERT_MSG(m_camera.IsValid(),
               "Invalid 3D camera state before matrix generation.");
    const int width = renderSize.width;
    const int height = renderSize.height;
    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    constexpr double kNearPlane = 0.05;
    constexpr double kFarPlane = 2000.0;
  const double aspectRatio =
      static_cast<double>(width) / static_cast<double>(height);
    gluPerspective(fovYDegrees, aspectRatio, kNearPlane, kFarPlane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    m_camera.Apply();
}

// Toggles the 3D measure tool mode and clears any pending measurement points.
// Toggles the 3D measurement tool and refreshes tool state.
void Viewer3DPanel::SetMeasureToolEnabled(bool enabled) {
    SetMeasureToolEnabled(enabled, m_measureState.mode);
}

// Toggles the 3D measurement tool and applies the requested measuring mode.
void Viewer3DPanel::SetMeasureToolEnabled(bool enabled,
                                          Viewer2DMeasureMode mode) {
    m_measureState.enabled = enabled;
    m_measureState.mode = mode;
    ResetMeasureState();
    if (MainWindow::Instance())
        MainWindow::Instance()->SyncViewportToolToggleState(enabled, m_measureState.mode);
    SetCursor(enabled ? wxCursor(wxCURSOR_CROSS) : wxCursor(wxCURSOR_ARROW));
    Refresh();
}

// Resets the active and committed 3D measurement points while preserving
// enablement. Clears the active and committed 3D measurement points.
void Viewer3DPanel::ResetMeasureState() {
    ResetViewer2DMeasure(m_measureState);
    m_measureHasPreviewMousePos = false;
}

// Resolves the world-space center position of a selectable element.
std::optional<std::array<float, 3>> Viewer3DPanel::ResolveMeasureWorldFromUuid(
    HoverTargetTable target, const std::string& uuid) const
{
    const auto& scene = ConfigManager::Get().GetScene();
    auto extract = [&](const auto& map) -> std::optional<std::array<float, 3>> {
        auto it = map.find(uuid);
        if (it == map.end())
            return std::nullopt;
        return std::array<float, 3>{
            it->second.transform.o[0] / 1000.0f,
            it->second.transform.o[1] / 1000.0f,
            it->second.transform.o[2] / 1000.0f};
    };
    if (target == HoverTargetTable::Fixtures)
        return extract(scene.fixtures);
    if (target == HoverTargetTable::Trusses) {
        const auto& selectionContext =
            static_cast<const ISelectionContext&>(m_controller);
        if (const auto* trussBounds = selectionContext.FindTrussBounds(uuid)) {
            return std::array<float, 3>{
                0.5f * (trussBounds->min[0] + trussBounds->max[0]),
                0.5f * (trussBounds->min[1] + trussBounds->max[1]),
                0.5f * (trussBounds->min[2] + trussBounds->max[2])};
        }
        return extract(scene.trusses);
    }
    if (target == HoverTargetTable::SceneObjects)
        return extract(scene.sceneObjects);
    return std::nullopt;
}

// Resolves cached world bounds for a 3D measurement target.
std::optional<ISelectionContext::BoundingBox> Viewer3DPanel::ResolveMeasureBoundsFromUuid(
    HoverTargetTable target, const std::string& uuid) const
{
    const auto& selectionContext = static_cast<const ISelectionContext&>(m_controller);
    const ISelectionContext::BoundingBox* bounds = nullptr;
    if (target == HoverTargetTable::Fixtures)
        bounds = selectionContext.FindFixtureBounds(uuid);
    else if (target == HoverTargetTable::Trusses)
        bounds = selectionContext.FindTrussBounds(uuid);
    else if (target == HoverTargetTable::SceneObjects)
        bounds = selectionContext.FindObjectBounds(uuid);
    if (!bounds) {
        if (const auto* fixtureBounds = selectionContext.FindFixtureBounds(uuid))
            bounds = fixtureBounds;
        else if (const auto* trussBounds = selectionContext.FindTrussBounds(uuid))
            bounds = trussBounds;
        else if (const auto* objectBounds = selectionContext.FindObjectBounds(uuid))
            bounds = objectBounds;
    }
    if (bounds)
        return *bounds;
    if (const auto center = ResolveMeasureWorldFromUuid(target, uuid))
        return ISelectionContext::BoundingBox{*center, *center};
    return std::nullopt;
}

// Computes the nearest points between two 3D world-space bounding boxes.
std::pair<std::array<float, 3>, std::array<float, 3>>
Viewer3DPanel::ComputeNearestBoundsPoints(
    const ISelectionContext::BoundingBox &a,
    const ISelectionContext::BoundingBox &b) const {
    std::array<float, 3> start{0.0f, 0.0f, 0.0f};
    std::array<float, 3> end{0.0f, 0.0f, 0.0f};
    for (int axis = 0; axis < 3; ++axis) {
        if (a.max[axis] < b.min[axis]) {
            start[axis] = a.max[axis];
            end[axis] = b.min[axis];
        } else if (b.max[axis] < a.min[axis]) {
            start[axis] = a.min[axis];
            end[axis] = b.max[axis];
        } else {
            const float overlap = std::max(a.min[axis], b.min[axis]);
            start[axis] = overlap;
            end[axis] = overlap;
        }
    }
    return {start, end};
}

// Draws the active 3D measurement line and distance text when two elements are
// fixed. Draws the active 3D measurement line and distance label.
void Viewer3DPanel::DrawMeasureOverlay(const RenderSize &renderSize) {
    if (!m_measureState.enabled || !m_measureState.hasAnchor || !renderSize.IsValid())
        return;

  const auto anchorFramebuffer =
      ProjectWorldToFramebuffer(m_measureState.anchorMeasureWorld);
    if (!anchorFramebuffer)
        return;

    float endX = (*anchorFramebuffer)[0];
    float endY = (*anchorFramebuffer)[1];
    bool showDistanceLabel = false;
    std::array<float, 3> lineEndWorld = m_measureState.anchorMeasureWorld;
    if (m_measureState.hasCommittedTarget) {
        const auto targetFramebuffer =
            ProjectWorldToFramebuffer(m_measureState.committedTargetMeasureWorld);
        if (!targetFramebuffer)
            return;
        endX = (*targetFramebuffer)[0];
        endY = (*targetFramebuffer)[1];
        lineEndWorld = m_measureState.committedTargetMeasureWorld;
        showDistanceLabel = true;
    } else if (m_measureHasPreviewMousePos) {
        const wxPoint previewFramebuffer =
            ToFramebufferPoint(this, m_measurePreviewMousePos);
        endX = static_cast<float>(previewFramebuffer.x);
        endY = static_cast<float>(renderSize.height - previewFramebuffer.y);
    } else {
        return;
    }

    GLboolean depthEnabled = glIsEnabled(GL_DEPTH_TEST);
    if (depthEnabled)
        glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0f, static_cast<float>(renderSize.width), 0.0f,
            static_cast<float>(renderSize.height), -1.0f, 1.0f);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    const float x0 = (*anchorFramebuffer)[0];
    const float y0 = (*anchorFramebuffer)[1];
    const float x1 = endX;
    const float y1 = endY;
  viewer_common::DrawMeasureOverlayStyle(x0, y0, x1, y1, Is2DDarkModeEnabled());

    float vx = x1 - x0;
    float vy = y1 - y0;
    const float len = std::sqrt(vx * vx + vy * vy);
    if (len < 1.0f) {
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        if (depthEnabled)
            glEnable(GL_DEPTH_TEST);
        return;
    }
    vx /= len;
    vy /= len;
    const float nx = -vy;
    const float ny = vx;
    const float offset = 14.0f;
    const float tx0 = x0 + nx * offset;
    const float ty0 = y0 + ny * offset;
    const float tx1 = x1 + nx * offset;
    const float ty1 = y1 + ny * offset;
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    if (depthEnabled)
        glEnable(GL_DEPTH_TEST);

    if (!showDistanceLabel)
        return;

    const float dx = lineEndWorld[0] - m_measureState.anchorMeasureWorld[0];
    const float dy = lineEndWorld[1] - m_measureState.anchorMeasureWorld[1];
    const float dz = lineEndWorld[2] - m_measureState.anchorMeasureWorld[2];
    const float distanceMeters = std::sqrt(dx * dx + dy * dy + dz * dz);
  const auto distanceUnitSystem = Units::ParseDistanceUnitSystem(
      ConfigManager::Get().GetValue("ui_distance_unit_system"));
    const std::string distanceText =
      Units::FormatDistanceFromMillimeters(
          static_cast<double>(distanceMeters) * 1000.0, distanceUnitSystem,
                                             Units::ValueFormatContext::Label) +
        " " + Units::DistanceUnitSuffix(distanceUnitSystem);

    const float labelX = ((tx0 + tx1) * 0.5f);
    const float labelY =
        static_cast<float>(renderSize.height) - ((ty0 + ty1) * 0.5f) - 10.0f;
    const float labelAngleDegrees = NormalizeMeasureLabelAngleDegrees(
        -std::atan2(ty1 - ty0, tx1 - tx0) * (180.0f / 3.14159265358979323846f));
  std::vector<OverlayTextLabel> labels{{labelX, labelY, distanceText, true,
                                        true, 20.0f, true, 0.95f, 0.1f, 0.1f,
                                        labelAngleDegrees}};
    m_controller.DrawOverlayTextLabels(labels, Is2DDarkModeEnabled());
    if (MainWindow::Instance() && MainWindow::Instance()->GetStatusBar())
    MainWindow::Instance()->SetStatusText(
        wxString::Format(_("Measure: %s"), wxString::FromUTF8(distanceText)),
        0);
}

// Handles mouse button press
void Viewer3DPanel::OnMouseDown(wxMouseEvent &event) {
    m_hasLastMousePos = true;
    if (event.MiddleDown() &&
        (m_navigationSession.IsActive() || m_rectSelecting || m_selectionDragActivation.IsArmed()))
        return;
    if (m_linePointSelectionSession.IsActive() && event.LeftDown()) {
        m_linePointSelectionSession.MarkMouseUpToConsume();
        wxPoint pos = ScreenToClient(wxGetMousePosition());
        if (!GetClientRect().Contains(pos))
            pos = event.GetPosition();
        const auto point = ProjectMouseOntoLine(pos);
        if (!point)
            return;
        if (!m_linePointSelectionSession.First()) {
            m_linePointSelectionSession.CommitFirst(*point);
        } else {
            const auto first = m_linePointSelectionSession.First();
            auto callback = std::move(m_linePointSelectionCallback);
            m_linePointSelectionSession.Complete();
            if (callback)
                callback(first, point);
        }
        Refresh();
        return;
    }
    if (m_continuousPlacementSession.IsActive() && event.LeftDown()) {
        UpdateContinuousPlacementPointer(event.GetPosition());
        BeginNavigation(
            event.ShiftDown() ? viewer3d::interaction::NavigationMode::Pan
                              : viewer3d::interaction::NavigationMode::Orbit, event.GetPosition());
        m_navigationSession.ClearMoved();
        m_lastMousePos = event.GetPosition();
        SetFocus();
        if (!m_mouseCapture.TryAcquire("placement-navigation")) {
            m_navigationSession.End();
        }
        return;
    }
  viewer3d::diagnostics::Logf(
      "Mouse interaction start pos=(%d,%d) left=%d middle=%d right=%d shift=%d "
      "ctrl=%d",
                                event.GetX(), event.GetY(), event.LeftDown() ? 1 : 0,
                                event.MiddleDown() ? 1 : 0, event.RightDown() ? 1 : 0,
                                event.ShiftDown() ? 1 : 0, event.ControlDown() ? 1 : 0);
    ResetSelectionDragState();
  if (event.LeftDown() || event.MiddleDown() || event.RightDown()) {
        if (event.LeftDown() && event.ControlDown()) {
            m_rectSelecting = true;
            m_rectSelectionAcrossAllTables =
                event.ShiftDown() || IsCrossTableViewportActionsEnabled();
            m_controller.SetInteracting(true);
            m_runtimeState.BeginInteraction(std::chrono::steady_clock::now());
            m_rectSelectStart = event.GetPosition();
            m_rectSelectEnd = m_rectSelectStart;
            m_navigationSession.ClearMoved();
            if (!m_mouseCapture.TryAcquire("rectangle-selection")) {
                m_rectSelecting = false;
                m_navigationSession.Reset();
            }
            return;
        }

        if (event.LeftDown() && !event.ShiftDown() && !event.MiddleDown() &&
        !event.RightDown() && m_leftDragSelectionMovementEnabled) {
            if (PrepareSelectionDrag(event.GetPosition())) {
                m_lastMousePos = event.GetPosition();
                m_navigationSession.ClearMoved();
                SetFocus();
                if (!m_mouseCapture.TryAcquire("selection-drag"))
                    ResetSelectionDragState();
                Refresh();
                return;
            }
        }

        const auto navigationMode =
            viewport_navigation::ResolveViewer3DAction(
                event.MiddleDown() ? viewport_navigation::MouseButton::Middle
                                   : viewport_navigation::MouseButton::Left,
                event.ShiftDown()) == viewport_navigation::Viewer3DAction::Pan
                ? viewer3d::interaction::NavigationMode::Pan
                : viewer3d::interaction::NavigationMode::Orbit;
        BeginNavigation(navigationMode, event.GetPosition());
        m_controller.SetInteracting(true);
        m_runtimeState.BeginInteraction(std::chrono::steady_clock::now());
        m_navigationSession.ClearMoved();
        m_lastMousePos = event.GetPosition();
        SetFocus();
        if (!m_mouseCapture.TryAcquire("navigation")) {
            m_navigationSession.End();
            m_runtimeState.EndInteraction();
            m_controller.SetInteracting(false);
        }
    }
}

// Handles mouse button release
void Viewer3DPanel::OnMouseUp(wxMouseEvent &event) {
  viewer3d::diagnostics::Logf("Mouse interaction end pos=(%d,%d) leftUp=%d "
                              "middleUp=%d rightUp=%d dragged=%d",
                              event.GetX(), event.GetY(),
                              event.LeftUp() ? 1 : 0, event.MiddleUp() ? 1 : 0,
                              event.RightUp() ? 1 : 0,
                                m_navigationSession.HasMoved() ? 1 : 0);
    if (event.LeftUp() && m_linePointSelectionSession.ConsumeMouseUp()) {
        return;
    }
    if (m_continuousPlacementSession.IsActive() && event.LeftUp()) {
        const bool navigated = m_navigationSession.HasMoved();
        m_navigationSession.End();
        m_runtimeState.EndInteraction();
        m_controller.SetInteracting(false);
        m_controller.SetCameraMoving(false);
        m_mouseCapture.Release("placement-navigation");
        m_navigationSession.ClearMoved();
        if (navigated) {
            AlignContinuousElementToPointer(event.GetPosition());
        } else {
            UpdateContinuousPlacementPointer(event.GetPosition());
            ConfirmContinuousPlacement();
        }
        m_runtimeState.ForceHoverQuery();
        Refresh();
        return;
    }
  if (event.LeftUp() && m_rectSelecting) {
        m_mouseCapture.Release("rectangle-selection");
        ApplyRectangleSelection(m_rectSelectStart, m_rectSelectEnd);
        m_rectSelecting = false;
        m_navigationSession.Reset();
        m_runtimeState.TouchInteraction(std::chrono::steady_clock::now());
        m_runtimeState.ForceHoverQuery();
        Refresh();
        return;
    }

  if (event.LeftUp() && m_selectionDragActivation.IsArmed()) {
        m_mouseCapture.Release("selection-drag");
        UpdateSelectionDragPointer(event.GetPosition());
        if (m_selectionDragActivation.HasMoved()) {
            FinalizeSelectionDrag();
            m_navigationSession.MarkMoved();
        }
        ResetSelectionDragState(true);
        m_runtimeState.ForceHoverQuery();
        Refresh();
        if (m_navigationSession.HasMoved()) {
            m_navigationSession.ClearMoved();
            return;
        }
    }

  if (m_navigationSession.IsActive() && (event.LeftUp() || event.MiddleUp() || event.RightUp())) {
        m_navigationSession.End();
        m_runtimeState.EndInteraction();
        m_controller.SetInteracting(false);
        m_controller.SetCameraMoving(false);
        m_mouseCapture.Release("navigation");
        if (m_continuousPlacementSession.IsActive() && event.MiddleUp())
            AlignContinuousElementToPointer(event.GetPosition());
        m_runtimeState.ForceHoverQuery();
        Refresh();
    }

  if (event.LeftUp() && !m_navigationSession.HasMoved()) {
        m_runtimeState.ForceHoverQuery();
        const RenderSize renderSize = ResolveRenderSize(this);
        const int w = renderSize.width;
        const int h = renderSize.height;
        if (!renderSize.IsValid())
            return;
        if (!TryBindGlContextForInteraction("OnMouseUp"))
            return;
        std::string uuid;
        const wxPoint pickPos = ToFramebufferPoint(this, event.GetPosition());
        if (!m_measureState.enabled && SelectDimension3D(pickPos, event.ControlDown() || event.ShiftDown())) return;
        HoverTargetTable activeTable = ResolveActiveHoverTargetTable();
        if (IsCrossTableViewportActionsEnabled())
            activeTable = HoverTargetTable::Fixtures;
        HoverTargetTable pickedTable = activeTable;
    bool found =
        IsCrossTableViewportActionsEnabled()
            ? QueryHoverUuidAcrossTables(m_controller, pickPos.x, pickPos.y, w,
                                         h, uuid, pickedTable, true)
            : QueryHoverUuid(m_controller, activeTable, pickPos.x, pickPos.y, w,
                             h, uuid, true);
        ConfigManager& cfg = ConfigManager::Get();
        if (m_measureState.enabled) {
            if (!found) {
        found =
            IsCrossTableViewportActionsEnabled()
                ? QueryHoverUuidAcrossTables(m_controller, pickPos.x, pickPos.y,
                                             w, h, uuid, pickedTable, false)
                            : QueryHoverUuid(m_controller, activeTable, pickPos.x,
                                             pickPos.y, w, h, uuid, false);
            }
            if (found) {
                const auto worldPos = ResolveMeasureWorldFromUuid(pickedTable, uuid);
                if (worldPos) {
                    if (!m_measureState.hasAnchor || m_measureState.hasCommittedTarget) {
                        ResetMeasureState();
                        m_measureState.hasAnchor = true;
                        m_measureState.anchorUuid = uuid;
                        m_measureState.anchorWorld = *worldPos;
                        m_measureState.anchorMeasureWorld = *worldPos;
                    } else {
                        m_measureState.hasCommittedTarget = true;
                        m_measureState.committedTargetWorld = *worldPos;
                        m_measureState.committedTargetMeasureWorld = *worldPos;
                        if (m_measureState.mode == Viewer2DMeasureMode::EdgeToEdge) {
                            const auto anchorBounds = ResolveMeasureBoundsFromUuid(
                                pickedTable, m_measureState.anchorUuid);
              const auto targetBounds =
                  ResolveMeasureBoundsFromUuid(pickedTable, uuid);
                            if (anchorBounds && targetBounds) {
                const auto nearest =
                    ComputeNearestBoundsPoints(*anchorBounds, *targetBounds);
                                m_measureState.anchorMeasureWorld = nearest.first;
                                m_measureState.committedTargetMeasureWorld = nearest.second;
                            }
                        }
                    }
                    Refresh();
                }
            } else {
                ResetMeasureState();
                Refresh();
            }
            return;
        }
    if (found) {
            const bool additive = event.ShiftDown() || event.ControlDown();
            const bool addOnly = event.ControlDown();
            const HoverTableHighlights clickedSelection =
                viewer3d::interaction::BuildClickSelection(
                    cfg.GetScene(), uuid,
                    selection_movement_settings::LoadInteractiveTransformPolicy(cfg));
            HoverTableHighlights resolvedSelection;
      resolvedSelection.fixtures =
          viewer3d::interaction::ResolveClickedSelection(cfg.GetSelectedFixtures(),
                                  clickedSelection.fixtures, additive, addOnly);
      resolvedSelection.trusses =
          viewer3d::interaction::ResolveClickedSelection(cfg.GetSelectedTrusses(),
                                  clickedSelection.trusses, additive, addOnly);
      resolvedSelection.supports =
          viewer3d::interaction::ResolveClickedSelection(cfg.GetSelectedSupports(),
                                  clickedSelection.supports, additive, addOnly);
            resolvedSelection.sceneObjects = viewer3d::interaction::ResolveClickedSelection(
                cfg.GetSelectedSceneObjects(), clickedSelection.sceneObjects,
                additive, addOnly);
            const auto native = additive && IsCrossTableViewportActionsEnabled()
                ? cfg.GetSelectedDimensions() : std::vector<std::string>{};
            ApplyObjectSelectionToUi(resolvedSelection, this);
            if (!native.empty()) cfg.SetSelectedDimensions(native, true);
    } else {
            ClearAllObjectSelections();
        }
    }
    m_navigationSession.ClearMoved();
}

// Synchronizes the current hover highlight with the 3D controller and tables.
void Viewer3DPanel::SynchronizeHoverHighlight() {
    m_runtimeState.MarkHighlightChanged();
    wxLogDebug("Viewer3D hover highlight changed: uuid=%s revision=%llu",
               m_hoverUuid.c_str(),
               static_cast<unsigned long long>(
                   m_runtimeState.HighlightRevision()));
    m_controller.SetHighlightUuid(m_hoverUuid);

    const MvrScene& scene = ConfigManager::Get().GetScene();
    const HoverTableHighlights relatedHighlights =
        viewer3d::interaction::BuildHoverSelection(scene, m_hoverUuid);
    if (FixtureTablePanel::Instance()) {
        const std::string primaryUuid =
            scene.fixtures.find(m_hoverUuid) != scene.fixtures.end()
                ? std::string(m_hoverUuid)
                : std::string();
    FixtureTablePanel::Instance()->HighlightFixture(primaryUuid,
                                                    relatedHighlights.fixtures);
    }
    if (TrussTablePanel::Instance()) {
        const std::string primaryUuid =
            scene.trusses.find(m_hoverUuid) != scene.trusses.end()
                ? std::string(m_hoverUuid)
                : std::string();
    TrussTablePanel::Instance()->HighlightTruss(primaryUuid,
                                                relatedHighlights.trusses);
    }
    if (SupportTablePanel::Instance()) {
        const std::string primaryUuid =
            scene.supports.find(m_hoverUuid) != scene.supports.end()
                ? std::string(m_hoverUuid)
                : std::string();
    SupportTablePanel::Instance()->HighlightSupport(primaryUuid,
                                                relatedHighlights.supports);
    }
    if (SceneObjectTablePanel::Instance()) {
        const std::string primaryUuid =
            scene.sceneObjects.find(m_hoverUuid) != scene.sceneObjects.end()
                ? std::string(m_hoverUuid)
                : std::string();
        SceneObjectTablePanel::Instance()->HighlightObject(
            primaryUuid, relatedHighlights.sceneObjects);
    }
}


// Clears every object-selection store and synchronizes table and viewport highlights.
void Viewer3DPanel::ClearAllObjectSelections()
{
    ApplyObjectSelectionToUi({}, this);
}

// Returns the display key used to group trusses by model or source file.


// Builds truss UUIDs filtered by model-or-source-file key for selection
// workflows.


// Builds truss UUIDs filtered by position-name mapping criteria.


// Applies a truss selection to scene state, controller highlights, and table UI.


// Opens the right-click selection and render-style context menu.
void Viewer3DPanel::OnRightDown(wxMouseEvent &event) {
  SetFocus();
  m_contextClick.Begin(event.GetX(), event.GetY(), m_navigationSession.IsActive() ||
      m_rectSelecting || m_selectionDragActivation.IsArmed());
  if (!m_navigationSession.IsActive()) m_navigationSession.ClearMoved();
}

void Viewer3DPanel::OnRightUp(wxMouseEvent &event) {
  m_contextClick.Move(event.GetX(), event.GetY());
  const bool click = m_contextClick.Finish();
  if (m_linePointSelectionSession.IsActive()) { CancelLinePointSelection(); return; }
  if (m_continuousPlacementSession.IsActive()) { CancelContinuousPlacement(); return; }
  if (!click || m_navigationSession.IsActive() || m_rectSelecting ||
      m_selectionDragActivation.IsArmed() || !IsShownOnScreen()) return;
  const auto size = ResolveRenderSize(this);
  if (!size.IsValid()) return;
  std::string uuid;
  const auto table = ResolveActiveHoverTargetTable();
  if (TryBindGlContextForInteraction("OnRightUp")) {
    const auto point = ToFramebufferPoint(this, event.GetPosition());
    auto pickedTable = table;
    const bool found = IsCrossTableViewportActionsEnabled()
        ? QueryHoverUuidAcrossTables(m_controller, point.x, point.y, size.width,
                                     size.height, uuid, pickedTable, true)
        : QueryHoverUuid(m_controller, table, point.x, point.y, size.width,
                         size.height, uuid, true);
    if (!found) uuid.clear();
  }
  auto active = viewport_context::Kind::Empty;
  if (table == HoverTargetTable::Fixtures) active = viewport_context::Kind::Fixture;
  else if (table == HoverTargetTable::Trusses) active = viewport_context::Kind::Truss;
  gui::viewport::ShowContextMenu(*this, event.GetPosition(), uuid, active, true,
                                [this] { ExportCurrentViewToPng(); });
}

// Enables or disables Magnet snapping for 3D selection dragging.
void Viewer3DPanel::SetMagnetEnabled(bool enabled, bool persist) {
    m_magnetEnabled = enabled;
    m_selectionDragSession.ClearPendingSnap();
    if (!persist)
        return;
    ConfigManager::Get().SetValue(magnet_snap::kMagnetEnabledConfigKey,
                                  enabled ? "1" : "0");
    ConfigManager::Get().SaveUserConfig();
}

// Enables or disables left-click selection dragging in the 3D viewport.
void Viewer3DPanel::SetLeftDragSelectionMovementEnabled(bool enabled) {
    m_leftDragSelectionMovementEnabled = enabled;
}

// Enables or disables axis-constrained selection movement in the 3D viewport.
void Viewer3DPanel::SetAxisConstrainedMovementEnabled(bool enabled) {
    const bool wasEnabled = m_axisConstrainedMovementEnabled;
    m_axisConstrainedMovementEnabled = enabled;
    if (!enabled) {
        m_selectionDragSession.ClearAxis();
        m_continuousPlacementSession.ClearConstraintReferencePreservingAxisSwitch();
        m_continuousPlacementSession.SetAxisSwitchArmed(true);
        if (wasEnabled && m_continuousPlacementSession.IsActive()) {
            m_continuousPlacementSession.InvalidateView();
            if (m_hasLastMousePos)
                AlignContinuousElementToPointer(m_lastMousePos);
            PresentInteractiveTransformFrame();
        }
    }
}

// Sets whether axis-constrained viewport transforms use world or local axes.
void Viewer3DPanel::SetTransformSpace(transform_space::TransformSpace space) {
    m_transformSpace = space;
}

// Starts a two-click endpoint selection constrained to a 3D hang line.
void Viewer3DPanel::BeginLinePointSelection(
    const std::array<float, 3> &lineStart,
    const std::array<float, 3> &lineEnd,
    LinePointSelectionCallback callback) {
    m_linePointSelectionSession.Begin(lineStart, lineEnd);
    m_linePointSelectionCallback = std::move(callback);
    SetFocus();
    const wxPoint livePos = ScreenToClient(wxGetMousePosition());
    if (GetClientRect().Contains(livePos))
        m_linePointSelectionSession.SetPreview(ProjectMouseOntoLine(livePos));
    else if (m_hasLastMousePos)
        m_linePointSelectionSession.SetPreview(ProjectMouseOntoLine(m_lastMousePos));
    Refresh();
}

// Returns fixture half-extents projected onto a scene-space line.
std::vector<float> Viewer3DPanel::GetFixtureHalfExtentsMm(
    const std::vector<std::string> &fixtureUuids,
    const std::array<float, 3> &lineStartMm,
    const std::array<float, 3> &lineEndMm) const {
    std::array<float, 3> direction{};
    float length = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        direction[axis] = lineEndMm[axis] - lineStartMm[axis];
        length += direction[axis] * direction[axis];
    }
    length = std::sqrt(length);
    std::vector<float> extents;
    if (length <= 1e-3f)
        return extents;
    for (float &value : direction)
        value /= length;
    const ISelectionContext &selectionContext = m_controller;
    for (const std::string &uuid : fixtureUuids) {
        const auto *bounds = selectionContext.FindFixtureBounds(uuid);
        if (!bounds)
            return {};
        float projectedMeters = 0.0f;
        for (int axis = 0; axis < 3; ++axis)
            projectedMeters += std::fabs(direction[axis]) *
                (bounds->max[axis] - bounds->min[axis]) * 0.5f;
        extents.push_back(projectedMeters * 1000.0f);
    }
    return extents;
}

// Projects the pointer onto the visible screen projection of the 3D hang line.
std::optional<std::array<float, 3>>
Viewer3DPanel::ProjectMouseOntoLine(const wxPoint &mousePos) {
    const RenderSize renderSize = ResolveRenderSize(this);
    if (!renderSize.IsValid() ||
        !TryBindGlContextForInteraction("line point selection"))
        return std::nullopt;
    ApplyCameraMatrices(renderSize);
    const wxPoint pointer = ToFramebufferPoint(this, mousePos);
    const float pointerX = static_cast<float>(pointer.x);
    const float pointerY = static_cast<float>(renderSize.height - pointer.y);
    return viewer_common::ProjectPointerOntoPerspectiveLine(
        m_linePointSelectionSession.Start(), m_linePointSelectionSession.End(),
        {pointerX, pointerY}, [](const std::array<float, 3> &world) {
            return ProjectWorldToFramebuffer(world);
        });
}

// Cancels the active 3D hang-line endpoint selection.
void Viewer3DPanel::CancelLinePointSelection() {
    if (!m_linePointSelectionSession.IsActive())
        return;
    auto callback = std::move(m_linePointSelectionCallback);
    m_linePointSelectionSession.Cancel();
    Refresh();
    if (callback)
        callback(std::nullopt, std::nullopt);
}

// Resets interaction state after wxWidgets reports lost mouse capture.
void Viewer3DPanel::OnCaptureLost(wxMouseCaptureLostEvent &WXUNUSED(event)) {
    m_mouseCapture.AbandonOnLoss("active-gesture");
    if (m_continuousPlacementSession.IsActive())
        CancelContinuousPlacement();
    if (!m_selectionPreview.Empty())
        CancelSelectionPreview();
    FinishInteractiveTransformPresentation();
    m_navigationSession.Reset();
    m_contextClick.Cancel();
    m_runtimeState.EndInteraction();
    m_controller.SetInteracting(false);
    m_controller.SetCameraMoving(false);
    m_rectSelecting = false;
    m_rectSelectionAcrossAllTables = false;
    ResetSelectionDragState();
}

// Applies rectangle selection to the active or combined object tables.
void Viewer3DPanel::ApplyRectangleSelection(const wxPoint& start,
                                            const wxPoint& end)
{
    const RenderSize renderSize = ResolveRenderSize(this);
    const int w = renderSize.width;
    const int h = renderSize.height;
    if (w <= 0 || h <= 0) {
        return;
    }
    if (!TryBindGlContextForInteraction("ApplyRectangleSelection"))
        return;

    ConfigManager& cfg = ConfigManager::Get();
    const wxPoint pickStart = ToFramebufferPoint(this, start);
    const wxPoint pickEnd = ToFramebufferPoint(this, end);
  if (m_rectSelectionAcrossAllTables) {
        HoverTableHighlights selection = BuildCurrentSelectionHighlights(cfg);
        selection.fixtures = viewer3d::interaction::AddSelectionUuids(
        selection.fixtures,
        m_controller.GetFixturesInScreenRect(pickStart.x, pickStart.y,
                                             pickEnd.x, pickEnd.y, w, h));
        selection.trusses = viewer3d::interaction::AddSelectionUuids(
        selection.trusses,
        m_controller.GetTrussesInScreenRect(pickStart.x, pickStart.y, pickEnd.x,
                                   pickEnd.y, w, h));
        selection.sceneObjects = viewer3d::interaction::AddSelectionUuids(
        selection.sceneObjects,
        m_controller.GetSceneObjectsInScreenRect(pickStart.x, pickStart.y,
                                                 pickEnd.x, pickEnd.y, w, h));
        ApplyObjectSelectionToUi(selection, this);
        return;
    }

  if (FixtureTablePanel::Instance() &&
      FixtureTablePanel::Instance()->IsActivePage()) {
        HoverTableHighlights selection = BuildCurrentSelectionHighlights(cfg);
        selection.fixtures = viewer3d::interaction::AddSelectionUuids(
        selection.fixtures,
        m_controller.GetFixturesInScreenRect(pickStart.x, pickStart.y,
                                             pickEnd.x, pickEnd.y, w, h));
        ApplyObjectSelectionToUi(selection, this);
  } else if (TrussTablePanel::Instance() &&
             TrussTablePanel::Instance()->IsActivePage()) {
        HoverTableHighlights selection = BuildCurrentSelectionHighlights(cfg);
        selection.trusses = viewer3d::interaction::AddSelectionUuids(
        selection.trusses,
        m_controller.GetTrussesInScreenRect(pickStart.x, pickStart.y, pickEnd.x,
                                   pickEnd.y, w, h));
        ApplyObjectSelectionToUi(selection, this);
  } else if (ResolveActiveHoverTargetTable() == HoverTargetTable::SceneObjects) {
        HoverTableHighlights selection = BuildCurrentSelectionHighlights(cfg);
        selection.sceneObjects = viewer3d::interaction::AddSelectionUuids(
        selection.sceneObjects,
        m_controller.GetSceneObjectsInScreenRect(pickStart.x, pickStart.y,
                                                 pickEnd.x, pickEnd.y, w, h,
                                                 gui::SceneEntityTable::ActiveSceneObjectScope()));
        ApplyObjectSelectionToUi(selection, this);
    }
}

// Draws the current screen-space selection rectangle overlay.
void Viewer3DPanel::DrawSelectionRectangle(int width, int height) {
    int left = std::min(m_rectSelectStart.x, m_rectSelectEnd.x);
    int right = std::max(m_rectSelectStart.x, m_rectSelectEnd.x);
    int top = std::min(m_rectSelectStart.y, m_rectSelectEnd.y);
    int bottom = std::max(m_rectSelectStart.y, m_rectSelectEnd.y);
    const wxPoint physicalTopLeft = ToFramebufferPoint(this, wxPoint(left, top));
    const wxPoint physicalBottomRight =
        ToFramebufferPoint(this, wxPoint(right, bottom));

    float glLeft = static_cast<float>(physicalTopLeft.x);
    float glRight = static_cast<float>(physicalBottomRight.x);
    float glBottom = static_cast<float>(height - physicalBottomRight.y);
    float glTop = static_cast<float>(height - physicalTopLeft.y);

    GLboolean depthEnabled = glIsEnabled(GL_DEPTH_TEST);
    if (depthEnabled)
        glDisable(GL_DEPTH_TEST);

    GLboolean stippleEnabled = glIsEnabled(GL_LINE_STIPPLE);
    glEnable(GL_LINE_STIPPLE);
    glLineStipple(1, 0x00FF);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
  glOrtho(0.0f, static_cast<float>(width), 0.0f, static_cast<float>(height),
          -1.0f, 1.0f);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor3f(1.0f, 1.0f, 1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(glLeft, glBottom);
    glVertex2f(glRight, glBottom);
    glVertex2f(glRight, glTop);
    glVertex2f(glLeft, glTop);
    glEnd();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    if (!stippleEnabled)
        glDisable(GL_LINE_STIPPLE);
    if (depthEnabled)
        glEnable(GL_DEPTH_TEST);
}

// Clears all transient selection-drag state.
void Viewer3DPanel::ResetSelectionDragState(bool completed) {
    FinishInteractiveTransformPresentation();
    m_selectionDragActivation.Reset();
    if (completed)
        m_selectionDragSession.Complete();
    else
        m_selectionDragSession.Cancel();
    m_continuousPlacementSession.ClearConstraintReference();
    if (MainWindow::Instance())
        MainWindow::Instance()->ClearHighlightedWorldPositionInStatusBar();
}

// Computes the world-space center for the active selection drag target.
std::array<float, 3> Viewer3DPanel::ComputeSelectionCenterMeters(
    const std::vector<std::string> &uuids, HoverTargetTable target) const {
    std::array<float, 3> center{0.0f, 0.0f, 0.0f};
    if (uuids.empty())
        return center;

    const auto& scene = ConfigManager::Get().GetScene();
    size_t count = 0;
    auto accumulateCenter = [&](const auto& items) {
        for (const std::string& uuid : uuids) {
            auto it = items.find(uuid);
            if (it == items.end())
                continue;
            center[0] += it->second.transform.o[0] / 1000.0f;
            center[1] += it->second.transform.o[1] / 1000.0f;
            center[2] += it->second.transform.o[2] / 1000.0f;
            ++count;
        }
    };

    if (target == HoverTargetTable::Fixtures)
        accumulateCenter(scene.fixtures);
    else if (target == HoverTargetTable::Trusses)
        accumulateCenter(scene.trusses);
    else if (target == HoverTargetTable::SceneObjects)
        accumulateCenter(scene.sceneObjects);

    if (count == 0)
        return {0.0f, 0.0f, 0.0f};
    center[0] /= static_cast<float>(count);
    center[1] /= static_cast<float>(count);
    center[2] /= static_cast<float>(count);
    return center;
}

std::optional<std::string> Viewer3DPanel::PickPatchFixture(const wxPoint &point) {
  if (m_modalDialogActive || IsMeasureToolEnabled() || IsContinuousPlacementActive() ||
      m_linePointSelectionSession.IsActive()) return {};
  const auto size = ResolveRenderSize(this);
  if (!size.IsValid() || !TryBindGlContextForInteraction("Patch")) return {};
  const auto pixel = ToFramebufferPoint(this, point);
  std::string uuid;
  if (!QueryDragLabelUuid(m_controller, HoverTargetTable::Fixtures, pixel.x, pixel.y,
                          size.width, size.height, uuid)) return {};
  return uuid;
}

// Prepares a selection drag when the cursor starts on a draggable label.
bool Viewer3DPanel::PrepareSelectionDrag(const wxPoint &mousePos) {
  viewer3d::diagnostics::Logf("Selection dragging prepare pos=(%d,%d)",
                              mousePos.x, mousePos.y);
    const RenderSize renderSize = ResolveRenderSize(this);
    if (!renderSize.IsValid())
        return false;
    if (!TryBindGlContextForInteraction("PrepareSelectionDrag"))
        return false;
    const wxPoint pickPos = ToFramebufferPoint(this, mousePos);
    const HoverTargetTable target = ResolveActiveHoverTargetTable();
    if (target == HoverTargetTable::None)
        return false;

    std::string uuid;
    if (!QueryDragLabelUuid(m_controller, target, pickPos.x, pickPos.y,
                            renderSize.width, renderSize.height, uuid)) {
    viewer3d::diagnostics::Log(
        "Selection dragging prepare found no draggable label.");
        return false;
    }

    ConfigManager& cfg = ConfigManager::Get();
    std::vector<std::string> selection;
    if (target == HoverTargetTable::Fixtures)
        selection = cfg.GetSelectedFixtures();
    else if (target == HoverTargetTable::Trusses)
        selection = cfg.GetSelectedTrusses();
    else if (target == HoverTargetTable::SceneObjects)
        selection = cfg.GetSelectedSceneObjects();
  const auto hitSelectionIt =
      std::find(selection.begin(), selection.end(), uuid);
    const bool dragCurrentSelection = hitSelectionIt != selection.end();
    const std::vector<std::string> activeUuids =
        selection.size() > 1 || dragCurrentSelection
            ? selection
            : std::vector<std::string>{uuid};
    scene_grouping::ObjectSelection dragSelection;
    if (dragCurrentSelection) {
        dragSelection.fixtures = cfg.GetSelectedFixtures();
        dragSelection.trusses = cfg.GetSelectedTrusses();
        dragSelection.sceneObjects = cfg.GetSelectedSceneObjects();
    } else {
        if (target == HoverTargetTable::Fixtures)
            dragSelection.fixtures = {uuid};
        else if (target == HoverTargetTable::Trusses)
            dragSelection.trusses = {uuid};
        else if (target == HoverTargetTable::SceneObjects)
            dragSelection.sceneObjects = {uuid};
    }

    const auto dragTargets = scene_grouping::BuildInteractiveTransformTargets(
        cfg.GetScene(), dragSelection,
        selection_movement_settings::LoadInteractiveTransformPolicy(cfg));
    if (!cfg.CanTransformSceneTargets(dragTargets, true))
        return false;
    std::array<float, 3> anchorMeters{0.0f, 0.0f, 0.0f};
    for (const auto &dragTarget : dragTargets) {
        const Matrix transform = scene_grouping::GetTargetWorldTransform(cfg.GetScene(), dragTarget);
        anchorMeters[0] += transform.o[0] / 1000.0f;
        anchorMeters[1] += transform.o[1] / 1000.0f;
        anchorMeters[2] += transform.o[2] / 1000.0f;
    }
    for (float &component : anchorMeters)
        component /= static_cast<float>(dragTargets.size());
    m_selectionDragSession.BeginWithActiveUuids(
        dragSelection, activeUuids, target, anchorMeters);
    m_hasHover = true;
    m_hoverUuid = uuid;
    m_hoverText.clear();
    SynchronizeHoverHighlight();

    m_selectionDragActivation.Arm(std::chrono::steady_clock::now());
    viewer3d::diagnostics::Logf("Selection dragging prepared target=%d count=%zu",
                              static_cast<int>(target),
                              m_selectionDragSession.Uuids().size());
    return true;
}

// Returns the active world-space vector for a selection drag axis.
std::array<float, 3> Viewer3DPanel::GetSelectionDragAxisVector(
    viewer3d::SelectionDragAxis axis) const {
    const auto worldAxis = AxisVectorFromSelectionDragAxis(axis);
    const auto constrain = [this](const auto &direction) {
      return m_continuousPlacementSession.IsActive() || !viewer3d::PlaneConstraint(m_movementAxes) ? direction :
          viewer3d::ProjectDragAxisToPlane(direction,m_sceneWorkPlane);
    };
    if (viewer3d::SingleAxis(m_movementAxes) && !m_continuousPlacementSession.IsActive())
        return viewer3d::ConstrainDelta(worldAxis, m_movementAxes);
    if (m_transformSpace != transform_space::TransformSpace::Local ||
      axis == viewer3d::SelectionDragAxis::None ||
      m_selectionDragSession.Uuids().empty()) {
        return constrain(worldAxis);
    }
    const auto &cfg = ConfigManager::Get();
    const auto &dragSelection = m_selectionDragSession.Selection();
    std::vector<scene_grouping::SceneTransformTarget> resolved;
    const auto *targets = &m_activeTransformTargets;
    if (m_activeTransformRevision != cfg.GetRenderRevision() ||
        !dragSelection.supports.empty() || m_continuousPlacementSession.IsBatchActive()) {
        const scene_grouping::ObjectSelection selection{
            .fixtures = dragSelection.fixtures, .trusses = dragSelection.trusses,
            .sceneObjects = dragSelection.sceneObjects};
        resolved = scene_grouping::BuildInteractiveTransformTargets(
            cfg.GetScene(), selection,
            selection_movement_settings::LoadInteractiveTransformPolicy(cfg));
        targets = &resolved;
    }
    if (targets->empty())
        return constrain(worldAxis);
    const Matrix transform = scene_grouping::GetTargetWorldTransform(
        cfg.GetScene(), targets->front());
    return constrain(transform_space::TransformDirection(
        transform_space::ExtractOrientation(transform), worldAxis));
}

// Reuses the camera matrices across pointer samples with the same framebuffer.
bool Viewer3DPanel::PrepareTransformProjection(const RenderSize &renderSize) {
    if (!renderSize.IsValid())
        return false;
    const std::array<double, 6> camera{
        m_camera.GetYaw(), m_camera.GetPitch(), m_camera.GetDistance(),
        m_camera.GetTargetX(), m_camera.GetTargetY(), m_camera.GetTargetZ()};
    const double scale = std::max(1.0, static_cast<double>(GetContentScaleFactor()));
    if (m_transformProjectionCamera == camera &&
        m_transformProjection.viewport[2] == renderSize.width &&
        m_transformProjection.viewport[3] == renderSize.height &&
        m_transformProjection.contentScale == scale) {
        return true;
    }
    if (!TryBindGlContextForInteraction("object transform projection"))
        return false;
    ApplyCameraMatrices(renderSize);
    glGetDoublev(GL_MODELVIEW_MATRIX, m_transformProjection.modelView.data());
    glGetDoublev(GL_PROJECTION_MATRIX, m_transformProjection.projection.data());
    glGetIntegerv(GL_VIEWPORT, m_transformProjection.viewport.data());
    m_transformProjection.contentScale = scale;
    m_transformProjectionCamera = camera;
    return true;
}

// Projects the active drag axes into screen space for axis-constrained
// dragging.
std::array<viewer3d::ProjectedAxis, 3>
Viewer3DPanel::BuildProjectedDragAxes(
    const RenderSize &renderSize,
    const std::array<float, 3> &anchorMeters) const {
    std::array<viewer3d::ProjectedAxis, 3> axes{};
    if (!renderSize.IsValid())
        return axes;

    const auto *modelview = m_transformProjection.modelView.data();
    const auto *projection = m_transformProjection.projection.data();
    const auto *viewport = m_transformProjection.viewport.data();

    GLdouble originX = 0.0;
    GLdouble originY = 0.0;
    GLdouble originZ = 0.0;
    if (gluProject(anchorMeters[0], anchorMeters[1], anchorMeters[2], modelview, projection,
                 viewport, &originX, &originY, &originZ) != GL_TRUE) {
        return axes;
    }

    const std::array<std::array<float, 3>, 3> axisWorldVectors{{
        GetSelectionDragAxisVector(viewer3d::SelectionDragAxis::X),
        GetSelectionDragAxisVector(viewer3d::SelectionDragAxis::Y),
        GetSelectionDragAxisVector(viewer3d::SelectionDragAxis::Z),
    }};

    for (size_t i = 0; i < axisWorldVectors.size(); ++i) {
        GLdouble tipX = 0.0;
        GLdouble tipY = 0.0;
        GLdouble tipZ = 0.0;
        const auto& worldAxis = axisWorldVectors[i];
        if (gluProject(anchorMeters[0] + worldAxis[0],
                       anchorMeters[1] + worldAxis[1],
                       anchorMeters[2] + worldAxis[2], modelview,
                       projection, viewport, &tipX, &tipY, &tipZ) != GL_TRUE) {
            continue;
        }

        auto& projectedAxis = axes[i];
        projectedAxis.screenDx = tipX - originX;
        projectedAxis.screenDy = tipY - originY;
        projectedAxis.pixelsPerMeter =
            std::sqrt(projectedAxis.screenDx * projectedAxis.screenDx +
                      projectedAxis.screenDy * projectedAxis.screenDy);
        projectedAxis.valid = projectedAxis.pixelsPerMeter > 1e-4;
    }

    const auto strongestAxis = std::max_element(
        axes.begin(), axes.end(),
        [](const viewer3d::ProjectedAxis &left,
           const viewer3d::ProjectedAxis &right) {
            return left.pixelsPerMeter < right.pixelsPerMeter;
        });
    if (strongestAxis != axes.end() && strongestAxis->pixelsPerMeter > 0.0) {
        const double minimumUsableProjection =
            strongestAxis->pixelsPerMeter * 0.05;
        for (auto &axis : axes) {
            if (axis.pixelsPerMeter < minimumUsableProjection)
                axis.valid = false;
        }
    }

    return axes;
}

// Returns the unsnapped anchor used by all pointer-movement geometry.
std::array<float, 3> Viewer3DPanel::CurrentRawSelectionDragAnchor() const {
    if (!m_selectionDragSession.PendingSnap())
        return m_selectionDragSession.AnchorMeters();
    return continuous_placement::RawAnchorFromPreview(
        m_selectionDragSession.AnchorMeters(), m_selectionDragSession.PendingSnap()->translationDeltaMm);
}

// Projects the mouse position onto the active selection drag view plane.
std::optional<std::array<float, 3>>
Viewer3DPanel::ProjectMouseToSelectionDragViewPlane(
    const wxPoint &mousePos, const RenderSize &renderSize,
    const std::array<float, 3> &planePointMeters) const {
    if (!renderSize.IsValid())
        return std::nullopt;

    const auto *modelview = m_transformProjection.modelView.data();
    const auto *projection = m_transformProjection.projection.data();
    const auto *viewport = m_transformProjection.viewport.data();

  const auto framebufferPos =
      TryToFramebufferPoint(const_cast<Viewer3DPanel *>(this), mousePos);
    if (!framebufferPos)
        return std::nullopt;
    const double winX = static_cast<double>(framebufferPos->x);
    const double winY = static_cast<double>(renderSize.height - framebufferPos->y);

    auto unproject = [&](double x, double y, double z) {
        std::array<double, 3> point{0.0, 0.0, 0.0};
        if (gluUnProject(x, y, z, modelview, projection, viewport, &point[0],
                         &point[1], &point[2]) != GL_TRUE) {
            point = {std::numeric_limits<double>::quiet_NaN(),
                     std::numeric_limits<double>::quiet_NaN(),
                     std::numeric_limits<double>::quiet_NaN()};
        }
        return point;
    };

    const auto nearPoint = unproject(winX, winY, 0.0);
    const auto farPoint = unproject(winX, winY, 1.0);
    const auto centerNear = unproject(viewport[0] + viewport[2] * 0.5,
                                      viewport[1] + viewport[3] * 0.5, 0.0);
    const auto centerFar = unproject(viewport[0] + viewport[2] * 0.5,
                                     viewport[1] + viewport[3] * 0.5, 1.0);
  for (double value :
       {nearPoint[0], nearPoint[1], nearPoint[2], farPoint[0], farPoint[1],
        farPoint[2], centerNear[0], centerNear[1], centerNear[2], centerFar[0],
        centerFar[1], centerFar[2]}) {
        if (!std::isfinite(value))
            return std::nullopt;
    }

    const std::array<double, 3> rayDir{farPoint[0] - nearPoint[0],
                                      farPoint[1] - nearPoint[1],
                                      farPoint[2] - nearPoint[2]};
    std::array<double, 3> planeNormal{centerFar[0] - centerNear[0],
                                           centerFar[1] - centerNear[1],
                                           centerFar[2] - centerNear[2]};
    if (!m_continuousPlacementSession.IsActive() && viewer3d::PlaneConstraint(m_movementAxes))
        planeNormal = viewer3d::WorkPlaneNormal(m_sceneWorkPlane);
  const std::array<double, 3> planePoint{planePointMeters[0],
                                         planePointMeters[1],
                                         planePointMeters[2]};
    const auto intersection = viewer3d::IntersectRayWithPlane(
        nearPoint, rayDir, planePoint, planeNormal);
    if (!intersection)
        return std::nullopt;
  return std::array<float, 3>{static_cast<float>((*intersection)[0]),
                              static_cast<float>((*intersection)[1]),
                              static_cast<float>((*intersection)[2])};
}

// Builds a Magnet snap source for the active single-object 3D drag.
std::optional<magnet_snap::SnapSource>
Viewer3DPanel::BuildActiveMagnetSource() const {
    if (!m_magnetEnabled || m_measureState.enabled)
        return std::nullopt;
    const auto &selection = m_selectionDragSession.Selection();
    if (!selection.trusses.empty() && selection.sceneObjects.empty()) {
        const auto &cfg = ConfigManager::Get();
        std::vector<scene_grouping::SceneTransformTarget> resolved;
        const auto *targets = &m_activeTransformTargets;
        if (m_activeTransformRevision != cfg.GetRenderRevision() ||
            !selection.supports.empty() || m_continuousPlacementSession.IsBatchActive()) {
            const scene_grouping::ObjectSelection snapSelection{
                .fixtures = selection.fixtures, .trusses = selection.trusses};
            resolved = scene_grouping::BuildInteractiveTransformTargets(
                cfg.GetScene(), snapSelection,
                selection_movement_settings::LoadInteractiveTransformPolicy(cfg));
            targets = &resolved;
        }
        if (!m_continuousPlacementSession.IsActive() && targets->size() == 1 &&
          targets->front().type == MvrNodeType::GroupObject)
            return magnet_snap::SnapSource{magnet_snap::ObjectType::TrussGroup,
                                           targets->front().uuid};
        if (selection.trusses.size() == 1 && selection.fixtures.empty())
            return magnet_snap::SnapSource{magnet_snap::ObjectType::Truss,
                                           selection.trusses.front()};
    }
    if (selection.fixtures.size() == 1 && selection.trusses.empty() &&
        selection.sceneObjects.empty())
        return magnet_snap::SnapSource{magnet_snap::ObjectType::Fixture,
                                       selection.fixtures.front()};
    if (selection.sceneObjects.size() == 1 && selection.fixtures.empty() &&
        selection.trusses.empty())
        return magnet_snap::SnapSource{magnet_snap::ObjectType::SceneObject,
                                       selection.sceneObjects.front()};
    return std::nullopt;
}

// Builds camera-weighted Magnet settings for the active 3D view.
magnet_snap::SnapSettings Viewer3DPanel::BuildActiveMagnetSettings(
    const magnet_snap::SnapSource &source) const {
    magnet_snap::SnapSettings settings;
    settings.candidateResolver = &m_trussCandidateResolver;
    settings.pathResolver = &m_trussAttachmentPathResolver;
  settings.fixtureTargetCache = &m_fixtureMagnetTargets;
    const auto &config = ConfigManager::Get();
    settings.renderRevision = config.GetRenderRevision();
    if (config.HasSceneAccessFilters())
        settings.canAttachTo = [&access = config.GetSceneAccessIndex()](
            MvrNodeType type, const std::string &uuid) { return access.CanAttachTo(type, uuid); };
    settings.thresholdMm = source.type == magnet_snap::ObjectType::Fixture
                               ? magnet_snap::kDefaultSnapDistanceMm * 2.0f
                               : magnet_snap::kDefaultSnapDistanceMm;

    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kMinimumViewAxisWeight = 0.2f;
    const float yawRad = m_camera.GetYaw() * kPi / 180.0f;
    const float pitchRad = m_camera.GetPitch() * kPi / 180.0f;
    const std::array<float, 3> forward = {
        -std::cos(pitchRad) * std::sin(yawRad),
        std::cos(pitchRad) * std::cos(yawRad),
        -std::sin(pitchRad),
    };
    for (int axis = 0; axis < 3; ++axis)
    settings.axisWeights[axis] =
        std::max(kMinimumViewAxisWeight, 1.0f - std::fabs(forward[axis]));
    if (source.type == magnet_snap::ObjectType::Fixture ||
        source.type == magnet_snap::ObjectType::Truss ||
        source.type == magnet_snap::ObjectType::TrussGroup) {
        if (source.type == magnet_snap::ObjectType::Fixture)
            settings.fixturePathProjection = m_transformProjection;
        else
            settings.trussProjection = m_transformProjection;
    }
    return settings;
}

// Finds the current Magnet snap candidate for the active 3D drag.
std::optional<magnet_snap::SnapResult>
Viewer3DPanel::FindActiveMagnetSnap() const {
    auto source = BuildActiveMagnetSource();
    if (!source)
        return std::nullopt;
    auto snap = magnet_snap::FindSnap(ConfigManager::Get().GetScene(), *source,
                                      BuildActiveMagnetSettings(*source));
    if (snap && !m_continuousPlacementSession.IsActive() && m_movementAxes)
        for (unsigned i = 0; i < 3; ++i)
            if (!(m_movementAxes & (1u << i)) && std::abs(snap->translationDeltaMm[i]) > 0.001)
                return std::nullopt;
    return snap;
}

// Restores the raw mouse-following transform before applying the next 3D drag delta.
std::optional<magnet_snap::SnapResult> Viewer3DPanel::RestorePendingMagnetSnapPreview()
{
    if (!m_selectionDragSession.PendingSnap())
        return std::nullopt;
    magnet_snap::SnapResult previous = *m_selectionDragSession.PendingSnap();
    magnet_snap::SnapResult inverse = previous;
    for (float& component : inverse.translationDeltaMm)
        component = -component;
    ConfigManager& cfg = ConfigManager::Get();
    magnet_snap::ApplySnapTransform(
        cfg.GetScene(), inverse,
        m_continuousPlacementSession.IsActive() ? scene_grouping::InteractiveTransformPolicy{false, false, false, false}
        : selection_movement_settings::LoadInteractiveTransformPolicy(cfg));
    m_selectionDragSession.ApplyAnchorDelta(
        {inverse.translationDeltaMm[0] / 1000.0f,
         inverse.translationDeltaMm[1] / 1000.0f,
         inverse.translationDeltaMm[2] / 1000.0f});
    m_selectionDragSession.ClearPendingSnap();
    return previous;
}

bool Viewer3DPanel::CanCommitActiveMagnetSnap() const {
    const auto &cfg = ConfigManager::Get();
    return !m_selectionDragSession.PendingSnap() || magnet_snap::CanCommitSnap(
        cfg.GetScene(), *m_selectionDragSession.PendingSnap(), [&](MvrNodeType type, const std::string &uuid) {
          return !cfg.HasSceneAccessFilters() || cfg.GetSceneAccessIndex().CanAttachTo(type, uuid);
        });
}

// Commits deferred Magnet grouping after a successful 3D snap.
void Viewer3DPanel::CommitActiveMagnetSnap() {
    ConfigManager& cfg = ConfigManager::Get();
    const auto canAttach = [&](MvrNodeType type, const std::string &uuid) {
      return !cfg.HasSceneAccessFilters() || cfg.GetSceneAccessIndex().CanAttachTo(type, uuid);
    };
    if (!m_selectionDragSession.PendingSnap() || !m_selectionDragSession.PendingSnap()->needsGrouping)
        return;
    magnet_snap::ApplyCommittedSnapGrouping(cfg.GetScene(), *m_selectionDragSession.PendingSnap(), canAttach);
}

bool Viewer3DPanel::CanMoveDragSelection() const {
    const auto &cfg = ConfigManager::Get();
    if (!cfg.HasSceneAccessFilters())
        return true;
    if (!m_activeTransformTargets.empty() && m_activeTransformRevision == cfg.GetRenderRevision())
        return cfg.CanTransformSceneTargets(m_activeTransformTargets, true);
    const auto policy = m_continuousPlacementSession.IsActive()
        ? scene_grouping::InteractiveTransformPolicy{false, false, false, false}
        : selection_movement_settings::LoadInteractiveTransformPolicy(cfg);
    return cfg.CanTransformSceneTargets(scene_grouping::BuildInteractiveTransformTargets(
        cfg.GetScene(), m_selectionDragSession.Selection(), policy), true);
}

// Applies a world-space delta to every object in the active selection drag.
bool Viewer3DPanel::ApplySelectionDragDelta(
    const std::array<float, 3> &deltaMeters, bool realign) {
    performance::Scope transformMetric(performance::Work::PlacementTransform, performance::PlacementEnabled());
    if (!std::isfinite(deltaMeters[0]) || !std::isfinite(deltaMeters[1]) ||
        !std::isfinite(deltaMeters[2])) {
    viewer3d::diagnostics::Log(
        "Selection dragging ignored non-finite world delta.");
        wxASSERT_MSG(false, "Non-finite selection drag delta.");
        return false;
    }
    viewer3d::diagnostics::Logf("Selection dragging delta=(%.5f, %.5f, %.5f)",
                                deltaMeters[0], deltaMeters[1], deltaMeters[2]);
    const float dxMm = deltaMeters[0] * 1000.0f;
    const float dyMm = deltaMeters[1] * 1000.0f;
    const float dzMm = deltaMeters[2] * 1000.0f;
    ConfigManager& cfg = ConfigManager::Get();
    const bool hasTranslation =
        dxMm != 0.0f || dyMm != 0.0f || dzMm != 0.0f;
    if (!hasTranslation && !realign)
        return false;
    auto policy = selection_movement_settings::LoadInteractiveTransformPolicy(cfg);
    if (m_continuousPlacementSession.IsActive())
        policy = scene_grouping::InteractiveTransformPolicy{false, false, false,
                                                             false};
    const auto resolveTargets = [&] {
        const auto &dragSelection = m_selectionDragSession.Selection();
        const scene_grouping::ObjectSelection selection{
            .fixtures = dragSelection.fixtures, .trusses = dragSelection.trusses,
            .supports = dragSelection.supports, .sceneObjects = dragSelection.sceneObjects};
        return scene_grouping::BuildInteractiveTransformTargets(cfg.GetScene(), selection, policy);
    };
    if (!CanMoveDragSelection())
        return false;
    const bool placement = m_continuousPlacementSession.IsActive();
    if (!placement) {
      if (m_selectionPreview.Empty()) {
        cfg.OwnScenePreview(this, [this] { CancelSelectionPreview(); });
        m_selectionPreviewEpoch = cfg.GetSceneEpoch();
        m_selectionPreviewRevision = cfg.GetRenderRevision();
      } else if (m_selectionPreviewEpoch != cfg.GetSceneEpoch() ||
                 m_selectionPreviewRevision != cfg.GetRenderRevision() ||
                 !m_selectionPreview.StillOwned(cfg.GetScene())) {
        CancelSelectionPreview();
        return false;
      }
    }
    const auto previousSnap = RestorePendingMagnetSnapPreview();
    const auto revision = cfg.GetRenderRevision();
    if (m_activeTransformTargets.empty() || m_activeTransformRevision != revision) {
        m_activeTransformTargets = resolveTargets();
        m_activeTransformRevision = revision;
    }
    if (!placement)
      m_selectionPreview.Capture(cfg.GetScene(), m_activeTransformTargets);
    if (hasTranslation) {
        scene_grouping::TranslateTargets(cfg.GetScene(), m_activeTransformTargets,
                                         {dxMm, dyMm, dzMm});
    }
    if (!m_continuousPlacementSession.IsBatchActive()) {
      if (auto snap = FindActiveMagnetSnap()) {
        if (!placement) {
          const auto target = magnet_snap::ResolveSnapTransformTarget(cfg.GetScene(), *snap, policy);
          m_selectionPreview.Capture(cfg.GetScene(), std::span(&target, 1));
        }
        magnet_snap::ApplySnapTransform(cfg.GetScene(), *snap, policy);
        m_selectionDragSession.SetPendingSnap(*snap);
        m_selectionDragSession.ApplyAnchorDelta(
            {snap->translationDeltaMm[0] / 1000.0f,
             snap->translationDeltaMm[1] / 1000.0f,
             snap->translationDeltaMm[2] / 1000.0f});
      } else if (previousSnap) {
        const auto target = magnet_snap::SnapDetachTarget(*previousSnap);
        if (target && cfg.CanTransformSceneTargets(std::span(&*target, 1), true)) {
          if (!placement)
            m_selectionPreview.CaptureParent(cfg.GetScene(), *target);
          if (magnet_snap::DetachSnapSourceFromGroup(cfg.GetScene(), *previousSnap))
            m_activeTransformRevision.reset();
        }
      }
    }
    if (!placement)
      m_selectionPreview.Record(cfg.GetScene());
    const bool changed = hasTranslation || previousSnap.has_value() ||
                         m_selectionDragSession.PendingSnap().has_value();
    if (!changed)
        return false;
    m_selectionDragSession.ApplyAnchorDelta(deltaMeters);
    m_runtimeState.RecordTransformActivity(std::chrono::steady_clock::now());
    m_transformPresentation.MarkTransformApplied();
    m_placementPerformance.Applied();
    return true;
}

// Updates the status bar with the active selection drag insertion point.
void Viewer3DPanel::UpdateSelectionDragStatusPosition() {
    if (MainWindow::Instance())
        MainWindow::Instance()->UpdateHighlightedWorldPositionInStatusBar(
            std::optional<std::array<float, 3>>(m_selectionDragSession.AnchorMeters()));
}

// Finalizes a completed selection drag and synchronizes dependent views.
void Viewer3DPanel::CancelSelectionPreview() {
    auto &cfg = ConfigManager::Get();
    cfg.ReleaseScenePreview(this);
    if (m_mouseCapture.IsOwned())
      m_mouseCapture.Release("selection-preview");
    if (m_selectionPreview.Changed() && m_selectionPreviewEpoch == cfg.GetSceneEpoch()) {
      m_selectionPreview.Restore(cfg.GetScene());
      cfg.InvalidateScenePreviewRenderData();
    }
    m_selectionPreview.Clear();
    ResetSelectionDragState();
    Refresh(false);
}

void Viewer3DPanel::FinalizeSelectionDrag() {
  viewer3d::diagnostics::Logf(
      "Selection dragging finalize moved=%d fixtures=%zu trusses=%zu "
      "objects=%zu",
                                m_selectionDragActivation.HasMoved() ? 1 : 0, m_selectionDragSession.Selection().fixtures.size(),
                                m_selectionDragSession.Selection().trusses.size(), m_selectionDragSession.Selection().sceneObjects.size());
    if (!m_selectionDragActivation.HasMoved())
        return;

    ConfigManager& cfg = ConfigManager::Get();
    if (m_selectionPreviewEpoch != cfg.GetSceneEpoch() ||
        m_selectionPreviewRevision != cfg.GetRenderRevision() ||
        !m_selectionPreview.StillOwned(cfg.GetScene()) ||
        !CanMoveDragSelection() || !CanCommitActiveMagnetSnap()) {
      CancelSelectionPreview();
      return;
    }
    cfg.ReleaseScenePreview(this);
    if (m_selectionPreview.Changed() || m_selectionDragSession.PendingSnap()) {
      auto before = cfg.GetScene();
      m_selectionPreview.Restore(before);
      cfg.PushUndoSnapshot(before, cfg.CaptureSceneSelection(),
          cfg.GetValue(project_identity::kFixtureLabelOverridesConfigKey), "move selection");
      CommitActiveMagnetSnap();
    }
    m_selectionPreview.Clear();
    FinishInteractiveTransformPresentation();
    if (!m_selectionDragSession.Selection().fixtures.empty() && FixtureTablePanel::Instance()) {
        auto selection = cfg.GetSelectedFixtures();
        FixtureTablePanel::Instance()->ReloadData();
        FixtureTablePanel::Instance()->SelectByUuid(selection, false);
    }
    if (!m_selectionDragSession.Selection().trusses.empty() && TrussTablePanel::Instance()) {
        auto selection = cfg.GetSelectedTrusses();
        TrussTablePanel::Instance()->ReloadData();
        TrussTablePanel::Instance()->SelectByUuid(selection, false);
    }
    if (!m_selectionDragSession.Selection().supports.empty() && SupportTablePanel::Instance()) {
        auto selection = cfg.GetSelectedSupports();
        SupportTablePanel::Instance()->ReloadData();
        SupportTablePanel::Instance()->SelectByUuid(selection, false);
    }
    if (!m_selectionDragSession.Selection().sceneObjects.empty() && SceneObjectTablePanel::Instance()) {
        auto selection = cfg.GetSelectedSceneObjects();
        SceneObjectTablePanel::Instance()->ReloadData();
        SceneObjectTablePanel::Instance()->SelectByUuid(selection, false);
    }
    UpdateScene();
    if (Viewer2DPanel::Instance()) {
        Viewer2DPanel::Instance()->UpdateScene();
        Viewer2DPanel::Instance()->Refresh();
    }
}

// Configures selection dragging for the current provisional placement element.
void Viewer3DPanel::ConfigureContinuousPlacementDrag(
    ContinuousPlacementType type, const std::string &elementUuid) {
    scene_grouping::ObjectSelection selection;
    selection.fixtures = type == ContinuousPlacementType::Fixture
                             ? std::vector<std::string>{elementUuid}
                             : std::vector<std::string>{};
    selection.trusses = type == ContinuousPlacementType::Truss
                            ? std::vector<std::string>{elementUuid}
                            : std::vector<std::string>{};
    selection.supports = type == ContinuousPlacementType::Support
                             ? std::vector<std::string>{elementUuid}
                             : std::vector<std::string>{};
    selection.sceneObjects = type == ContinuousPlacementType::SceneObject
                                 ? std::vector<std::string>{elementUuid}
                                 : std::vector<std::string>{};
    const auto target =
        type == ContinuousPlacementType::Fixture ? HoverTargetTable::Fixtures
        : type == ContinuousPlacementType::Truss ? HoverTargetTable::Trusses
                                                  : HoverTargetTable::SceneObjects;
    m_transformPresentation.BeginPlacement(selection.fixtures);
    m_selectionDragSession.Begin(
        selection, target,
        continuous_placement::PositionMeters(ConfigManager::Get().GetScene(),
                                             type, elementUuid));
    m_selectionDragActivation.Arm(std::chrono::steady_clock::now());
    auto &cfg = ConfigManager::Get();
    m_placementEpoch = cfg.GetSceneEpoch();
    cfg.OwnScenePreview(this, [this] { CancelContinuousPlacement(); },
        scene_grouping::BuildInteractiveTransformTargets(cfg.GetScene(),
            m_selectionDragSession.Selection(), {false, false, false, false}));
    SetFocus();
    UpdateSelectionDragStatusPosition();
    Refresh();
}

// Starts moving a newly created scene element with the pointer until it is placed.
void Viewer3DPanel::BeginContinuousPlacement(
    ContinuousPlacementType type, const std::string& elementUuid, std::shared_ptr<void> provisionalResource)
{
    ConfigManager& cfg = ConfigManager::Get();
    if (!continuous_placement::Contains(cfg.GetScene(), type, elementUuid))
        return;
  m_placementResource = std::move(provisionalResource);
  cfg.InvalidateScenePreviewRenderData();

    ResetSelectionDragState();
    m_continuousPlacementSession.Begin(type, elementUuid);
    ConfigureContinuousPlacementDrag(type, elementUuid);
}

// Starts single-item placement whose repeated clones come from clipboard data.
void Viewer3DPanel::BeginClipboardContinuousPlacement(
    ContinuousPlacementType type, const std::string &elementUuid,
    std::function<std::string(const std::string &, const std::function<void()> &)> confirmCallback,
    std::function<void(const std::string &)> cancelCallback) {
    BeginContinuousPlacement(type, elementUuid);
    m_clipboardSingleConfirm = std::move(confirmCallback);
    m_clipboardSingleCancel = std::move(cancelCallback);
}

// Starts rigid clipboard batch placement using the 3D selection view plane.
void Viewer3DPanel::BeginClipboardBatchPlacement(
    const scene_grouping::ObjectSelection &selection,
    std::function<void()> confirmCallback,
    std::function<void()> cancelCallback) {
    ResetSelectionDragState();
    m_continuousPlacementSession.BeginBatch();
    m_transformPresentation.BeginPlacement(selection.fixtures);
    m_clipboardBatchConfirm = std::move(confirmCallback);
    m_clipboardBatchCancel = std::move(cancelCallback);
    std::array<float, 3> anchorMeters{0.0f, 0.0f, 0.0f};
    size_t anchorCount = 0;
    const MvrScene &scene = ConfigManager::Get().GetScene();
    for (const auto &[type, bucket] :
         std::array<std::pair<MvrNodeType, const std::vector<std::string> *>, 4>{{
             {MvrNodeType::Fixture, &selection.fixtures},
             {MvrNodeType::Truss, &selection.trusses},
             {MvrNodeType::Support, &selection.supports},
             {MvrNodeType::SceneObject, &selection.sceneObjects}}}) {
        for (const auto &uuid : *bucket) {
            const Matrix world = scene_grouping::GetTargetWorldTransform(
                scene, {type, uuid});
            for (size_t axis = 0; axis < 3; ++axis)
                anchorMeters[axis] += world.o[axis] / 1000.0f;
            ++anchorCount;
        }
    }
    if (anchorCount > 0)
        for (float &coordinate : anchorMeters)
            coordinate /= static_cast<float>(anchorCount);
    m_selectionDragSession.Begin(selection, HoverTargetTable::None,
                                 anchorMeters);
    m_selectionDragActivation.Arm(std::chrono::steady_clock::now());
    auto &cfg = ConfigManager::Get();
    m_placementEpoch = cfg.GetSceneEpoch();
    cfg.OwnScenePreview(this, [this] { CancelContinuousPlacement(); },
        scene_grouping::BuildInteractiveTransformTargets(cfg.GetScene(),
            m_selectionDragSession.Selection(), {false, false, false, false}));
    SetFocus();
    Refresh();
}
// Reports whether clipboard-sourced placement owns the 3D interaction.
bool Viewer3DPanel::IsClipboardPlacementActive() const {
    return m_continuousPlacementSession.IsActive() &&
           (m_clipboardSingleCancel || m_continuousPlacementSession.IsBatchActive());
}

// Cancels only clipboard-sourced 3D placement.
void Viewer3DPanel::CancelClipboardPlacement() {
    if (IsClipboardPlacementActive())
        CancelContinuousPlacement();
}

// Commits the current element and creates the next pointer-driven copy.
void Viewer3DPanel::ConfirmContinuousPlacement()
{
    auto &cfg = ConfigManager::Get();
    if (cfg.GetSceneEpoch() != m_placementEpoch || !CanMoveDragSelection() ||
        !CanCommitActiveMagnetSnap()) {
        CancelContinuousPlacement();
        return;
    }
    cfg.ReleaseScenePreview(this);
    if (m_continuousPlacementSession.IsBatchActive()) {
        const auto callback = m_clipboardBatchConfirm;
        EndContinuousPlacementState(true);
        if (callback)
            callback();
        return;
    }
    if (m_clipboardSingleConfirm) {
        const auto confirm = m_clipboardSingleConfirm;
        const auto cancel = m_clipboardSingleCancel;
        const std::string nextUuid = scene_clipboard::ConfirmSinglePlacement(
            m_continuousPlacementSession.Uuid(),
            [this]() { CommitActiveMagnetSnap(); }, confirm);
        if (nextUuid.empty()) {
            EndContinuousPlacementState(true);
            RefreshContinuousPlacementViews();
            return;
        }
        if (continuous_placement::Contains(
                ConfigManager::Get().GetScene(),
                m_continuousPlacementSession.Type(), nextUuid)) {
            ResetSelectionDragState();
            m_continuousPlacementSession.ContinueWithProvisional(nextUuid);
            ConfigureContinuousPlacementDrag(m_continuousPlacementSession.Type(),
                                             nextUuid);
        }
        m_clipboardSingleConfirm = confirm;
        m_clipboardSingleCancel = cancel;
        if (m_hasLastMousePos)
            AlignContinuousElementToPointer(m_lastMousePos);
        RefreshContinuousPlacementViews();
        return;
    }
    if (!continuous_placement::Contains(cfg.GetScene(),
                                        m_continuousPlacementSession.Type(),
                                        m_continuousPlacementSession.Uuid())) {
        CancelContinuousPlacement();
        return;
    }

    auto nextRawPosition = continuous_placement::PositionMeters(
        cfg.GetScene(), m_continuousPlacementSession.Type(), m_continuousPlacementSession.Uuid());
    if (m_selectionDragSession.PendingSnap()) {
        nextRawPosition = continuous_placement::RawAnchorFromPreview(
            nextRawPosition, m_selectionDragSession.PendingSnap()->translationDeltaMm);
    }
    auto before = cfg.GetScene();
    if (m_placementResource)
        std::erase(before.runtimeResourceLeases, m_placementResource);
    continuous_placement::EraseElement(before, m_continuousPlacementSession.Type(), m_continuousPlacementSession.Uuid());
    auto selection = cfg.CaptureSceneSelection();
    selection.Prune(before);
    cfg.PushUndoSnapshot(before, selection, cfg.GetValue(project_identity::kFixtureLabelOverridesConfigKey),
        std::string("place ") + continuous_placement::ElementName(m_continuousPlacementSession.Type()));
    m_placementResource.reset();
    m_continuousPlacementSession.RecordConfirmed();
    const std::string nextUuid = continuous_placement::CloneElement(
        cfg.GetScene(), m_continuousPlacementSession.Type(), m_continuousPlacementSession.Uuid());
    if (nextUuid.empty()) {
      CommitActiveMagnetSnap();
      EndContinuousPlacementState(true);
      RefreshContinuousPlacementViews();
      return;
    }
    continuous_placement::SetPositionMeters(
        cfg.GetScene(), m_continuousPlacementSession.Type(), nextUuid, nextRawPosition);
    CommitActiveMagnetSnap();
    ResetSelectionDragState();
    m_continuousPlacementSession.ContinueWithProvisional(nextUuid);
    ConfigureContinuousPlacementDrag(m_continuousPlacementSession.Type(),
                                     nextUuid);
    if (m_hasLastMousePos)
        AlignContinuousElementToPointer(m_lastMousePos);
    RefreshContinuousPlacementViews();
}
// Removes the uncommitted element and ends continuous placement.
void Viewer3DPanel::CancelContinuousPlacement()
{
    auto &cfg = ConfigManager::Get();
    cfg.ReleaseScenePreview(this);
    if (cfg.GetSceneEpoch() != m_placementEpoch) {
        EndContinuousPlacementState(false);
        return;
    }

    if (m_continuousPlacementSession.IsBatchActive()) {
        const auto callback = m_clipboardBatchCancel;
        EndContinuousPlacementState(false);
        if (callback)
            callback();
        return;
    }
    if (m_clipboardSingleCancel) {
        const auto cancel = m_clipboardSingleCancel;
        const std::string uuid = m_continuousPlacementSession.Uuid();
        EndContinuousPlacementState(false);
        cancel(uuid);
        RefreshContinuousPlacementViews();
        return;
    }
    continuous_placement::EraseElement(cfg.GetScene(), m_continuousPlacementSession.Type(),
                                       m_continuousPlacementSession.Uuid());
    if (m_placementResource)
      std::erase(cfg.GetScene().runtimeResourceLeases, m_placementResource);
    cfg.InvalidateScenePreviewRenderData();
    cfg.RestoreSceneSelection(cfg.CaptureSceneSelection());
    EndContinuousPlacementState(false);
    RefreshContinuousPlacementViews();
}

// Cancels the preview before undoing the last confirmed placement.
bool Viewer3DPanel::UndoContinuousPlacement() {
    if (!m_continuousPlacementSession.IsActive())
        return false;

    if (m_clipboardSingleCancel || m_continuousPlacementSession.IsBatchActive()) {
        CancelContinuousPlacement();
        return true;
    }

    const bool confirmed = !m_continuousPlacementSession.ConfirmedUuids().empty();
    CancelContinuousPlacement();
    if (confirmed) {
        ConfigManager::Get().Undo();
        RefreshContinuousPlacementViews();
    }
    return true;
}

// Ends placement state through the requested lifecycle transition.
void Viewer3DPanel::EndContinuousPlacementState(bool completed) {
    ConfigManager::Get().ReleaseScenePreview(this);
    if (m_mouseCapture.IsOwned())
      m_mouseCapture.Release("placement-preview");
    m_placementResource.reset();
    m_transformPresentation.EndPlacement();
    FinishInteractiveTransformPresentation();
    if (completed)
        m_continuousPlacementSession.Complete();
    else
        m_continuousPlacementSession.Cancel();
    m_clipboardSingleConfirm = {};
    m_clipboardSingleCancel = {};
    m_clipboardBatchConfirm = {};
    m_clipboardBatchCancel = {};
    ResetSelectionDragState();
  if (auto ended = std::exchange(m_dropPlacementEnded, {}))
    ended();
}

// Synchronizes tables and both viewers after a placement history change.
void Viewer3DPanel::RefreshContinuousPlacementViews() {
    if (MainWindow::Instance()) {
        MainWindow::Instance()->RefreshAfterToolSceneUpdate();
        return;
    }
    UpdateScene();
    if (Viewer2DPanel::Instance())
        Viewer2DPanel::Instance()->UpdateScene();
    Refresh();
}

// Draws the axis gizmo for an armed or active selection drag.
void Viewer3DPanel::DrawSelectionDragGizmo(const RenderSize &renderSize) {
    if (!m_selectionDragActivation.IsArmed() || m_selectionDragSession.Uuids().empty() ||
        !renderSize.IsValid() || !CanMoveDragSelection()) {
        return;
    }

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    constexpr double kNearPlane = 0.05;
    constexpr double kFarPlane = 2000.0;
    gluPerspective(kDefaultFovYDegrees,
                   static_cast<double>(renderSize.width) / renderSize.height,
                   kNearPlane, kFarPlane);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    m_camera.Apply();

    glLineWidth(2.5f);
    glDisable(GL_DEPTH_TEST);
    const float gizmoLength = std::max(0.4f, m_camera.GetDistance() * 0.08f);
    const float arrowheadLength = gizmoLength * 0.22f;
    const float arrowheadRadius = gizmoLength * 0.055f;
    const float shaftLength = gizmoLength - arrowheadLength;
    const bool xActive = m_selectionDragSession.Axis() == viewer3d::SelectionDragAxis::X;
    const bool yActive = m_selectionDragSession.Axis() == viewer3d::SelectionDragAxis::Y;
    const bool zActive = m_selectionDragSession.Axis() == viewer3d::SelectionDragAxis::Z;
    const std::array<std::array<float, 4>, 3> colors{{
        {xActive ? 1.0f : 0.95f, 0.25f, 0.25f, 1.0f},
        {0.25f, yActive ? 1.0f : 0.95f, 0.25f, 1.0f},
        {0.25f, 0.45f, zActive ? 1.0f : 0.95f, 1.0f},
    }};

    glBegin(GL_LINES);
    for (size_t i = 0; i < colors.size(); ++i) {
    const auto axis =
        GetSelectionDragAxisVector(i == 0   ? viewer3d::SelectionDragAxis::X
                   : i == 1 ? viewer3d::SelectionDragAxis::Y
                            : viewer3d::SelectionDragAxis::Z);
        glColor4f(colors[i][0], colors[i][1], colors[i][2], colors[i][3]);
        glVertex3f(m_selectionDragSession.AnchorMeters()[0], m_selectionDragSession.AnchorMeters()[1],
                   m_selectionDragSession.AnchorMeters()[2]);
        glVertex3f(m_selectionDragSession.AnchorMeters()[0] + axis[0] * shaftLength,
                   m_selectionDragSession.AnchorMeters()[1] + axis[1] * shaftLength,
                   m_selectionDragSession.AnchorMeters()[2] + axis[2] * shaftLength);
    }
    glEnd();

    for (size_t i = 0; i < colors.size(); ++i) {
    const auto axis =
        GetSelectionDragAxisVector(i == 0   ? viewer3d::SelectionDragAxis::X
                   : i == 1 ? viewer3d::SelectionDragAxis::Y
                            : viewer3d::SelectionDragAxis::Z);
        const std::array<float, 3> arrowheadBase{
            m_selectionDragSession.AnchorMeters()[0] + axis[0] * shaftLength,
            m_selectionDragSession.AnchorMeters()[1] + axis[1] * shaftLength,
            m_selectionDragSession.AnchorMeters()[2] + axis[2] * shaftLength,
        };
        glColor4f(colors[i][0], colors[i][1], colors[i][2], colors[i][3]);
        DrawSelectionDragArrowhead(arrowheadBase, axis, arrowheadLength,
                                   arrowheadRadius);
    }
    glEnable(GL_DEPTH_TEST);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

// Translates wx pointer state into a GUI-independent camera drag intent.
void Viewer3DPanel::BeginNavigation(viewer3d::interaction::NavigationMode mode, wxPoint point) {
    m_navigationSession.Begin(mode);
    if (mode != viewer3d::interaction::NavigationMode::Pan) return;
    const auto size = ResolveRenderSize(this);
    const auto pixel = ToFramebufferPoint(this, point);
    double depth = 0;
    double verticalScale = 1.0 / std::tan(kDefaultFovYDegrees * std::acos(-1.0) / 360.0);
    bool orthographic = false;
    if (size.IsValid() && TryBindGlContextForInteraction("BeginNavigation")) {
        ApplyCameraMatrices(size);
        GLdouble projection[16]{};
        glGetDoublev(GL_PROJECTION_MATRIX, projection);
        verticalScale = projection[5];
        orthographic = projection[15] == 1;
        if (!orthographic)
            depth = SelectionSystem::PickPanDepth(m_controller, pixel.x, pixel.y, size.height);
    }
    m_panScale = viewer3d::interaction::PanScale(depth, m_camera.GetDistance(),
        GetClientSize().y, verticalScale, orthographic);
}

void Viewer3DPanel::ToggleMovementAxis(unsigned index) {
    if (index >= 3 || m_selectionDragActivation.IsArmed()) return;
    m_movementAxes ^= 1u << index;
    for (auto plane : {alignment::Plane::XY, alignment::Plane::XZ, alignment::Plane::YZ})
        if (viewer3d::PlaneAxes(plane) == m_movementAxes) m_sceneWorkPlane = plane;
    Refresh();
}

std::optional<viewer3d::interaction::CameraDragIntent>
Viewer3DPanel::ResolveCameraDragIntent(const wxMouseEvent& event,
                                      const wxPoint& mousePos) const
{
    return viewer3d::interaction::ResolveCameraDrag({
        m_navigationSession.GetMode(),
        {m_lastMousePos.x, m_lastMousePos.y}, {mousePos.x, mousePos.y},
        event.LeftIsDown() || event.RightIsDown(),
        event.MiddleIsDown() || event.RightIsDown() || event.ShiftDown(),
        {IsHorizontalOrbitInversionEnabled(),
         IsVerticalOrbitInversionEnabled()}, m_panScale});
}


// Applies the last pointer sample through the same path for motion and release.
void Viewer3DPanel::UpdateSelectionDragPointer(const wxPoint &pos) {
    bool changed = false;
    const int dx = pos.x - m_lastMousePos.x;
    const int dy = pos.y - m_lastMousePos.y;
    const auto activationDecision = m_selectionDragActivation.Evaluate(
        std::chrono::steady_clock::now(), dx, dy);
    if (activationDecision == viewer3d::interaction::
                                  SelectionDragActivation::Decision::WaitingForDelay) {
        m_lastMousePos = pos;
        return;
    }
    if (activationDecision == viewer3d::interaction::
                                  SelectionDragActivation::Decision::WaitingForMovement)
        return;
    if (dx != 0 || dy != 0) {
        const RenderSize renderSize = ResolveRenderSize(this);
        if (PrepareTransformProjection(renderSize)) {
            if (m_axisConstrainedMovementEnabled || viewer3d::SingleAxis(m_movementAxes)) {
                const auto projectedAxes = BuildProjectedDragAxes(renderSize, CurrentRawSelectionDragAnchor());
                if (m_selectionDragSession.Axis() == viewer3d::SelectionDragAxis::None) {
                    m_selectionDragSession.SetAxis(
                        viewer3d::SelectDragAxisFromMouseDelta(
                            dx, -dy, projectedAxes));
                }

                const double axisDeltaMeters = viewer3d::ComputeDragMetersOnAxis(
                    dx, -dy, m_selectionDragSession.Axis(), projectedAxes);
                if (axisDeltaMeters != 0.0) {
                    const auto axisVector =
                        GetSelectionDragAxisVector(m_selectionDragSession.Axis());
                    const std::array<float, 3> worldDelta{
                        axisVector[0] * static_cast<float>(axisDeltaMeters),
                        axisVector[1] * static_cast<float>(axisDeltaMeters),
                        axisVector[2] * static_cast<float>(axisDeltaMeters)};
                    changed = ApplySelectionDragDelta(worldDelta);
                    m_selectionDragActivation.MarkMoved();
                    m_navigationSession.MarkMoved();
                }
            } else {
                const auto rawAnchor = CurrentRawSelectionDragAnchor();
                const auto lastPoint = ProjectMouseToSelectionDragViewPlane(
                    m_lastMousePos, renderSize, rawAnchor);
                const auto currentPoint = ProjectMouseToSelectionDragViewPlane(
                    pos, renderSize, rawAnchor);
                if (lastPoint && currentPoint) {
                    const std::array<float, 3> worldDelta{
                        (*currentPoint)[0] - (*lastPoint)[0],
                        (*currentPoint)[1] - (*lastPoint)[1],
                        (*currentPoint)[2] - (*lastPoint)[2]};
                    changed = ApplySelectionDragDelta(worldDelta);
                    m_selectionDragSession.ClearAxis();
                    m_selectionDragActivation.MarkMoved();
                    m_navigationSession.MarkMoved();
                }
            }
        }
    }

    m_lastMousePos = pos;
    if (changed)
        PresentInteractiveTransformFrame();
}


// Handles mouse movement for placement, selection, orbit, and pan.
void Viewer3DPanel::OnMouseMove(wxMouseEvent &event) {
    performance::Scope pointerMetric(performance::Work::PlacementPointer,
        performance::PlacementEnabled() && (m_continuousPlacementSession.IsActive() || m_selectionDragActivation.IsArmed()));
  m_contextClick.Move(event.GetX(), event.GetY());
    m_hasLastMousePos = true;
    wxPoint pos = event.GetPosition();
    if (m_linePointSelectionSession.IsActive()) {
        const wxPoint livePos = ScreenToClient(wxGetMousePosition());
        if (GetClientRect().Contains(livePos))
            pos = livePos;
        m_lastMousePos = pos;
        m_linePointSelectionSession.SetPreview(ProjectMouseOntoLine(pos));
        Refresh();
        return;
    }
    if (m_continuousPlacementSession.IsActive()) {
        // Use live cursor coordinates to bypass motion events delayed by rendering.
        const wxPoint livePos = ScreenToClient(wxGetMousePosition());
        if (GetClientRect().Contains(livePos))
            pos = livePos;
        if (m_navigationSession.IsActive() && event.Dragging()) {
            if (const auto intent = ResolveCameraDragIntent(event, pos)) {
                ApplyCameraIntent(*intent, pos);
                PresentInteractiveTransformFrame();
            }
            return;
        }
        UpdateContinuousPlacementPointer(pos);
        return;
    }
  viewer3d::diagnostics::Logf(
      "Mouse move pos=(%d,%d) dragging=%d selectionDrag=%d rect=%d", pos.x,
      pos.y, event.Dragging() ? 1 : 0, m_selectionDragActivation.IsArmed() ? 1 : 0,
      m_rectSelecting ? 1 : 0);
  if (m_measureState.enabled && m_measureState.hasAnchor &&
      !m_measureState.hasCommittedTarget) {
        m_measurePreviewMousePos = pos;
        m_measureHasPreviewMousePos = true;
    }

  if (m_rectSelecting && event.Dragging()) {
        m_rectSelectEnd = pos;
        m_navigationSession.MarkMoved();
        Refresh();
        return;
    }

  if (m_selectionDragActivation.IsArmed() && event.Dragging() && event.LeftIsDown()) {
        const wxPoint livePos = ScreenToClient(wxGetMousePosition());
        const auto latest = interactive_frame::ResolveLatestPointer(
            {pos.x, pos.y}, GetClientRect().Contains(livePos)
                                ? std::optional<interactive_frame::PointerPosition>(
                                      {livePos.x, livePos.y})
                                : std::nullopt);
            UpdateSelectionDragPointer(wxPoint(latest.x, latest.y));
        return;
    }

    if (m_navigationSession.IsActive() && event.Dragging()) {
        if (const auto intent = ResolveCameraDragIntent(event, pos))
            ApplyCameraIntent(*intent, pos);
    } else {
        m_lastMousePos = pos;
    }

    // Mark that the mouse has moved so OnPaint can update hover info
    m_runtimeState.MarkPointerMoved();

    Refresh();
}


// Opens an editor for the item under the double-click position.
void Viewer3DPanel::OnMouseDClick(wxMouseEvent &event) {
    const RenderSize renderSize = ResolveRenderSize(this);
    const int w = renderSize.width;
    const int h = renderSize.height;
    if (!renderSize.IsValid())
        return;
    if (!TryBindGlContextForInteraction("OnMouseDClick"))
        return;
    std::string uuid;
    const wxPoint pickPos = ToFramebufferPoint(this, event.GetPosition());
    const bool cameraWasMoving = m_runtimeState.IsCameraMoving();
    if (cameraWasMoving)
        m_controller.SetCameraMoving(false);

    const bool sceneObjectsActive = ResolveActiveHoverTargetTable() == HoverTargetTable::SceneObjects;

  const bool foundSceneObject =
      sceneObjectsActive &&
      QueryHoverUuid(m_controller, HoverTargetTable::SceneObjects, pickPos.x,
                     pickPos.y, w, h, uuid);

    bool found = foundSceneObject;
    if (!found)
    found = QueryHoverUuid(m_controller, HoverTargetTable::Fixtures, pickPos.x,
                           pickPos.y, w, h, uuid);

    if (cameraWasMoving)
        m_controller.SetCameraMoving(true);

    if (!found || uuid.empty())
        return;

    ConfigManager &cfg = ConfigManager::Get();
    if (foundSceneObject) {
        if (auto *entities = gui::SceneEntityTable::Active()) {
            entities->Inspect(uuid);
            return;
        }
    const bool edited =
        scene_object_primitives::EditPrimitiveObjectByUuid(this, cfg, uuid);
        if (!edited)
            return;

        if (SceneObjectTablePanel::Instance()) {
            SceneObjectTablePanel::Instance()->ReloadData();
            SceneObjectTablePanel::Instance()->SelectByUuid({uuid}, false);
        }

        UpdateScene();
        Refresh();
        if (Viewer2DPanel::Instance()) {
            Viewer2DPanel::Instance()->UpdateScene();
            Viewer2DPanel::Instance()->Refresh();
        }
        return;
    }

  gui::viewport::EditFixturePatch(this, uuid);
}


// Resets the camera to its default isometric view.
bool Viewer3DPanel::ResetCameraToIsometric() {
    m_camera.Reset();
    m_continuousPlacementSession.InvalidateView();
    Refresh();
    return true;
}

// Frames all visible scene content inside the current camera view.
bool Viewer3DPanel::FrameSceneToFit() {
    int width = 0;
    int height = 0;
    GetClientSize(&width, &height);
    auto &config = ConfigManager::Get();
    const auto bounds = config.GetValue(dimensions::kShowIn3DKey) != "0" &&
        (config.GetOrderedSelection().empty() || !config.GetSelectedDimensions().empty())
        ? viewer_common::DimensionFitBounds<Viewer3DBoundingBox>(config, std::nullopt) : std::nullopt;
    const bool dimensionsOnly = bounds && !config.GetSelectedDimensions().empty() &&
        config.GetOrderedSelection().empty();
    if (!viewer3d::FrameSceneInCamera(m_controller, width, height, m_camera,
                                      bounds ? &*bounds : nullptr, dimensionsOnly))
        return false;

    m_runtimeState.BeginInteraction(std::chrono::steady_clock::now());
    m_controller.SetInteracting(true);
    m_continuousPlacementSession.InvalidateView();
    Refresh();
    return true;
}

// Applies a standard orthographic-style orientation to the 3D camera.
void Viewer3DPanel::SetStandardView(Viewer2DView view) {
    if (!viewer3d::PlaneConstraint(m_movementAxes))
        m_sceneWorkPlane = viewer3d::WorkPlaneForView(view);
    switch (view) {
        case Viewer2DView::Top:
            m_camera.SetOrientation(0.0f, 89.0f);
            break;
        case Viewer2DView::Front:
            m_camera.SetOrientation(0.0f, 0.0f);
            break;
        case Viewer2DView::Side:
            m_camera.SetOrientation(-90.0f, 0.0f);
            break;
    default:
            return;
    }
    m_continuousPlacementSession.InvalidateView();
    Refresh();
}

// Marks the mouse as inside the 3D panel and focuses keyboard input.
void Viewer3DPanel::OnMouseEnter(wxMouseEvent &event) {
    m_mouseInside = true;
    SetFocus();
    event.Skip();
}

// Clears hover and highlight state when the mouse leaves the 3D panel.
void Viewer3DPanel::OnMouseLeave(wxMouseEvent &event) {
    m_mouseInside = false;
    m_measureHasPreviewMousePos = false;
    m_hasHover = false;
    m_hoverUuid.clear();
    m_runtimeState.MarkHighlightChanged();
    m_controller.SetHighlightUuid("");
    if (FixtureTablePanel::Instance())
        FixtureTablePanel::Instance()->HighlightFixture(std::string());
    if (TrussTablePanel::Instance())
        TrussTablePanel::Instance()->HighlightTruss(std::string());
    if (SupportTablePanel::Instance())
        SupportTablePanel::Instance()->HighlightSupport(std::string());
    if (SceneObjectTablePanel::Instance())
        SceneObjectTablePanel::Instance()->HighlightObject(std::string());
    Refresh();
    event.Skip();
}

// Updates scene resources only when the 3D canvas is fully shown and its GL
// context can be safely activated.
void Viewer3DPanel::UpdateScene() {
    m_fixtureMagnetTargets.Clear();
    ConfigManager::Get().NotifyChange(ConfigManager::Change::Scene);
    m_runtimeState.MarkSceneChanged();
    m_controller.MarkResourceSyncPending();

    if (ShouldPauseHeavyTasks() || m_runtimeState.IsCameraMoving())
        return;

    if (!PrepareGlResourceSync("UpdateScene"))
        return;
    if (m_controller.ConsumeResourceSyncPending())
        m_controller.UpdateResourcesIfDirty(true);
    if (Viewer2DPanel::Instance())
        Viewer2DPanel::Instance()->UpdateScene();
}

// Synchronizes newly rebound fixture resources and repaints the 3D viewport.
void Viewer3DPanel::RefreshAfterFixtureResourceRebind() {
    UpdateScene();
    Refresh();
}

// Releases controller references to scene entries before a project is replaced.
void Viewer3DPanel::PrepareForSceneReplacement() {
    m_transformPresentation.EndPlacement();
    FinishInteractiveTransformPresentation();
    m_controller.PrepareForSceneReplacement();
}

// Resumes controller synchronization after a replacement scene is installed.
void Viewer3DPanel::CompleteSceneReplacement() {
    m_controller.CompleteSceneReplacement();
}

// Updates the cached layer color used by 3D rendering.
void Viewer3DPanel::SetLayerColor(const std::string& layer, const std::string& hex)
{
    m_controller.SetLayerColor(layer, hex);
}

std::shared_ptr<const SymbolDefinitionSnapshot>
Viewer3DPanel::GetBottomSymbolCacheSnapshot() const
{
    return m_controller.GetBottomSymbolCacheSnapshot();
}

static Viewer3DPanel* s_instance = nullptr;

// Returns the singleton 3D panel instance used by legacy UI integrations.
Viewer3DPanel* Viewer3DPanel::Instance()
{
    return s_instance;
}

// Updates the singleton 3D panel instance used by legacy UI integrations.
void Viewer3DPanel::SetInstance(Viewer3DPanel* panel)
{
    s_instance = panel;
}

// Posts coalesced refresh notifications while the viewer needs runtime updates.
void Viewer3DPanel::RefreshLoop()
{
    using namespace std::chrono_literals;
    while (m_threadRunning)
    {
        if (m_shuttingDown)
            return;
        if (m_modalDialogActive) {
            std::this_thread::sleep_for(16ms);
            continue;
        }
        if (!m_refreshEventPending.exchange(true, std::memory_order_acq_rel)) {
            wxThreadEvent* evt = new wxThreadEvent(wxEVT_VIEWER_REFRESH);
            wxQueueEvent(this, evt);
        }
        std::this_thread::sleep_for(16ms);
    }
}

// Handles a coalesced refresh notification from the refresh worker.
void Viewer3DPanel::OnThreadRefresh(wxThreadEvent &event) {
    (void)event;
    m_refreshEventPending.store(false, std::memory_order_release);
    if (m_shuttingDown || m_modalDialogActive || !m_glContext || IsBeingDeleted())
        return;
    if (ProcessProgressiveResourceRefresh()) return;

    const bool resourceSyncPending = m_controller.IsResourceSyncPending();
    const bool hasRelevantVisualChange =
        m_runtimeState.ShouldRepaintForThreadRefresh(
            {ComputeCameraFingerprint(m_camera), resourceSyncPending,
             m_rectSelecting, m_navigationSession.IsActive()});
    if (!hasRelevantVisualChange)
        return;

    viewer3d::diagnostics::Log("Thread refresh requested panel repaint.");
    Refresh();
}

// Records whether a modal dialog should pause 3D refresh work.
void Viewer3DPanel::SetModalDialogActive(bool active) {
    m_modalDialogActive = active;
}

// Returns whether expensive scene work should pause during active navigation.
bool Viewer3DPanel::ShouldPauseHeavyTasks() {
    const bool fastInteractionMode = IsFastInteractionModeEnabled();
    const auto decision = m_runtimeState.EvaluateHeavyTaskPause(
        std::chrono::steady_clock::now(), fastInteractionMode);
    if (decision.clearControllerInteraction) {
        m_controller.SetInteracting(false);
        m_controller.SetCameraMoving(false);
    }
    if (decision.requestDeferredResourceSync)
        m_controller.ResumeResourceSync();
    if (decision.markHoverDirty)
        m_runtimeState.MarkPointerDirty();
    return decision.pauseHeavyTasks;
}

// Loads persisted camera state from configuration into the 3D camera.
void Viewer3DPanel::LoadCameraFromConfig()
{
    ConfigManager& cfg = ConfigManager::Get();

    float yaw = cfg.GetFloat("camera_yaw");
    float pitch = cfg.GetFloat("camera_pitch");
    float dist = cfg.GetFloat("camera_distance");
    float tx = cfg.GetFloat("camera_target_x");
    float ty = cfg.GetFloat("camera_target_y");
    float tz = cfg.GetFloat("camera_target_z");

    m_camera.SetOrientation(yaw, pitch);
    m_camera.SetDistance(dist);
    m_camera.SetTarget(tx, ty, tz);

    if (ConsolePanel::Instance()) {
        wxString msg;
    msg.Printf("Camera loaded: yaw=%.2f pitch=%.2f dist=%.2f target=(%.2f, "
               "%.2f, %.2f)",
            yaw, pitch, dist, tx, ty, tz);
        ConsolePanel::Instance()->AppendMessage(msg);
    }
}
