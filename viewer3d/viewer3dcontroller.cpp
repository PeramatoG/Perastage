#include "performance_metrics.h"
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
 * File: viewer3dcontroller.cpp
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: Implementation of 3D viewer logic.
 */

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef DrawText // Avoid conflict with Windows GDI macro of the same name
#endif

#include <GL/glew.h>
// macOS provides OpenGL via the framework, so choose headers by platform.
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#else
#include <GL/gl.h>
#include <GL/glu.h>
#endif
#include <algorithm>
#include <cstdlib>
#include <numeric>

#include "configmanager.h"
#include "fixture_visual_color.h"
#include "loader3ds.h"
#include "loaderglb.h"
#include "matrixutils.h"
#include "scenedatamanager.h"
#include "viewer3dcontroller.h"
#include "overlay_text_font.h"
// Include shared Matrix type used throughout models
#include "bounds_cache_system.h"
#include "consolepanel.h"
#include "gl_primitive_renderer.h"
#include "hoist_symbol_renderer.h"
#include "id_pick_pass.h"
#include "label_render_system.h"
#include "lighting_profile.h"
#include "logger.h"
#include "opaque_fixture_pass.h"
#include "opaque_object_pass.h"
#include "opaque_truss_pass.h"
#include "projectutils.h"
#include "render_pipeline.h"
#include "scene_grouping.h"
#include "scenerenderer.h"
#include "selection_movement_settings.h"
#include "selection_overlay_pass.h"
#include "selectionsystem.h"
#include "sketch_post_process_pass.h"
#include "types.h"
#include "viewer3d_render_style.h"
#include "viewer3dcontroller_cache_helpers.h"
#include "visibilitysystem.h"

#include <wx/wx.h>
#define NANOVG_GL2_IMPLEMENTATION
#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <nanovg.h>
#include <nanovg_gl.h>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

struct Viewer3DController::Impl {
  ResourceSyncState resourceSyncState;
  std::unordered_map<std::string, BoundingBox> modelBounds;
  size_t sceneVersion = 0;
  size_t cachedVersion = static_cast<size_t>(-1);
  bool sceneChangedDirty = true;
  bool assetsChangedDirty = true;
  bool visibilityChangedDirty = true;
  std::unordered_map<std::string, BoundingBox> fixtureBounds;
  std::unordered_map<std::string, BoundingBox> trussBounds;
  std::unordered_map<std::string, BoundingBox> objectBounds;
  std::unordered_set<std::string> boundsHiddenLayers;
  std::vector<const std::pair<const std::string, Fixture> *> sortedFixtures;
  std::vector<const std::pair<const std::string, Truss> *> sortedTrusses;
  std::vector<const std::pair<const std::string, SceneObject> *> sortedObjects;
  std::vector<const std::pair<const std::string, Fixture> *>
      visibleSortedFixtures;
  std::vector<const std::pair<const std::string, Truss> *> visibleSortedTrusses;
  std::vector<const std::pair<const std::string, SceneObject> *>
      visibleSortedObjects;
  std::unordered_set<std::string> lastHiddenLayers;
  std::unordered_set<std::string> lastHiddenFixtureTypes;
  size_t sceneMutationRevision = 0;
  std::atomic<size_t> resourceSyncGeneration{0};
  bool hasSceneMutationRevision = false;
  size_t hiddenLayersVersion = 0;
  bool sortedListsDirty = true;
  bool sortedListsLastWas2D = false;
  Viewer2DView sortedListsLastView = Viewer2DView::Top;
  mutable std::mutex sortedListsMutex;
  std::unordered_map<std::string, std::array<float, 3>> typeColors;
  std::unordered_map<std::string, std::array<float, 3>> layerColors;
  std::string highlightUuid;
  std::unordered_set<std::string> groupHighlightUuids;
  std::unordered_set<std::string> selectedUuids;
  std::unordered_set<std::string> primarySelectedUuids;
  NVGcontext *vg = nullptr;
  int font = -1;
  int fontBold = -1;
  ICanvas2D *captureCanvas = nullptr;
  Viewer2DView captureView = Viewer2DView::Top;
  bool captureIncludeGrid = true;
  bool captureOnly = false;
  bool captureUseSymbols = false;
  bool captureLegendGeometry = false;
  std::optional<bool> forceBottomViewForTopFixturesOverride;
  std::optional<bool> symbolCaptureRenderProfileOverride;
  std::optional<bool> symbolCaptureIncludeCoplanarEdgesOverride;
  SymbolCache bottomSymbolCache;
  bool darkMode = false;
  Viewer2DRenderMode activeRenderMode = Viewer2DRenderMode::White;
  bool whiteModelStyleEnabled = false;
  bool sketchStyleEnabled = false;
  bool sketchBasePassActive = false;
  bool pureWhiteStyleEnabled = false;
  bool texturedStyleEnabled = false;
  bool showSelectionOutline2D = false;
  bool isInteracting = false;
  bool cameraMoving = false;
  bool useAdaptiveLineProfile = true;
  bool skipOutlinesForCurrentFrame = false;
  int updateResourcesCallsPerFrame = 0;
  std::atomic<bool> resourceSyncPending{true};
  std::atomic<bool> sceneReplacementActive{false};
  mutable VisibleSet cachedVisibleSet;
  mutable VisibleSet cachedLayerVisibleCandidates;
  mutable size_t layerVisibleCandidatesSceneVersion = static_cast<size_t>(-1);
  mutable std::unordered_set<std::string> layerVisibleCandidatesHiddenLayers;
  mutable std::unordered_set<std::string>
      layerVisibleCandidatesHiddenFixtureTypes;
  mutable size_t layerVisibleCandidatesRevision = 0;
  mutable size_t visibleSetLayerCandidatesRevision = static_cast<size_t>(-1);
  mutable bool visibleSetFrustumCulling = false;
  mutable float visibleSetMinPixels = -1.0f;
  mutable std::array<int, 4> visibleSetViewport = {0, 0, 0, 0};
  mutable std::array<double, 16> visibleSetModel = {};
  mutable std::array<double, 16> visibleSetProjection = {};
  mutable bool visibleSetIs2DViewer = false;
  mutable Viewer2DView visibleSetView = Viewer2DView::Top;
  std::unique_ptr<SceneRenderer> sceneRenderer;
  std::unique_ptr<SketchPostProcessPass> sketchPostProcessPass;
  std::unique_ptr<VisibilitySystem> visibilitySystem;
  std::unique_ptr<SelectionSystem> selectionSystem;
  std::unique_ptr<IdPickPass> idPickPass;
  std::unique_ptr<LabelRenderSystem> labelRenderSystem;
};

struct LineRenderProfile {
  float lineWidth = 1.0f;
  bool enableLineSmoothing = false;
};

// Returns whether fast interaction mode is enabled in configuration.
static bool IsFastInteractionModeEnabled(const ConfigManager &cfg) {
  return cfg.GetFloat("viewer3d_fast_interaction_mode") >= 0.5f;
}

// Returns the persisted 3D render-style preference.
static Viewer3DRenderStyle ReadRenderStylePreference(const ConfigManager &cfg) {
  return ResolveViewer3DRenderStyle(cfg);
}

// Resolves render style while forcing standard style for 2D viewer contexts.
Viewer3DRenderStyle ResolveRenderStyleForContext(const ConfigManager &cfg,
                                                 bool is2DViewer) {
  if (is2DViewer) {
    return Viewer3DRenderStyle::Standard;
  }
  return ReadRenderStylePreference(cfg);
}

// Builds the line profile used for wireframe and outline rendering.
static LineRenderProfile GetLineRenderProfile(bool isInteracting,
                                              bool wireframeMode,
                                              bool adaptiveEnabled) {
  (void)isInteracting;
  if (!adaptiveEnabled)
    return {wireframeMode ? 1.0f : 2.0f, false};
  return {wireframeMode ? 1.0f : 2.0f, true};
}

struct EdgeKey {
  uint32_t a = 0;
  uint32_t b = 0;

  bool operator==(const EdgeKey &other) const {
    return a == other.a && b == other.b;
  }
};

struct EdgeKeyHash {
  size_t operator()(const EdgeKey &key) const {
    return (static_cast<size_t>(key.a) << 32u) ^ static_cast<size_t>(key.b);
  }
};

struct EdgeInfo {
  int count = 0;
  std::array<float, 3> firstFaceNormal = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> secondFaceNormal = {0.0f, 0.0f, 0.0f};
};

// Builds and returns face Normal.
static std::array<float, 3> BuildFaceNormal(const std::vector<float> &vertices,
                                            uint32_t i0, uint32_t i1,
                                            uint32_t i2) {
  const size_t p0 = static_cast<size_t>(i0) * 3u;
  const size_t p1 = static_cast<size_t>(i1) * 3u;
  const size_t p2 = static_cast<size_t>(i2) * 3u;
  if (p0 + 2 >= vertices.size() || p1 + 2 >= vertices.size() ||
      p2 + 2 >= vertices.size())
    return {0.0f, 0.0f, 0.0f};

  const float ax = vertices[p1] - vertices[p0];
  const float ay = vertices[p1 + 1] - vertices[p0 + 1];
  const float az = vertices[p1 + 2] - vertices[p0 + 2];
  const float bx = vertices[p2] - vertices[p0];
  const float by = vertices[p2 + 1] - vertices[p0 + 1];
  const float bz = vertices[p2 + 2] - vertices[p0 + 2];

  float nx = ay * bz - az * by;
  float ny = az * bx - ax * bz;
  float nz = ax * by - ay * bx;
  const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
  if (len <= 1e-6f)
    return {0.0f, 0.0f, 0.0f};

  nx /= len;
  ny /= len;
  nz /= len;
  return {nx, ny, nz};
}

static std::vector<uint32_t>
// Builds and returns wireframe Indices.
BuildWireframeIndices(const std::vector<float> &vertices,
                      const std::vector<uint32_t> &triangleIndices,
                      bool includeCoplanarEdges) {
  static constexpr float kCreaseAngleDeg = 5.0f;
  static constexpr float kPi = 3.14159265358979323846f;
  const float creaseDotThreshold = std::cos(kCreaseAngleDeg * kPi / 180.0f);

  std::unordered_map<EdgeKey, EdgeInfo, EdgeKeyHash> edges;
  edges.reserve(triangleIndices.size());

  auto registerEdge = [&](uint32_t i, uint32_t j,
                          const std::array<float, 3> &faceNormal) {
    const EdgeKey key = {std::min(i, j), std::max(i, j)};
    EdgeInfo &info = edges[key];
    ++info.count;
    if (info.count == 1)
      info.firstFaceNormal = faceNormal;
    else if (info.count == 2)
      info.secondFaceNormal = faceNormal;
  };

  for (size_t i = 0; i + 2 < triangleIndices.size(); i += 3) {
    const uint32_t i0 = triangleIndices[i];
    const uint32_t i1 = triangleIndices[i + 1];
    const uint32_t i2 = triangleIndices[i + 2];
    const std::array<float, 3> faceNormal =
        BuildFaceNormal(vertices, i0, i1, i2);

    registerEdge(i0, i1, faceNormal);
    registerEdge(i1, i2, faceNormal);
    registerEdge(i2, i0, faceNormal);
  }

  std::vector<uint32_t> lineIndices;
  lineIndices.reserve(edges.size() * 2u);
  for (const auto &[edge, info] : edges) {
    if (info.count == 1) {
      lineIndices.push_back(edge.a);
      lineIndices.push_back(edge.b);
      continue;
    }

    if (info.count == 2) {
      if (includeCoplanarEdges) {
        lineIndices.push_back(edge.a);
        lineIndices.push_back(edge.b);
        continue;
      }
      const float dot = info.firstFaceNormal[0] * info.secondFaceNormal[0] +
                        info.firstFaceNormal[1] * info.secondFaceNormal[1] +
                        info.firstFaceNormal[2] * info.secondFaceNormal[2];
      if (dot < creaseDotThreshold) {
        lineIndices.push_back(edge.a);
        lineIndices.push_back(edge.b);
      }
    }
  }
  return lineIndices;
}

// Computes and returns string.
static uint32_t HashString(std::string_view value) {
  uint32_t hash = 2166136261u;
  for (unsigned char c : value) {
    hash ^= c;
    hash *= 16777619u;
  }
  return hash;
}

// Converts to RGB.
static std::array<float, 3> HsvToRgb(float h, float s, float v) {
  const float c = v * s;
  const float hh = h * 6.0f;
  const float x = c * (1.0f - std::fabs(std::fmod(hh, 2.0f) - 1.0f));
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;

  if (hh >= 0.0f && hh < 1.0f) {
    r = c;
    g = x;
  } else if (hh >= 1.0f && hh < 2.0f) {
    r = x;
    g = c;
  } else if (hh >= 2.0f && hh < 3.0f) {
    g = c;
    b = x;
  } else if (hh >= 3.0f && hh < 4.0f) {
    g = x;
    b = c;
  } else if (hh >= 4.0f && hh < 5.0f) {
    r = x;
    b = c;
  } else {
    r = c;
    b = x;
  }

  const float m = v - c;
  return {r + m, g + m, b + m};
}

// Creates and returns deterministic Color.
static std::array<float, 3> MakeDeterministicColor(std::string_view key) {
  if (key.empty())
    key = "default";
  uint32_t hash = HashString(key);
  float hue = static_cast<float>(hash % 360u) / 360.0f;
  float sat = 0.55f + static_cast<float>((hash >> 8) & 0xFFu) / 255.0f * 0.35f;
  float val = 0.7f + static_cast<float>((hash >> 16) & 0xFFu) / 255.0f * 0.25f;
  return HsvToRgb(hue, sat, val);
}

// Computes and returns symbol Bounds.
static SymbolBounds ComputeSymbolBounds(const CommandBuffer &buffer) {
  SymbolBounds bounds{};
  bool hasPoint = false;

  auto addPoint = [&](float x, float y) {
    if (!hasPoint) {
      bounds.min = {x, y};
      bounds.max = {x, y};
      hasPoint = true;
      return;
    }
    bounds.min.x = std::min(bounds.min.x, x);
    bounds.min.y = std::min(bounds.min.y, y);
    bounds.max.x = std::max(bounds.max.x, x);
    bounds.max.y = std::max(bounds.max.y, y);
  };

  auto addPointWithPadding = [&](float x, float y, float padding) {
    if (padding <= 0.0f) {
      addPoint(x, y);
      return;
    }
    addPoint(x - padding, y - padding);
    addPoint(x + padding, y + padding);
  };

  auto addPoints = [&](const std::vector<float> &points, float padding) {
    for (size_t i = 0; i + 1 < points.size(); i += 2)
      addPointWithPadding(points[i], points[i + 1], padding);
  };

  for (const auto &cmd : buffer.commands) {
    if (const auto *line = std::get_if<LineCommand>(&cmd)) {
      float padding = line->stroke.width * 0.5f;
      addPointWithPadding(line->x0, line->y0, padding);
      addPointWithPadding(line->x1, line->y1, padding);
    } else if (const auto *polyline = std::get_if<PolylineCommand>(&cmd)) {
      float padding = polyline->stroke.width * 0.5f;
      addPoints(polyline->points, padding);
    } else if (const auto *poly = std::get_if<PolygonCommand>(&cmd)) {
      float padding = poly->stroke.width * 0.5f;
      addPoints(poly->points, padding);
    } else if (const auto *rect = std::get_if<RectangleCommand>(&cmd)) {
      float padding = rect->stroke.width * 0.5f;
      addPoint(rect->x - padding, rect->y - padding);
      addPoint(rect->x + rect->w + padding, rect->y - padding);
      addPoint(rect->x + rect->w + padding, rect->y + rect->h + padding);
      addPoint(rect->x - padding, rect->y + rect->h + padding);
    } else if (const auto *circle = std::get_if<CircleCommand>(&cmd)) {
      float padding = circle->stroke.width * 0.5f;
      float radius = circle->radius + padding;
      addPoint(circle->cx - radius, circle->cy - radius);
      addPoint(circle->cx + radius, circle->cy + radius);
    }
  }

  if (!hasPoint) {
    bounds.min = {};
    bounds.max = {};
  }
  return bounds;
}

// Converts to R G B.
static bool HexToRGB(const std::string &hex, float &r, float &g, float &b) {
  if (hex.size() != 7 || hex[0] != '#')
    return false;
  unsigned int value = 0;
  std::istringstream iss(hex.substr(1));
  iss >> std::hex >> value;
  if (iss.fail())
    return false;
  r = ((value >> 16) & 0xFF) / 255.0f;
  g = ((value >> 8) & 0xFF) / 255.0f;
  b = (value & 0xFF) / 255.0f;
  return true;
}

// Handles g B To Hex.
static std::string RGBToHex(const std::array<float, 3> &rgb) {
  auto toByte = [](float channel) {
    const float clamped = std::max(0.0f, std::min(1.0f, channel));
    return static_cast<int>(std::lround(clamped * 255.0f));
  };

  std::ostringstream stream;
  stream << '#' << std::uppercase << std::hex << std::setfill('0')
         << std::setw(2) << toByte(rgb[0]) << std::setw(2) << toByte(rgb[1])
         << std::setw(2) << toByte(rgb[2]);
  return stream.str();
}

// Converts to Array.
static void MatrixToArray(const Matrix &m, float out[16]) {
  out[0] = m.u[0];
  out[1] = m.u[1];
  out[2] = m.u[2];
  out[3] = 0.0f;
  out[4] = m.v[0];
  out[5] = m.v[1];
  out[6] = m.v[2];
  out[7] = 0.0f;
  out[8] = m.w[0];
  out[9] = m.w[1];
  out[10] = m.w[2];
  out[11] = 0.0f;
  out[12] = m.o[0];
  out[13] = m.o[1];
  out[14] = m.o[2];
  out[15] = 1.0f;
}

struct CullingSettings {
  bool enabled = true;
  float minPixels3D = 2.0f;
  float minPixels2D = 1.0f;
};

// Returns culling Settings3D.
static CullingSettings GetCullingSettings3D(const ConfigManager &cfg) {
  CullingSettings s{};
  s.enabled = cfg.GetFloat("render_culling_enabled") >= 0.5f;
  s.minPixels3D = std::max(0.0f, cfg.GetFloat("render_culling_min_pixels_3d"));
  s.minPixels2D = std::max(0.0f, cfg.GetFloat("render_culling_min_pixels_2d"));
  return s;
}

// Transforms and returns point.
static std::array<float, 3> TransformPoint(const Matrix &m,
                                           const std::array<float, 3> &p) {
  return {m.u[0] * p[0] + m.v[0] * p[1] + m.w[0] * p[2] + m.o[0],
          m.u[1] * p[0] + m.v[1] * p[1] + m.w[1] * p[2] + m.o[1],
          m.u[2] * p[0] + m.v[2] * p[1] + m.w[2] * p[2] + m.o[2]};
}

// Builds and returns instance Transform2D.
static Transform2D BuildInstanceTransform2D(const Matrix &m,
                                            Viewer2DView view) {
  Transform2D t{};
  switch (view) {
  case Viewer2DView::Top:
  case Viewer2DView::Bottom:
    t.a = m.u[0];
    t.b = m.u[1];
    t.c = m.v[0];
    t.d = m.v[1];
    t.tx = m.o[0];
    t.ty = m.o[1];
    break;
  case Viewer2DView::Front:
    t.a = m.u[0];
    t.b = m.u[2];
    t.c = m.w[0];
    t.d = m.w[2];
    t.tx = m.o[0];
    t.ty = m.o[2];
    break;
  case Viewer2DView::Side:
    t.a = -m.v[1];
    t.b = m.v[2];
    t.c = -m.w[1];
    t.d = m.w[2];
    t.tx = -m.o[1];
    t.ty = m.o[2];
    break;
  }
  return t;
}

// Maps a 3D point expressed in meters to the 2D canvas coordinates used by the
// simplified viewer. The mapping mirrors the orthographic camera setup in
// Render() so exporters can rebuild the same projection.
std::array<float, 2>
// Projects and returns to Canvas.
Viewer3DController::ProjectToCanvas(const std::array<float, 3> &p) const {
  switch (m_impl->captureView) {
  case Viewer2DView::Top:
    return {p[0], p[1]};
  case Viewer2DView::Bottom:
    return {p[0], p[1]};
  case Viewer2DView::Front:
    return {p[0], p[2]};
  case Viewer2DView::Side:
    // The side camera looks towards +X with +Z as the up vector, which makes
    // the screen X axis point towards -Y in world space. Mirror the Y
    // coordinate accordingly so the recorded commands match the on-screen
    // orientation used by the 2D viewer.
    return {-p[1], p[2]};
  }
  return {p[0], p[1]};
}

// Records line.
void Viewer3DController::RecordLine(const std::array<float, 3> &a,
                                    const std::array<float, 3> &b,
                                    const CanvasStroke &stroke) const {
  if (!m_impl->captureCanvas)
    return;
  auto p0 = ProjectToCanvas(a);
  auto p1 = ProjectToCanvas(b);
  m_impl->captureCanvas->DrawLine(p0[0], p0[1], p1[0], p1[1], stroke);
}

// Records polyline.
void Viewer3DController::RecordPolyline(
    const std::vector<std::array<float, 3>> &points,
    const CanvasStroke &stroke) const {
  if (!m_impl->captureCanvas || points.size() < 2)
    return;
  std::vector<float> flat;
  flat.reserve(points.size() * 2);
  for (const auto &p : points) {
    auto q = ProjectToCanvas(p);
    flat.push_back(q[0]);
    flat.push_back(q[1]);
  }
  m_impl->captureCanvas->DrawPolyline(flat, stroke);
}

// Records polygon.
void Viewer3DController::RecordPolygon(
    const std::vector<std::array<float, 3>> &points, const CanvasStroke &stroke,
    const CanvasFill *fill) const {
  if (!m_impl->captureCanvas || points.size() < 3)
    return;
  std::vector<float> flat;
  flat.reserve(points.size() * 2);
  for (const auto &p : points) {
    auto q = ProjectToCanvas(p);
    flat.push_back(q[0]);
    flat.push_back(q[1]);
  }
  m_impl->captureCanvas->DrawPolygon(flat, stroke, fill);
}

// Records text.
void Viewer3DController::RecordText(float x, float y, const std::string &text,
                                    const CanvasTextStyle &style) const {
  if (!m_impl->captureCanvas)
    return;
  m_impl->captureCanvas->DrawText(x, y, text, style);
}

// Reads and classifies the ID-buffer pick result at the requested pixel.
ISelectionContext::PickReadResult Viewer3DController::ReadPickUuidAtDetailed(
    int mouseX, int mouseY, int width, int height,
    const std::unordered_set<std::string> &hiddenLayers, std::string &outUuid) {
  if (!m_impl->idPickPass) {
    outUuid.clear();
    return ISelectionContext::PickReadResult::Unavailable;
  }

  switch (m_impl->idPickPass->ReadUuidAtDetailed(mouseX, mouseY, width, height,
                                                 hiddenLayers, outUuid)) {
  case IdPickPass::ReadResult::Hit:
    return ISelectionContext::PickReadResult::Hit;
  case IdPickPass::ReadResult::Miss:
    return ISelectionContext::PickReadResult::Miss;
  case IdPickPass::ReadResult::Unavailable:
    return ISelectionContext::PickReadResult::Unavailable;
  }

  outUuid.clear();
  return ISelectionContext::PickReadResult::Unavailable;
}

// Reads and returns pick UUID At.
bool Viewer3DController::ReadPickUuidAt(
    int mouseX, int mouseY, int width, int height,
    const std::unordered_set<std::string> &hiddenLayers, std::string &outUuid) {
  return ReadPickUuidAtDetailed(mouseX, mouseY, width, height, hiddenLayers,
                                outUuid) ==
         ISelectionContext::PickReadResult::Hit;
}

// Handles d Controller.
Viewer3DController::Viewer3DController()
    : m_impl(std::make_unique<Impl>()),
      m_resourceSyncState(m_impl->resourceSyncState),
      m_fixtureBounds(m_impl->fixtureBounds),
      m_trussBounds(m_impl->trussBounds), m_objectBounds(m_impl->objectBounds),
      m_highlightUuid(m_impl->highlightUuid),
      m_groupHighlightUuids(m_impl->groupHighlightUuids),
      m_selectedUuids(m_impl->selectedUuids),
      m_primarySelectedUuids(m_impl->primarySelectedUuids),
      m_captureCanvas(m_impl->captureCanvas),
      m_captureView(m_impl->captureView),
      m_captureIncludeGrid(m_impl->captureIncludeGrid),
      m_captureOnly(m_impl->captureOnly),
      m_captureUseSymbols(m_impl->captureUseSymbols),
      m_bottomSymbolCache(m_impl->bottomSymbolCache) {
  m_impl->sceneRenderer = std::make_unique<SceneRenderer>(*this);
  m_impl->sketchPostProcessPass = std::make_unique<SketchPostProcessPass>();
  m_impl->visibilitySystem = std::make_unique<VisibilitySystem>(*this);
  m_impl->selectionSystem = std::make_unique<SelectionSystem>(*this);
  m_impl->idPickPass = std::make_unique<IdPickPass>(*this);
  m_impl->labelRenderSystem = std::make_unique<LabelRenderSystem>(*this);
  // Actual initialization of OpenGL-dependent resources is delayed
  // until a valid context is available.
}

// Releases 3D viewer controller resources and rendering state.
Viewer3DController::~Viewer3DController() {
  ClearRuntimeMeshes();
  for (auto &[path, mesh] : m_impl->resourceSyncState.loadedMeshes) {
    (void)path;
    ReleaseMeshBuffers(mesh);
  }
  if (m_impl->vg)
    nvgDeleteGL2(m_impl->vg);
}

// Handles g L.
void Viewer3DController::InitializeGL() {
  if (m_impl->vg)
    return; // Already initialized

  m_impl->vg = nvgCreateGL2(NVG_ANTIALIAS | NVG_STENCIL_STROKES);
  if (m_impl->vg) {
    // Windows uses Arial (C:/Windows/Fonts/arial.ttf); Linux uses
    // DejaVuSans (/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf) for NanoVG
    // labels.
    std::vector<fs::path> fontPaths = {
#ifdef _WIN32
        "C:/Windows/Fonts/arial.ttf",
#endif
#ifdef __APPLE__
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/Library/Fonts/Arial.ttf",
#endif
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
    std::vector<fs::path> boldFontPaths = {
#ifdef _WIN32
        "C:/Windows/Fonts/arialbd.ttf",
#endif
#ifdef __APPLE__
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
        "/Library/Fonts/Arial Bold.ttf",
#endif
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"};

    const fs::path resourceRoot = ProjectUtils::GetResourceRoot();
    std::vector<fs::path> bundledFontPaths;
    std::vector<fs::path> bundledBoldFontPaths;
    if (!resourceRoot.empty()) {
      bundledFontPaths.emplace_back(resourceRoot / "fonts" /
                                    "PerastageSans.ttf");
      bundledBoldFontPaths.emplace_back(resourceRoot / "fonts" /
                                        "PerastageSans-Bold.ttf");
    }

    auto loadFontFromPaths = [&](const std::vector<fs::path> &paths,
                                 const char *name, int &target) -> bool {
      std::error_code ec;
      for (const auto &path : paths) {
        if (path.empty())
          continue;
        if (fs::exists(path, ec)) {
          std::string pathString = path.string();
          target = nvgCreateFont(m_impl->vg, name, pathString.c_str());
          if (target >= 0)
            return true;
        }
        ec.clear();
      }
      return false;
    };

    loadFontFromPaths(fontPaths, "sans", m_impl->font);
    loadFontFromPaths(boldFontPaths, "sans-bold", m_impl->fontBold);

#ifdef __APPLE__
    if (m_impl->font < 0 && !bundledFontPaths.empty()) {
      Logger::Instance().Log(
          "Failed to load system font for labels; trying bundled font");
    }
    if (m_impl->fontBold < 0 && !bundledBoldFontPaths.empty()) {
      Logger::Instance().Log(
          "Failed to load system bold font for labels; trying bundled font");
    }
#endif

    if (m_impl->font < 0)
      loadFontFromPaths(bundledFontPaths, "sans", m_impl->font);
    if (m_impl->fontBold < 0)
      loadFontFromPaths(bundledBoldFontPaths, "sans-bold", m_impl->fontBold);
    if (m_impl->fontBold < 0)
      m_impl->fontBold = m_impl->font;
    if (m_impl->font < 0)
      Logger::Instance().Log("Failed to load font for labels");
    if (m_impl->fontBold < 0)
      Logger::Instance().Log("Failed to load bold font for labels");
  } else {
    Logger::Instance().Log("Failed to create NanoVG context");
  }
}

// Sets highlight UUID.
void Viewer3DController::SetHighlightUuid(const std::string &uuid) {
  m_impl->selectionSystem->SetHighlightUuid(uuid);
}

// Sets selected UUIDs.
void Viewer3DController::SetSelectedUuids(
    const std::vector<std::string> &uuids) {
  m_impl->selectionSystem->SetSelectedUuids(uuids);
}

// Sets selected UUIDs and the subset selected directly in source tables.
void Viewer3DController::SetSelectedUuids(
    const std::vector<std::string> &uuids,
    const std::vector<std::string> &primaryUuids) {
  ReplaceSelectedUuids(uuids, primaryUuids);
}

// Applies highlight UUID.
void Viewer3DController::ApplyHighlightUuid(const std::string &uuid) {
  m_impl->highlightUuid = uuid;
  m_impl->groupHighlightUuids.clear();
  for (const auto &groupUuid : scene_grouping::ExpandHoverForGroupHighlights(
           ConfigManager::Get().GetScene(), uuid,
           selection_movement_settings::LoadInteractiveTransformPolicy(
               ConfigManager::Get()))) {
    m_impl->groupHighlightUuids.insert(groupUuid);
  }
}

// Replaces selected UUIDs.
void Viewer3DController::ReplaceSelectedUuids(
    const std::vector<std::string> &uuids) {
  ReplaceSelectedUuids(uuids, uuids);
}

// Replaces selected UUIDs while preserving directly selected UUIDs separately.
void Viewer3DController::ReplaceSelectedUuids(
    const std::vector<std::string> &uuids,
    const std::vector<std::string> &primaryUuids) {
  m_impl->selectedUuids.clear();
  for (const auto &u : uuids)
    m_impl->selectedUuids.insert(u);
  m_impl->primarySelectedUuids.clear();
  for (const auto &u : primaryUuids)
    m_impl->primarySelectedUuids.insert(u);
}

const Viewer3DController::BoundingBox *
// Finds and returns fixture Bounds.
Viewer3DController::FindFixtureBounds(const std::string &uuid) const {
  auto it = m_impl->fixtureBounds.find(uuid);
  return it == m_impl->fixtureBounds.end() ? nullptr : &it->second;
}

const Viewer3DController::BoundingBox *
// Finds and returns truss Bounds.
Viewer3DController::FindTrussBounds(const std::string &uuid) const {
  auto it = m_impl->trussBounds.find(uuid);
  return it == m_impl->trussBounds.end() ? nullptr : &it->second;
}

const Viewer3DController::BoundingBox *
// Finds and returns object Bounds.
Viewer3DController::FindObjectBounds(const std::string &uuid) const {
  auto it = m_impl->objectBounds.find(uuid);
  return it == m_impl->objectBounds.end() ? nullptr : &it->second;
}

// Ensures bounds Computed is available.
bool Viewer3DController::EnsureBoundsComputed(
    const std::string &uuid, ItemType type,
    const std::unordered_set<std::string> &hiddenLayers) {
  return m_impl->visibilitySystem->EnsureBoundsComputed(uuid, type,
                                                        hiddenLayers);
}

// Loads meshes or GDTF models referenced by scene objects. Called when the
// scene is updated.
void Viewer3DController::Update() {
  MarkResourceSyncPending();
  UpdateFrameStateLightweight();
}

// Updates frame State Lightweight.
void Viewer3DController::UpdateFrameStateLightweight() {
  ConfigManager &cfg = ConfigManager::Get();
  const auto hiddenLayers = ControllerSnapshotHiddenLayers(cfg);
  const auto hiddenFixtureTypes = cfg.GetHiddenFixtureTypes();
  if (hiddenLayers != m_impl->lastHiddenLayers) {
    Logger::Instance().Log("visibility dirty reason: hidden layers changed vs "
                           "last frame snapshot");
    m_impl->visibilityChangedDirty = true;
    MarkResourceSyncPending();
  }
  if (hiddenFixtureTypes != m_impl->lastHiddenFixtureTypes) {
    Logger::Instance().Log("visibility dirty reason: hidden fixture types "
                           "changed vs last frame snapshot");
    m_impl->visibilityChangedDirty = true;
    MarkResourceSyncPending();
  }

  const size_t mutationRevision = cfg.GetRenderRevision();
  if (!m_impl->hasSceneMutationRevision ||
      mutationRevision != m_impl->sceneMutationRevision) {
    Logger::Instance().Log("visibility dirty reason: scene layer membership "
                           "changed vs last frame snapshot");
    m_impl->sceneMutationRevision = mutationRevision;
    m_impl->hasSceneMutationRevision = true;
    m_impl->visibilityChangedDirty = true;
    ControllerInvalidateVisibleSetLayerCandidateCacheOwnership(
        m_impl->layerVisibleCandidatesSceneVersion);
    MarkResourceSyncPending();
  }
}

// Clears cached scene-entry pointers before the owning scene containers change.
void Viewer3DController::PrepareForSceneReplacement() {
  m_impl->sceneReplacementActive.store(true, std::memory_order_release);
  m_resourceSyncState.workBudget.Cancel();
  m_resourceSyncState.workRequests.Clear();
  m_resourceSyncState.visibleFixtureInstances.clear();
  m_resourceSyncState.resourcesFailed = 0;
  m_resourceSyncState.runtimeMeshes.CancelPending();
  m_resourceSyncState.resolvedObjectParts.clear();
  std::lock_guard<std::mutex> lock(m_impl->sortedListsMutex);
  m_impl->sortedFixtures.clear();
  m_impl->sortedTrusses.clear();
  m_impl->sortedObjects.clear();
  m_impl->visibleSortedFixtures.clear();
  m_impl->visibleSortedTrusses.clear();
  m_impl->visibleSortedObjects.clear();
  m_impl->sortedListsDirty = true;
  m_impl->sceneChangedDirty = true;
  m_impl->visibilityChangedDirty = true;
  m_impl->hasSceneMutationRevision = false;
  ControllerInvalidateVisibleSetLayerCandidateCacheOwnership(
      m_impl->layerVisibleCandidatesSceneVersion);
  MarkResourceSyncPending();
}

// Allows rendering to resume after the replacement scene is fully installed.
void Viewer3DController::CompleteSceneReplacement() {
  m_impl->sceneReplacementActive.store(false, std::memory_order_release);
  MarkResourceSyncPending();
}

// Invalidates transform-dependent bounds and visible sorting after scene movement.
void Viewer3DController::MarkSceneTransformsDirty() {
  std::lock_guard<std::mutex> lock(m_impl->sortedListsMutex);
  m_impl->sceneChangedDirty = true;
  m_impl->sortedListsDirty = true;
  MarkResourceSyncPending();
}

// Marks resource Sync Pending.
void Viewer3DController::MarkResourceSyncPending() {
  ++m_impl->resourceSyncGeneration;
  m_impl->resourceSyncPending.store(true, std::memory_order_relaxed);
}
// Navigation settling resumes the cursor without rebuilding its generation.
void Viewer3DController::ResumeResourceSync() {
  m_impl->resourceSyncPending.store(true, std::memory_order_relaxed);
}

// Checks whether resource Sync Pending.
bool Viewer3DController::IsResourceSyncPending() const {
  return m_impl->resourceSyncPending.load(std::memory_order_relaxed);
}

// Consumes and returns resource Sync Pending.
bool Viewer3DController::ConsumeResourceSyncPending() {
  return m_impl->resourceSyncPending.exchange(false, std::memory_order_relaxed);
}

// Resets debug Per Frame Counters.
void Viewer3DController::ResetDebugPerFrameCounters() {
  RefreshModelDetailPreferences();
  m_impl->updateResourcesCallsPerFrame = 0;
  m_resourceSyncState.meshResolvedThisFrame = false;
}

// Returns debug Update Resources Calls Per Frame.
int Viewer3DController::GetDebugUpdateResourcesCallsPerFrame() const {
  return m_impl->updateResourcesCallsPerFrame;
}

// Updates resources If Dirty.
void Viewer3DController::UpdateResourcesIfDirty(bool progressive, bool deferBounds) {
  performance::Scope placementMetric(performance::Work::PlacementResources,
                                     performance::PlacementEnabled());
  if (m_impl->sceneReplacementActive.load(std::memory_order_acquire))
    return;
  ++m_impl->updateResourcesCallsPerFrame;

  ConfigManager &cfg = ConfigManager::Get();
  const auto hiddenLayers = ControllerSnapshotHiddenLayers(cfg);
  const std::string &base = cfg.GetScene().basePath;
  const size_t generation = m_impl->resourceSyncGeneration.load(std::memory_order_relaxed);
  const bool rebuildInputs = !progressive ||
      m_resourceSyncState.lastRequestGeneration != generation ||
      m_resourceSyncState.lastSceneBasePath != base;

  const auto &trusses = SceneDataManager::Instance().GetTrusses();
  const auto &objects = SceneDataManager::Instance().GetSceneObjects();
  const auto &fixtures = SceneDataManager::Instance().GetFixtures();

  std::vector<const std::pair<const std::string, Truss> *> sceneTrusses;
  std::vector<const std::pair<const std::string, SceneObject> *> sceneObjects;
  std::vector<const std::pair<const std::string, Fixture> *> sceneFixtures;
  std::vector<const std::pair<const std::string, Truss> *> visibleTrusses;
  std::vector<const std::pair<const std::string, SceneObject> *> visibleObjects;
  std::vector<const std::pair<const std::string, Fixture> *> visibleFixtures;
  if (rebuildInputs) {
    sceneTrusses.reserve(trusses.size());
    sceneObjects.reserve(objects.size());
    sceneFixtures.reserve(fixtures.size());
    visibleTrusses.reserve(trusses.size());
    visibleObjects.reserve(objects.size());
    visibleFixtures.reserve(fixtures.size());
    for (const auto &entry : trusses) {
      sceneTrusses.push_back(&entry);
      if (ControllerIsLayerVisibleCached(hiddenLayers, entry.second.layerUuid))
        visibleTrusses.push_back(&entry);
    }
    for (const auto &entry : objects) {
      sceneObjects.push_back(&entry);
      if (ControllerIsLayerVisibleCached(hiddenLayers, entry.second.layerUuid))
        visibleObjects.push_back(&entry);
    }
    for (const auto &entry : fixtures) {
      sceneFixtures.push_back(&entry);
      if (ControllerIsLayerVisibleCached(hiddenLayers, entry.second.layerUuid) &&
          cfg.IsFixtureTypeVisible(entry.second.typeName))
        visibleFixtures.push_back(&entry);
    }
  }

  ResourceSyncCallbacks callbacks;
  if (progressive) {
    callbacks.requestGeneration = generation;
    callbacks.maxResources = viewer3d::resources::ProgressiveLoadCadence::kMaximumResources;
    callbacks.timeBudget = viewer3d::resources::ProgressiveLoadCadence::kWorkSlice;
  }
  callbacks.setupMeshBuffers = [this](Mesh &mesh) { SetupMeshBuffers(mesh); };
  callbacks.releaseMeshBuffers = [this](Mesh &mesh) {
    ReleaseMeshBuffers(mesh);
    m_impl->modelBounds.clear();
  };
  callbacks.appendConsoleMessage = [](const std::string &msg) {
    if (ConsolePanel::Instance())
      ConsolePanel::Instance()->AppendMessage(wxString::FromUTF8(msg));
  };

  // Keep resource processing identical between normal viewing and symbol
  // capture.
  callbacks.meshProcessingOptions = viewer3d::resources::MeshProcessingOptions{
      .enableMeshOptimization = true, .enableDiskCache = true};

  const ResourceSyncResult syncResult = ResourceSyncSystem::Sync(
      base, sceneTrusses, sceneObjects, sceneFixtures, visibleTrusses,
      visibleObjects, visibleFixtures, m_impl->resourceSyncState, callbacks);

  if (syncResult.workPending)
    m_impl->resourceSyncPending.store(true, std::memory_order_relaxed);

  if (syncResult.sceneChanged) {
    Logger::Instance().Log(
        "scene dirty reason: resource sync signature changed to " +
        std::to_string(syncResult.sceneSignature));
    ++m_impl->sceneVersion;
    m_impl->sceneChangedDirty = true;
    std::lock_guard<std::mutex> lock(m_impl->sortedListsMutex);
    // Scene removals invalidate pointers stored in the sorted entry caches.
    // Clear them immediately so fast-interaction frames (which may defer the
    // rebuild) never dereference stale entries.
    m_impl->sortedObjects.clear();
    m_impl->sortedTrusses.clear();
    m_impl->sortedFixtures.clear();
    m_impl->sortedListsDirty = true;
  }
  if (syncResult.assetsChanged) {
    m_impl->assetsChangedDirty = true;
  }
  m_impl->lastHiddenLayers = hiddenLayers;
  m_impl->lastHiddenFixtureTypes = cfg.GetHiddenFixtureTypes();
  if (!deferBounds) SynchronizeResourceBounds();
}

// Coalesce world bounds and culling invalidation at presentation boundaries.
void Viewer3DController::SynchronizeResourceBounds() {
  performance::Scope placementMetric(performance::Work::PlacementBounds,
                                     performance::PlacementEnabled());
  ConfigManager &cfg = ConfigManager::Get();
  const auto hiddenLayers = ControllerSnapshotHiddenLayers(cfg);
  if (m_impl->assetsChangedDirty) {
    // New meshes replace fallback bounds even if the camera never moves.
    ++m_impl->sceneVersion;
  }
  BoundsCacheSystem::Context boundsContext{
      m_impl->resourceSyncState,      m_impl->modelBounds,
      m_impl->fixtureBounds,          m_impl->trussBounds,
      m_impl->objectBounds,           m_impl->boundsHiddenLayers,
      m_impl->sceneVersion,           m_impl->cachedVersion,
      m_impl->sceneChangedDirty,      m_impl->assetsChangedDirty,
      m_impl->visibilityChangedDirty, m_impl->sortedListsMutex,
      m_impl->sortedListsDirty};
  BoundsCacheSystem::RebuildIfDirty(boundsContext, hiddenLayers,
      cfg.GetScene().trusses, cfg.GetScene().sceneObjects, cfg.GetScene().fixtures);
}

// Attempts to build Layer Visible Candidates.


// Attempts to build Visible Set.
bool Viewer3DController::TryBuildVisibleSet(
    const ViewFrustumSnapshot &frustum, bool useFrustumCulling, float minPixels,
    const VisibleSet &layerVisibleCandidates, VisibleSet &out) const {
  return m_impl->visibilitySystem->TryBuildVisibleSet(
      frustum, useFrustumCulling, minPixels, layerVisibleCandidates, out);
}

// Returns visible Set.
const Viewer3DController::VisibleSet &Viewer3DController::GetVisibleSet(
    const ViewFrustumSnapshot &frustum,
    const std::unordered_set<std::string> &hiddenLayers, bool useFrustumCulling,
    float minPixels) const {
  return m_impl->visibilitySystem->GetVisibleSet(frustum, hiddenLayers,
                                                 useFrustumCulling, minPixels);
}

// Rebuilds visible Set Cache.
void Viewer3DController::RebuildVisibleSetCache() {
  m_impl->visibilitySystem->RebuildVisibleSetCache();
}

void Viewer3DController::RenderScene(bool wireframe, Viewer2DRenderMode mode,
                                     bool previewingTransforms, bool showFocusLines) {
  RenderScene(wireframe, mode, Viewer2DView::Top, true, 0, 0.35f, 0.35f,
              0.35f, false, false, false, previewingTransforms, showFocusLines);
}

// Renders all scene objects using their transformMatrix
void Viewer3DController::RenderScene(bool wireframe, Viewer2DRenderMode mode,
                                     Viewer2DView view, bool showGrid,
                                     int gridStyle, float gridR, float gridG,
                                     float gridB, bool gridOnTop,
                                     bool is2DViewer,
                                     bool preferPerastageSvgSymbolsForLayouts,
                                     bool previewingTransforms, bool showFocusLines) {
  if (m_impl->sceneReplacementActive.load(std::memory_order_acquire))
    return;
  ConfigManager &cfg = ConfigManager::Get();
  m_impl->activeRenderMode = mode;

  RenderFrameContext context;
  context.wireframe = wireframe;
  context.mode = mode;
  context.view = view;
  context.showGrid = showGrid;
  context.showAxes = !is2DViewer;
  context.gridStyle = gridStyle;
  context.gridR = gridR;
  context.gridG = gridG;
  context.gridB = gridB;
  context.gridOnTop = gridOnTop;
  context.is2DViewer = is2DViewer;
  context.showFocusLines = showFocusLines;
  context.preferPerastageSvgSymbolsForLayouts =
      preferPerastageSvgSymbolsForLayouts;

  m_impl->useAdaptiveLineProfile =
      cfg.GetFloat("viewer3d_adaptive_line_profile") >= 0.5f;

  const bool skipOutlinesWhenMoving =
      cfg.GetFloat("viewer3d_skip_outlines_when_moving") >= 0.5f;
  const bool skipCaptureWhenMoving =
      cfg.GetFloat("viewer3d_skip_capture_when_moving") >= 0.5f;

  context.fastInteractionMode = IsFastInteractionModeEnabled(cfg);

  // During camera movement we prioritize frame pacing: keep drawing the
  // scene and camera updates, but defer optional CPU/GPU work until the
  // interaction grace period ends in Viewer3DPanel::ShouldPauseHeavyTasks().
  context.skipOptionalWork =
      m_impl->cameraMoving && context.fastInteractionMode;
  context.skipCapture = context.skipOptionalWork && skipCaptureWhenMoving;
  context.skipOutlinesForCurrentFrame =
      context.skipOptionalWork && skipOutlinesWhenMoving;

  const bool isTopView = context.view == Viewer2DView::Top;
  const bool isFrontView = context.view == Viewer2DView::Front;
  const bool isSideView = context.view == Viewer2DView::Side;
  const bool isBottomView = context.view == Viewer2DView::Bottom;

  // View mode flags are grouped here so the rest of RenderScene remains a
  // straight orchestration flow.
  (void)isTopView;
  (void)isFrontView;
  (void)isSideView;
  (void)isBottomView;

  const CullingSettings culling = GetCullingSettings3D(cfg);

  // Enable culling in 2D through the visibility system's 2D projection path
  // instead of reusing the 3D depth-frustum reject that caused false negatives.
  // Moving trusses and scene objects can cross the frustum while their
  // committed bounds are still cached. Layer and fixture type filters remain active.
  context.useFrustumCulling = culling.enabled && !previewingTransforms;
  context.minCullingPixels =
      context.is2DViewer ? culling.minPixels2D : culling.minPixels3D;

  const bool isWireframeMode = context.mode == Viewer2DRenderMode::Wireframe;
  const bool isWhiteMode = context.mode == Viewer2DRenderMode::White;
  const bool isByFixtureTypeMode =
      context.mode == Viewer2DRenderMode::ByFixtureType;
  const bool isByLayerMode = context.mode == Viewer2DRenderMode::ByLayer;
  const bool isByUniverseMode = context.mode == Viewer2DRenderMode::ByUniverse;

  context.useLighting = !context.wireframe;
  context.useAmbientOcclusion =
      cfg.GetFloat("viewer3d_ambient_occlusion") >= 0.5f;
  context.ambientOcclusionStrength =
      cfg.GetFloat("viewer3d_ambient_occlusion_strength");

  const bool shouldDrawGrid = context.showGrid;
  const bool shouldDrawGridBeforeScene = shouldDrawGrid && !context.gridOnTop;
  const bool shouldDrawGridAfterScene = shouldDrawGrid && context.gridOnTop;

  context.drawGridBeforeScene = shouldDrawGridBeforeScene;
  context.drawGridAfterScene = shouldDrawGridAfterScene;

  context.colorByFixtureType = isByFixtureTypeMode;
  context.colorByLayer = isByLayerMode;
  context.colorByUniverse = isByUniverseMode;
  const Viewer3DRenderStyle renderStyle =
      ResolveRenderStyleForContext(cfg, context.is2DViewer);
  context.whiteModelStyle = IsWhiteModelRenderStyle(renderStyle);
  context.texturedStyle = IsTexturedRenderStyle(renderStyle);
  m_impl->whiteModelStyleEnabled = context.whiteModelStyle;
  m_impl->sketchStyleEnabled = renderStyle == Viewer3DRenderStyle::WhiteModel;
  context.sketchPostProcess = m_impl->sketchStyleEnabled;
  m_impl->pureWhiteStyleEnabled = renderStyle == Viewer3DRenderStyle::White;
  m_impl->texturedStyleEnabled = context.texturedStyle;

  // Keep explicit mode flags local to the context build step to avoid
  // branching logic in the render execution code path.
  (void)isWireframeMode;
  (void)isWhiteMode;

  const auto hiddenLayers = ControllerSnapshotHiddenLayers(cfg);
  context.hiddenLayers = hiddenLayers;

  RenderPipeline pipeline(*this);
  pipeline.Execute(context);
}

// Prepares and returns render Frame.
const Viewer3DController::VisibleSet &
Viewer3DController::PrepareRenderFrame(const RenderFrameContext &context,
                                       ViewFrustumSnapshot &frustum) {
  m_impl->skipOutlinesForCurrentFrame = context.skipOutlinesForCurrentFrame;

  int viewport[4] = {0, 0, 0, 0};
  double model[16] = {0.0};
  double proj[16] = {0.0};
  if (context.useFrustumCulling) {
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, model);
    glGetDoublev(GL_PROJECTION_MATRIX, proj);
  }

  {
    const auto &sceneObjects = SceneDataManager::Instance().GetSceneObjects();
    const auto &trusses = SceneDataManager::Instance().GetTrusses();
    const auto &fixtures = SceneDataManager::Instance().GetFixtures();

    std::lock_guard<std::mutex> lock(m_impl->sortedListsMutex);
    bool rebuiltSortedLists = false;
    const bool viewSortChanged =
        m_impl->sortedListsLastWas2D != context.is2DViewer ||
        (context.is2DViewer && m_impl->sortedListsLastView != context.view);
    if ((m_impl->sortedListsDirty || viewSortChanged) &&
        !context.skipOptionalWork) {
      performance::Scope metric(performance::Work::View2DSort,
                                context.is2DViewer && performance::viewer2DFrameActive);
      // Computes the transform-origin depth used by fixtures, trusses, and
      // fallback object sorting.
      const auto sortDepthKey = [&](const Matrix &transform) {
        if (!context.is2DViewer)
          return transform.o[2];
        switch (context.view) {
        case Viewer2DView::Top:
          return transform.o[2];
        case Viewer2DView::Bottom:
          return -transform.o[2];
        case Viewer2DView::Front:
          return -transform.o[1];
        case Viewer2DView::Side:
          return -transform.o[0];
        default:
          return transform.o[2];
        }
      };
      // Computes scene-object 2D sort depth from cached world bounds when
      // available.
      const auto sceneObjectSortDepthKey = [&](const auto *entry) {
        const auto &transform = entry->second.transform;
        if (!context.is2DViewer)
          return sortDepthKey(transform);

        const auto &uuid = entry->first;
        EnsureBoundsComputed(uuid, ItemType::SceneObject, context.hiddenLayers);
        const auto boundsIt = m_impl->objectBounds.find(uuid);
        if (boundsIt == m_impl->objectBounds.end())
          return sortDepthKey(transform);

        const auto &bounds = boundsIt->second;
        switch (context.view) {
        case Viewer2DView::Top:
          return bounds.max[2];
        case Viewer2DView::Bottom:
          return -bounds.min[2];
        case Viewer2DView::Front:
          return -bounds.max[1];
        case Viewer2DView::Side:
          return -bounds.max[0];
        default:
          return sortDepthKey(transform);
        }
      };
      std::unordered_map<std::string, float> sceneObjectSortDepthKeys;
      sceneObjectSortDepthKeys.reserve(sceneObjects.size());
      m_impl->sortedObjects.clear();
      m_impl->sortedObjects.reserve(sceneObjects.size());
      for (const auto &obj : sceneObjects) {
        m_impl->sortedObjects.push_back(&obj);
        sceneObjectSortDepthKeys.emplace(obj.first,
                                         sceneObjectSortDepthKey(&obj));
      }
      // Returns the precomputed scene-object sort depth for a sorted-list
      // entry.
      const auto sceneObjectSortDepth = [&](const auto *entry) {
        const auto keyIt = sceneObjectSortDepthKeys.find(entry->first);
        if (keyIt != sceneObjectSortDepthKeys.end())
          return keyIt->second;
        return sortDepthKey(entry->second.transform);
      };
      std::sort(m_impl->sortedObjects.begin(), m_impl->sortedObjects.end(),
                [&](const auto *a, const auto *b) {
                  return sceneObjectSortDepth(a) < sceneObjectSortDepth(b);
                });

      m_impl->sortedTrusses.clear();
      m_impl->sortedTrusses.reserve(trusses.size());
      for (const auto &t : trusses)
        m_impl->sortedTrusses.push_back(&t);
      std::sort(m_impl->sortedTrusses.begin(), m_impl->sortedTrusses.end(),
                [&](const auto *a, const auto *b) {
                  return sortDepthKey(a->second.transform) <
                         sortDepthKey(b->second.transform);
                });

      m_impl->sortedFixtures.clear();
      m_impl->sortedFixtures.reserve(fixtures.size());
      for (const auto &f : fixtures)
        m_impl->sortedFixtures.push_back(&f);
      std::sort(m_impl->sortedFixtures.begin(), m_impl->sortedFixtures.end(),
                [&](const auto *a, const auto *b) {
                  return sortDepthKey(a->second.transform) <
                         sortDepthKey(b->second.transform);
                });

      m_impl->sortedListsLastWas2D = context.is2DViewer;
      m_impl->sortedListsLastView = context.view;
      m_impl->sortedListsDirty = false;
      rebuiltSortedLists = true;
    }

    if (rebuiltSortedLists) {
      // If layer candidates were cached while sorted lists were temporarily
      // empty (for example during fast interaction), force a rebuild now.
      // Otherwise visibility cache could keep truss/object/fixture UUID lists
      // empty until a full scene reload increments sceneVersion.
      ControllerInvalidateVisibleSetLayerCandidateCacheOwnership(
          m_impl->layerVisibleCandidatesSceneVersion);
    }
  }

  std::copy(std::begin(viewport), std::end(viewport),
            std::begin(frustum.viewport));
  std::copy(std::begin(model), std::end(model), std::begin(frustum.model));
  std::copy(std::begin(proj), std::end(proj), std::begin(frustum.projection));
  frustum.is2DViewer = context.is2DViewer;
  frustum.view = context.view;

  performance::Scope visibility(performance::Work::View2DVisibility,
                                context.is2DViewer && performance::viewer2DFrameActive);
  return GetVisibleSet(frustum, context.hiddenLayers, context.useFrustumCulling,
                       context.minCullingPixels);
}

// Renders opaque Frame.
void Viewer3DController::RenderOpaqueFrame(const RenderFrameContext &context,
                                           const VisibleSet &visibleSet) {
  const bool wireframe = context.wireframe;
  const Viewer2DRenderMode mode = context.mode;
  const Viewer2DView view = context.view;

  if (context.useLighting)
    SetupBasicLighting(context.useAmbientOcclusion,
                       context.ambientOcclusionStrength,
                       context.whiteModelStyle);
  else
    glDisable(GL_LIGHTING);

  if (context.drawGridBeforeScene)
    DrawGrid(context.gridStyle, context.gridR, context.gridG, context.gridB,
             view);

  auto getTypeColor = [&](const Fixture &fixture) {
    std::array<float, 3> c;
    const FixtureVisualColorResult resolved = ResolveFixturePresentationColor(fixture);
    if (resolved.colorHex &&
        HexToRGB(*resolved.colorHex, c[0], c[1], c[2])) {
      m_impl->typeColors[fixture.gdtfSpec] = c;
      return c;
    }
    c = MakeDeterministicColor("type:" + fixture.gdtfSpec);
    m_impl->typeColors[fixture.gdtfSpec] = c;
    return c;
  };
  auto getLayerColor = [&](const std::string &key) {
    std::array<float, 3> c;
    auto opt = ConfigManager::Get().GetLayerColor(key);
    if (opt && HexToRGB(*opt, c[0], c[1], c[2])) {
      m_impl->layerColors[key] = c;
      return c;
    }
    c = MakeDeterministicColor("layer:" + key);
    m_impl->layerColors[key] = c;
    return c;
  };
  auto resolveSymbolView = [](Viewer2DView viewKind) {
    switch (viewKind) {
    case Viewer2DView::Top:
      return SymbolViewKind::Top;
    case Viewer2DView::Front:
      return SymbolViewKind::Front;
    case Viewer2DView::Side:
      return SymbolViewKind::Left;
    case Viewer2DView::Bottom:
    default:
      return SymbolViewKind::Bottom;
    }
  };
  auto getPickColor = [](const std::string &) {
    return std::array<float, 3>{1.0f, 1.0f, 1.0f};
  };

  OpaqueObjectPass::Render(*this, context, visibleSet, getLayerColor,
                           resolveSymbolView, getPickColor);
  OpaqueTrussPass::Render(*this, context, visibleSet, getLayerColor,
                          resolveSymbolView, getPickColor);
  OpaqueFixturePass::Render(*this, context, visibleSet, getTypeColor,
                            getLayerColor, resolveSymbolView, getPickColor);
  HoistSymbolRenderer::Render(*this, context);
}

// Renders overlay Frame.
void Viewer3DController::RenderOverlayFrame(const RenderFrameContext &context,
                                            const VisibleSet &visibleSet) {
  if (ShouldRenderSelectionOverlay(context.sketchPostProcess,
                                   context.wireframe, context.idOnlyPass))
    SelectionOverlayPass::Render(*this, context, visibleSet);
  if (context.drawGridAfterScene) {
    glDisable(GL_DEPTH_TEST);
    DrawGrid(context.gridStyle, context.gridR, context.gridG, context.gridB,
             context.view);
    glEnable(GL_DEPTH_TEST);
  }

  if (context.showAxes)
    DrawAxes();
}

// Finalizes render Frame.
void Viewer3DController::FinalizeRenderFrame() {
  m_impl->skipOutlinesForCurrentFrame = false;
  m_impl->sketchBasePassActive = false;
  if (m_impl->captureCanvas)
    m_impl->captureCanvas->SetSourceKey("unknown");
}

// Begins rendering the Sketch neutral base into its intermediate framebuffer.
bool Viewer3DController::BeginSketchPostProcess() {
  return m_impl->sketchPostProcessPass->Begin();
}

// Composites the Sketch tones and preserves opaque depth for later overlays.
void Viewer3DController::CompleteSketchPostProcess() {
  m_impl->sketchPostProcessPass->Composite();
}

// Selects whether mesh draws use the neutral Standard-lit Sketch base material.
void Viewer3DController::SetSketchBasePassActive(bool active) {
  m_impl->sketchBasePassActive = active;
}


// Sets dark Mode.
void Viewer3DController::SetDarkMode(bool enabled) {
  m_impl->darkMode = enabled;
}

// Sets interacting.
void Viewer3DController::SetInteracting(bool interacting) {
  m_impl->isInteracting = interacting;
}

// Sets camera Moving.
void Viewer3DController::SetCameraMoving(bool moving) {
  m_impl->cameraMoving = moving;
}

// Sets selection Outline Enabled.
void Viewer3DController::SetSelectionOutlineEnabled(bool enabled) {
  m_impl->showSelectionOutline2D = enabled;
}

// Sets capture Canvas.
void Viewer3DController::SetCaptureCanvas(ICanvas2D *canvas, Viewer2DView view,
                                          bool includeGrid,
                                          bool useSymbolInstancing, bool legendGeometry) {
  m_impl->captureCanvas = canvas;
  m_impl->captureView = view;
  m_impl->captureIncludeGrid = includeGrid;
  m_impl->captureUseSymbols = canvas && useSymbolInstancing;
  m_impl->captureLegendGeometry = canvas && legendGeometry;
}

bool Viewer3DController::IsCapturingLegendGeometry() const {
  return m_impl->captureLegendGeometry;
}
// Ensures mesh Gpu Buffers is available.
void Viewer3DController::EnsureMeshGpuBuffers(Mesh &mesh) {
  SetupMeshBuffers(mesh);
}

// Sets force Bottom View For Top Fixtures Override.
void Viewer3DController::SetForceBottomViewForTopFixturesOverride(
    const std::optional<bool> &value) {
  m_impl->forceBottomViewForTopFixturesOverride = value;
}

// Sets symbol Capture Render Profile Override.
void Viewer3DController::SetSymbolCaptureRenderProfileOverride(
    const std::optional<bool> &value) {
  m_impl->symbolCaptureRenderProfileOverride = value;
}

// Sets symbol Capture Include Coplanar Edges Override.
void Viewer3DController::SetSymbolCaptureIncludeCoplanarEdgesOverride(
    const std::optional<bool> &value) {
  if (m_impl->symbolCaptureIncludeCoplanarEdgesOverride == value)
    return;
  m_impl->symbolCaptureIncludeCoplanarEdgesOverride = value;

  for (auto &[path, mesh] : m_impl->resourceSyncState.loadedMeshes) {
    (void)path;
    ReleaseMeshBuffers(mesh);
  }
  for (auto &[path, objects] : m_impl->resourceSyncState.loadedGdtf) {
    (void)path;
    for (auto &obj : objects)
      ReleaseMeshBuffers(obj.mesh);
  }
  for (auto &[path, tree] : m_impl->resourceSyncState.loadedGdtfGeometryTrees) {
    (void)path;
    for (auto &node : tree.nodes) {
      if (node.hasMesh)
        ReleaseMeshBuffers(node.mesh);
    }
  }
  MarkResourceSyncPending();
}

std::optional<bool>
// Returns force Bottom View For Top Fixtures Override.
Viewer3DController::GetForceBottomViewForTopFixturesOverride() const {
  return m_impl->forceBottomViewForTopFixturesOverride;
}

std::optional<bool>
// Returns symbol Capture Render Profile Override.
Viewer3DController::GetSymbolCaptureRenderProfileOverride() const {
  return m_impl->symbolCaptureRenderProfileOverride;
}

// Checks whether symbol Capture Render Profile Enabled.
bool Viewer3DController::IsSymbolCaptureRenderProfileEnabled(
    Viewer2DRenderMode mode) const {
  if (m_impl->symbolCaptureRenderProfileOverride.has_value())
    return m_impl->symbolCaptureRenderProfileOverride.value();
  if (mode == Viewer2DRenderMode::ByFixtureType)
    return true;
  return ConfigManager::Get().GetFloat(
             "viewer3d_symbol_capture_render_profile") >= 0.5f;
}

// Checks whether camera Moving.
bool Viewer3DController::IsCameraMoving() const { return m_impl->cameraMoving; }

// Handles color.
std::array<float, 3> Viewer3DController::AdjustColor(float r, float g,
                                                     float b) const {
  if (!m_impl->darkMode)
    return {r, g, b};
  if (m_impl->activeRenderMode == Viewer2DRenderMode::Wireframe && r == 0.0f &&
      g == 0.0f && b == 0.0f)
    return {1.0f, 1.0f, 1.0f};
  return {r, g, b};
}

// Sets g L Color.
void Viewer3DController::SetGLColor(float r, float g, float b) const {
  auto adjusted = AdjustColor(r, g, b);
  glColor3f(adjusted[0], adjusted[1], adjusted[2]);
}

// Draws a solid cube centered at origin with given size and color
void Viewer3DController::DrawCube(float size, float r, float g, float b) {
  GLPrimitiveRenderer::DrawCube(
      size, r, g, b, m_impl->captureOnly,
      [this](float cr, float cg, float cb) { SetGLColor(cr, cg, cb); });
}

// Draws a wireframe cube centered at origin with given size and color
void Viewer3DController::DrawWireframeCube(
    float size, float r, float g, float b, Viewer2DRenderMode mode,
    const std::function<std::array<float, 3>(const std::array<float, 3> &)>
        &captureTransform,
    float lineWidthOverride, bool recordCapture) {
  float lineWidth = GetLineRenderProfile(m_impl->isInteracting,
                                         mode == Viewer2DRenderMode::Wireframe,
                                         m_impl->useAdaptiveLineProfile)
                        .lineWidth;
  if (IsSymbolCaptureRenderProfileEnabled(mode))
    lineWidth = 2.0f;
  GLPrimitiveRenderer::DrawWireframeCube(
      size, r, g, b, mode, captureTransform, lineWidth, lineWidthOverride,
      recordCapture, m_impl->captureOnly, m_impl->captureCanvas,
      [this](float cr, float cg, float cb) { SetGLColor(cr, cg, cb); },
      [this](const std::array<float, 3> &a, const std::array<float, 3> &b,
             const CanvasStroke &stroke) { RecordLine(a, b, stroke); });
}

// Draws a wireframe box whose origin sits at the left end of the span.
// The box extends along +X for the given length and is centered in Y/Z.
void Viewer3DController::DrawWireframeBox(
    float length, float height, float width, float r, float g, float b,
    bool highlight, bool groupHighlight, bool selected, bool wireframe,
    Viewer2DRenderMode mode,
    const std::function<std::array<float, 3>(const std::array<float, 3> &)>
        &captureTransform) {
  float lineWidth = GetLineRenderProfile(m_impl->isInteracting,
                                         mode == Viewer2DRenderMode::Wireframe,
                                         m_impl->useAdaptiveLineProfile)
                        .lineWidth;
  if (IsSymbolCaptureRenderProfileEnabled(mode))
    lineWidth = 2.0f;
  GLPrimitiveRenderer::DrawWireframeBox(
      length, height, width, r, g, b, highlight, groupHighlight, selected,
      wireframe, mode, captureTransform, m_impl->skipOutlinesForCurrentFrame,
      m_impl->showSelectionOutline2D, m_impl->captureOnly,
      m_impl->captureCanvas, lineWidth,
      [this](float cr, float cg, float cb) { SetGLColor(cr, cg, cb); },
      [this](const std::array<float, 3> &a, const std::array<float, 3> &b,
             const CanvasStroke &stroke) { RecordLine(a, b, stroke); });
}

// Draws a colored cube. If selected or highlighted it is tinted
// in cyan or green respectively instead of its original color.
void Viewer3DController::DrawCubeWithOutline(
    float size, float r, float g, float b, bool highlight, bool groupHighlight,
    bool selected, float cx, float cy, float cz, bool wireframe,
    Viewer2DRenderMode mode,
    const std::function<std::array<float, 3>(const std::array<float, 3> &)>
        &captureTransform) {
  (void)cx;
  (void)cy;
  (void)cz;

  float lineWidth = GetLineRenderProfile(m_impl->isInteracting,
                                         mode == Viewer2DRenderMode::Wireframe,
                                         m_impl->useAdaptiveLineProfile)
                        .lineWidth;
  if (IsSymbolCaptureRenderProfileEnabled(mode))
    lineWidth = 2.0f;
  GLPrimitiveRenderer::DrawCubeWithOutline(
      size, r, g, b, highlight, groupHighlight, selected, wireframe, mode,
      captureTransform, m_impl->skipOutlinesForCurrentFrame,
      m_impl->showSelectionOutline2D, m_impl->captureOnly,
      m_impl->captureCanvas, lineWidth,
      [this](float cr, float cg, float cb) { SetGLColor(cr, cg, cb); },
      [this](const std::array<float, 3> &a, const std::array<float, 3> &b,
             const CanvasStroke &stroke) { RecordLine(a, b, stroke); },
      [this](const std::vector<std::array<float, 3>> &points,
             const CanvasStroke &stroke,
             const CanvasFill *fill) { RecordPolygon(points, stroke, fill); });
}

// Configures mesh Buffers.
void Viewer3DController::SetupMeshBuffers(Mesh &mesh) {
  if (mesh.vertices.empty() || mesh.indices.empty() || !HasValidTriangleIndices(mesh))
    return;

  performance::Scope metric(performance::Work::GpuUpload);
  const bool hasVertexBufferSupport = GLEW_VERSION_1_5;
  const bool hasVertexArraySupport =
      GLEW_VERSION_3_0 || GLEW_ARB_vertex_array_object;
  if (!hasVertexBufferSupport || !hasVertexArraySupport) {
    Logger::Instance().Log("Viewer3DController: OpenGL buffer functions are "
                           "unavailable; skipping mesh GPU buffer setup.");
    mesh.buffersReady = false;
    return;
  }

  if (mesh.buffersReady)
    ReleaseMeshBuffers(mesh);

  EnsureOutwardWinding(mesh);

  if (mesh.normals.size() < mesh.vertices.size())
    ComputeNormals(mesh);
  BuildFlatShadingBuffers(mesh);

  bool includeCoplanarEdgesForCapture =
      ConfigManager::Get().GetFloat(
          "viewer3d_symbol_capture_include_coplanar_edges") >= 0.5f;
  if (m_impl->symbolCaptureIncludeCoplanarEdgesOverride.has_value()) {
    includeCoplanarEdgesForCapture =
        m_impl->symbolCaptureIncludeCoplanarEdgesOverride.value();
  }
  std::vector<uint32_t> lineIndices = BuildWireframeIndices(
      mesh.vertices, mesh.indices, includeCoplanarEdgesForCapture);

  glGenVertexArrays(1, &mesh.vao);
  glBindVertexArray(mesh.vao);

  glGenBuffers(1, &mesh.vboVertices);
  glBindBuffer(GL_ARRAY_BUFFER, mesh.vboVertices);
  glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(float),
               mesh.vertices.data(), GL_STATIC_DRAW);

  glGenBuffers(1, &mesh.vboNormals);
  glBindBuffer(GL_ARRAY_BUFFER, mesh.vboNormals);
  glBufferData(GL_ARRAY_BUFFER, mesh.normals.size() * sizeof(float),
               mesh.normals.data(), GL_STATIC_DRAW);

  if (!mesh.texcoords.empty()) {
    glGenBuffers(1, &mesh.vboTexCoords);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vboTexCoords);
    glBufferData(GL_ARRAY_BUFFER, mesh.texcoords.size() * sizeof(float),
                 mesh.texcoords.data(), GL_STATIC_DRAW);
  }

  if (!mesh.flatVertices.empty() && !mesh.flatNormals.empty()) {
    glGenBuffers(1, &mesh.vboFlatVertices);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vboFlatVertices);
    glBufferData(GL_ARRAY_BUFFER, mesh.flatVertices.size() * sizeof(float),
                 mesh.flatVertices.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &mesh.vboFlatNormals);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vboFlatNormals);
    glBufferData(GL_ARRAY_BUFFER, mesh.flatNormals.size() * sizeof(float),
                 mesh.flatNormals.data(), GL_STATIC_DRAW);
  }

  glGenBuffers(1, &mesh.eboTriangles);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.eboTriangles);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(uint32_t),
               mesh.indices.data(), GL_STATIC_DRAW);

  glGenBuffers(1, &mesh.eboLines);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.eboLines);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, lineIndices.size() * sizeof(uint32_t),
               lineIndices.data(), GL_STATIC_DRAW);

  // Restore the triangle index buffer while the VAO is bound so the VAO keeps
  // a valid default index buffer for solid rendering and future draws.
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.eboTriangles);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);

  const bool gpuResourcesValid =
      glIsVertexArray(mesh.vao) == GL_TRUE &&
      glIsBuffer(mesh.vboVertices) == GL_TRUE &&
      glIsBuffer(mesh.vboNormals) == GL_TRUE &&
      (mesh.vboTexCoords == 0 || glIsBuffer(mesh.vboTexCoords) == GL_TRUE) &&
      (mesh.vboFlatVertices == 0 ||
       glIsBuffer(mesh.vboFlatVertices) == GL_TRUE) &&
      (mesh.vboFlatNormals == 0 ||
       glIsBuffer(mesh.vboFlatNormals) == GL_TRUE) &&
      glIsBuffer(mesh.eboTriangles) == GL_TRUE &&
      glIsBuffer(mesh.eboLines) == GL_TRUE;

  if (!gpuResourcesValid) {
    mesh.vao = 0;
    mesh.vboVertices = 0;
    mesh.vboNormals = 0;
    mesh.vboTexCoords = 0;
    mesh.vboFlatVertices = 0;
    mesh.vboFlatNormals = 0;
    mesh.eboTriangles = 0;
    mesh.eboLines = 0;
    mesh.triangleIndexCount = 0;
    mesh.lineIndexCount = 0;
    mesh.buffersReady = false;
    return;
  }

  mesh.triangleIndexCount = static_cast<int>(mesh.indices.size());
  mesh.flatVertexCount = static_cast<int>(mesh.flatVertices.size() / 3);
  mesh.lineIndexCount = static_cast<int>(lineIndices.size());
  mesh.buffersReady = true;

  if (!mesh.textureRgba.empty() && mesh.textureWidth > 0 &&
      mesh.textureHeight > 0 && mesh.textureId == 0) {
    glGenTextures(1, &mesh.textureId);
    glBindTexture(GL_TEXTURE_2D, mesh.textureId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, mesh.textureWidth,
                 mesh.textureHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 mesh.textureRgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
  }
}

// Releases mesh Buffers.

// Draws a mesh using the given color. When selected or highlighted the
// mesh is rendered entirely in cyan or green respectively.
// Draws a mesh using GL triangles. The optional scale parameter allows
// converting vertex units (e.g. millimeters) to meters.
// Draws a mesh using GL triangles. The optional scale parameter allows
// converting vertex units (e.g. millimeters) to meters.
// Draws the reference grid on one of the principal planes
// Draws the XYZ axes centered at origin
void Viewer3DController::DrawAxes() {
  const LineRenderProfile profile = GetLineRenderProfile(
      m_impl->isInteracting, false, m_impl->useAdaptiveLineProfile);
  const GLboolean lineSmoothWasEnabled = glIsEnabled(GL_LINE_SMOOTH);
  if (profile.enableLineSmoothing)
    glEnable(GL_LINE_SMOOTH);
  else
    glDisable(GL_LINE_SMOOTH);

  glLineWidth(profile.lineWidth);
  glBegin(GL_LINES);
  SetGLColor(1.0f, 0.0f, 0.0f);
  glVertex3f(0.0f, 0.0f, 0.0f);
  glVertex3f(1.0f, 0.0f, 0.0f); // X
  SetGLColor(0.0f, 1.0f, 0.0f);
  glVertex3f(0.0f, 0.0f, 0.0f);
  glVertex3f(0.0f, 1.0f, 0.0f); // Y
  SetGLColor(0.0f, 0.0f, 1.0f);
  glVertex3f(0.0f, 0.0f, 0.0f);
  glVertex3f(0.0f, 0.0f, 1.0f); // Z
  glEnd();
  if (m_impl->captureCanvas) {
    CanvasStroke stroke;
    stroke.width = profile.lineWidth;
    stroke.color = {1.0f, 0.0f, 0.0f, 1.0f};
    RecordLine({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, stroke);
    stroke.color = {0.0f, 1.0f, 0.0f, 1.0f};
    RecordLine({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, stroke);
    stroke.color = {0.0f, 0.0f, 1.0f, 1.0f};
    RecordLine({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, stroke);
  }

  if (lineSmoothWasEnabled)
    glEnable(GL_LINE_SMOOTH);
  else
    glDisable(GL_LINE_SMOOTH);
}

// Multiplies the current matrix by the given transform. When
// scaleTranslation is true the translation part is converted from
// millimeters to meters using RENDER_SCALE.
void Viewer3DController::ApplyTransform(const float matrix[16],
                                        bool scaleTranslation) {
  float m[16];
  std::copy(matrix, matrix + 16, m);
  if (scaleTranslation) {
    m[12] *= RENDER_SCALE;
    m[13] *= RENDER_SCALE;
    m[14] *= RENDER_SCALE;
  }
  glMultMatrixf(m);
}

// Initializes simple lighting for the scene
void Viewer3DController::SetupBasicLighting(bool ambientOcclusionEnabled,
                                            float ambientOcclusionStrength,
                                            bool whiteModelStyle) {
  Viewer3DLightingProfile::LightingOptions options;
  options.ambientOcclusionEnabled = ambientOcclusionEnabled;
  options.ambientOcclusionStrength = ambientOcclusionStrength;
  options.whiteModelStyle = whiteModelStyle;
  Viewer3DLightingProfile::ApplyEnhancedBasicLighting(options);
}

// Draws fixture Labels.
void Viewer3DController::DrawFixtureLabels(
    int width, int height,
    const std::unordered_set<std::string> *provisionalFixtures) {
  m_impl->labelRenderSystem->DrawFixtureLabels(width, height, provisionalFixtures);
}

// Renders labels for all fixtures in the current scene. Each label displays the
// fixture's instance name (or UUID), numeric ID and DMX address. The label
// position is determined by a configurable distance and angle from the fixture
// center so that, by default, labels appear slightly below the fixture in the
// 2D top-down view. The label width derives from the fixture bounds so the
// drawn tag roughly matches the fixture size, and the optional zoom parameter
// scales the label like regular geometry when zooming the 2D view.
void Viewer3DController::DrawAllFixtureLabels(int width, int height,
                                              Viewer2DView view, float zoom,
                                              bool interactiveLabelMode,
                                              const std::unordered_set<std::string> *provisionalFixtures) {
  m_impl->labelRenderSystem->DrawAllFixtureLabels(width, height, view, zoom,
                                                  interactiveLabelMode, provisionalFixtures);
}

// Draws overlay Text Labels.
void Viewer3DController::DrawOverlayTextLabels(
    const std::vector<OverlayTextLabel> &labels, bool darkMode, bool outline) {
  if (!m_impl->vg || m_impl->font < 0 || labels.empty())
    return;
  GLint vp[4];
  glGetIntegerv(GL_VIEWPORT, vp);
  nvgBeginFrame(m_impl->vg, vp[2], vp[3], 1.0f);
  nvgSave(m_impl->vg);

  const NVGcolor textColor =
      darkMode ? nvgRGBAf(1.f, 1.f, 1.f, 1.f) : nvgRGBAf(0.f, 0.f, 0.f, 1.f);
  const NVGcolor outlineColor =
      darkMode ? nvgRGBAf(0.f, 0.f, 0.f, 1.f) : nvgRGBAf(1.f, 1.f, 1.f, 1.f);

  for (const auto &label : labels) {
    if (label.text.empty())
      continue;
    nvgFontFaceId(m_impl->vg, ResolveOverlayFont(*m_impl->vg, m_impl->font, label.fontReference));
    nvgFontSize(m_impl->vg, std::max(1.0f, label.fontSize));
    int align = (label.centerOnX ? NVG_ALIGN_CENTER : NVG_ALIGN_LEFT) |
                (label.centerOnY ? NVG_ALIGN_MIDDLE : NVG_ALIGN_TOP);
    nvgTextAlign(m_impl->vg, align);

    constexpr float kPi = 3.14159265358979323846f;
    const float rotationRadians = label.rotationDegrees * (kPi / 180.0f);
    auto drawLabelText = [&](float x, float y) {
      nvgSave(m_impl->vg);
      nvgTranslate(m_impl->vg, x, y);
      nvgRotate(m_impl->vg, rotationRadians);
      nvgText(m_impl->vg, 0.0f, 0.0f, label.text.c_str(), nullptr);
      nvgRestore(m_impl->vg);
    };

    if (outline) {
      nvgFillColor(m_impl->vg, outlineColor);
      constexpr float kOutlineOffsets[4][2] = {
          {-0.8f, 0.0f}, {0.8f, 0.0f}, {0.0f, -0.8f}, {0.0f, 0.8f}};
      for (const auto &offset : kOutlineOffsets)
        drawLabelText(label.xPixels + offset[0], label.yPixels + offset[1]);
    }

    if (label.hasCustomColor) {
      nvgFillColor(m_impl->vg,
                   nvgRGBAf(std::clamp(label.colorR, 0.0f, 1.0f),
                            std::clamp(label.colorG, 0.0f, 1.0f),
                            std::clamp(label.colorB, 0.0f, 1.0f), 1.0f));
    } else {
      nvgFillColor(m_impl->vg, textColor);
    }
    drawLabelText(label.xPixels, label.yPixels);
  }

  nvgRestore(m_impl->vg);
  nvgEndFrame(m_impl->vg);
}

// Draws truss Labels.
void Viewer3DController::DrawTrussLabels(int width, int height) {
  m_impl->labelRenderSystem->DrawTrussLabels(width, height);
}

// Draws scene Object Labels.
void Viewer3DController::DrawSceneObjectLabels(int width, int height) {
  m_impl->labelRenderSystem->DrawSceneObjectLabels(width, height);
}

// Sets layer Color.
void Viewer3DController::SetLayerColor(const std::string &layer,
                                       const std::string &hex) {
  std::array<float, 3> c;
  if (HexToRGB(hex, c[0], c[1], c[2]))
    m_impl->layerColors[layer] = c;
  else
    m_impl->layerColors.erase(layer);
}

// Builds and returns fixture Type Auto Color Hex.
std::string Viewer3DController::BuildFixtureTypeAutoColorHex(
    const std::string &fixtureTypeKey) {
  return RGBToHex(MakeDeterministicColor("type:" + fixtureTypeKey));
}

std::shared_ptr<const SymbolDefinitionSnapshot>
// Returns bottom Symbol Cache Snapshot.
Viewer3DController::GetBottomSymbolCacheSnapshot() const {
  return m_impl->bottomSymbolCache.Snapshot();
}

// Clears bottom Symbol Cache.
void Viewer3DController::ClearBottomSymbolCache() {
  m_impl->bottomSymbolCache.Clear();
}

// Draws mesh With Outline.
void Viewer3DController::DrawMeshWithOutline(
    const Mesh &mesh, float r, float g, float b, float scale, bool highlight,
    bool groupHighlight, bool selected, float cx, float cy, float cz,
    bool wireframe, Viewer2DRenderMode mode,
    const std::function<std::array<float, 3>(const std::array<float, 3> &)>
        &captureTransform,
    bool unlit, const float *modelMatrix, bool disableDepthBias,
    bool standardSelectionStyle) {
  m_impl->sceneRenderer->DrawMeshWithOutline(
      mesh, r, g, b, scale, highlight, groupHighlight, selected, cx, cy, cz,
      wireframe, mode, captureTransform, unlit, modelMatrix, disableDepthBias,
      standardSelectionStyle);
}

// Draws mesh Wireframe.
void Viewer3DController::DrawMeshWireframe(
    const Mesh &mesh, float scale,
    const std::function<std::array<float, 3>(const std::array<float, 3> &)>
        &captureTransform) {
  m_impl->sceneRenderer->DrawMeshWireframe(mesh, scale, captureTransform);
}

// Draws mesh.
void Viewer3DController::DrawMesh(const Mesh &mesh, float scale,
                                  const float *modelMatrix) {
  m_impl->sceneRenderer->DrawMesh(mesh, scale, modelMatrix);
}

// Draws grid.
void Viewer3DController::DrawGrid(int style, float r, float g, float b,
                                  Viewer2DView view) {
  performance::Scope metric(performance::Work::View2DGrid,
                            performance::viewer2DFrameActive);
  m_impl->sceneRenderer->DrawGrid(style, r, g, b, view);
}

// Configures material From R G B.
void Viewer3DController::SetupMaterialFromRGB(float r, float g, float b) {
  m_impl->sceneRenderer->SetupMaterialFromRGB(r, g, b);
}

// Returns fixture Label At.
bool Viewer3DController::GetFixtureLabelAt(int mouseX, int mouseY, int width,
                                           int height, wxString &outLabel,
                                           wxPoint &outPos,
                                           std::string *outUuid,
                                           bool confirmDepth) {
  return m_impl->selectionSystem->GetFixtureLabelAt(
      mouseX, mouseY, width, height, outLabel, outPos, outUuid, confirmDepth);
}

// Returns truss Label At.
bool Viewer3DController::GetTrussLabelAt(int mouseX, int mouseY, int width,
                                         int height, wxString &outLabel,
                                         wxPoint &outPos, std::string *outUuid,
                                         bool confirmDepth) {
  return m_impl->selectionSystem->GetTrussLabelAt(
      mouseX, mouseY, width, height, outLabel, outPos, outUuid, confirmDepth);
}

// Returns scene Object Label At.
bool Viewer3DController::GetSceneObjectLabelAt(
    int mouseX, int mouseY, int width, int height, wxString &outLabel,
    wxPoint &outPos, std::string *outUuid, bool confirmDepth,
    viewport_interaction_scope::SceneObjectScope scope) {
  return m_impl->selectionSystem->GetSceneObjectLabelAt(
      mouseX, mouseY, width, height, outLabel, outPos, outUuid, confirmDepth, scope);
}

// Returns hover UUID At.
bool Viewer3DController::GetHoverUuidAt(int mouseX, int mouseY, int width,
                                        int height, HoverPickTarget target,
                                        std::string &outUuid,
                                        bool confirmDepth,
                                        viewport_interaction_scope::SceneObjectScope scope) {
  SelectionSystem::HoverPickTarget selectionTarget =
      SelectionSystem::HoverPickTarget::Fixture;
  switch (target) {
  case HoverPickTarget::Fixture:
    selectionTarget = SelectionSystem::HoverPickTarget::Fixture;
    break;
  case HoverPickTarget::Truss:
    selectionTarget = SelectionSystem::HoverPickTarget::Truss;
    break;
  case HoverPickTarget::SceneObject:
    selectionTarget = SelectionSystem::HoverPickTarget::SceneObject;
    break;
  }
  return m_impl->selectionSystem->GetHoverUuidAt(
      mouseX, mouseY, width, height, selectionTarget, outUuid, confirmDepth, scope);
}

// Returns pick UUID At.
bool Viewer3DController::GetPickUuidAt(
    int mouseX, int mouseY, int width, int height,
    const std::unordered_set<std::string> &hiddenLayers, std::string &outUuid) {
  return ReadPickUuidAt(mouseX, mouseY, width, height, hiddenLayers, outUuid);
}

// Returns scene Version Snapshot.
size_t Viewer3DController::GetSceneVersionSnapshot() const {
  return m_impl->sceneVersion;
}

// Returns fixtures In Screen Rect.
std::vector<std::string>
Viewer3DController::GetFixturesInScreenRect(int x1, int y1, int x2, int y2,
                                            int width, int height) const {
  return m_impl->selectionSystem->GetFixturesInScreenRect(x1, y1, x2, y2, width,
                                                          height);
}

// Returns trusses In Screen Rect.
std::vector<std::string>
Viewer3DController::GetTrussesInScreenRect(int x1, int y1, int x2, int y2,
                                           int width, int height) const {
  return m_impl->selectionSystem->GetTrussesInScreenRect(x1, y1, x2, y2, width,
                                                         height);
}

// Returns scene Objects In Screen Rect.
std::vector<std::string>
Viewer3DController::GetSceneObjectsInScreenRect(int x1, int y1, int x2, int y2,
                                                int width, int height,
    viewport_interaction_scope::SceneObjectScope scope) const {
  return m_impl->selectionSystem->GetSceneObjectsInScreenRect(x1, y1, x2, y2,
                                                              width, height, scope);
}

// Checks whether interacting.
bool Viewer3DController::IsInteracting() const { return m_impl->isInteracting; }

// Handles adaptive Line Profile.
bool Viewer3DController::UseAdaptiveLineProfile() const {
  return m_impl->useAdaptiveLineProfile;
}

// Handles outlines For Current Frame.
bool Viewer3DController::SkipOutlinesForCurrentFrame() const {
  return m_impl->skipOutlinesForCurrentFrame;
}

// Checks whether selection Outline Enabled2D.
bool Viewer3DController::IsSelectionOutlineEnabled2D() const {
  return m_impl->showSelectionOutline2D;
}

// Checks whether uUID Highlighted.
bool Viewer3DController::IsUuidHighlighted(const std::string &uuid) const {
  return !uuid.empty() && m_impl->highlightUuid == uuid;
}

// Checks whether the UUID is highlighted as a hovered group sibling.
bool Viewer3DController::IsUuidGroupHighlighted(const std::string &uuid) const {
  return !uuid.empty() &&
         (m_impl->groupHighlightUuids.find(uuid) !=
              m_impl->groupHighlightUuids.end() ||
          (m_impl->selectedUuids.find(uuid) != m_impl->selectedUuids.end() &&
           m_impl->primarySelectedUuids.find(uuid) ==
               m_impl->primarySelectedUuids.end()));
}

// Checks whether uUID Selected.
bool Viewer3DController::IsUuidSelected(const std::string &uuid) const {
  return !uuid.empty() && m_impl->primarySelectedUuids.find(uuid) !=
             m_impl->primarySelectedUuids.end();
}

// Checks whether capture Only.
bool Viewer3DController::IsCaptureOnly() const { return m_impl->captureOnly; }

// Returns capture Canvas.
ICanvas2D *Viewer3DController::GetCaptureCanvas() const {
  return m_impl->captureCanvas;
}

// Returns whether capture includes Grid.
bool Viewer3DController::CaptureIncludesGrid() const {
  return m_impl->captureIncludeGrid;
}

// Checks whether white Model Style Enabled.
bool Viewer3DController::IsWhiteModelStyleEnabled() const {
  return m_impl->whiteModelStyleEnabled;
}

// Checks whether sketch Render Style Enabled.
bool Viewer3DController::IsSketchRenderStyleEnabled() const {
  return m_impl->sketchStyleEnabled;
}

// Checks whether the neutral Standard-lit Sketch base pass is active.
bool Viewer3DController::IsSketchBasePassActive() const {
  return m_impl->sketchBasePassActive;
}


// Checks whether pure White Render Style Enabled.
bool Viewer3DController::IsPureWhiteRenderStyleEnabled() const {
  return m_impl->pureWhiteStyleEnabled;
}

// Checks whether textured Render Style Enabled.
bool Viewer3DController::IsTexturedRenderStyleEnabled() const {
  return m_impl->texturedStyleEnabled;
}

// Returns highlight UUID.
const std::string &Viewer3DController::GetHighlightUuid() const {
  return m_impl->highlightUuid;
}

const std::unordered_set<std::string> &
// Returns selected UUIDs.
Viewer3DController::GetSelectedUuids() const {
  return m_impl->selectedUuids;
}

const std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns fixture Bounds Map.
Viewer3DController::GetFixtureBoundsMap() const {
  return m_impl->fixtureBounds;
}

const std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns truss Bounds Map.
Viewer3DController::GetTrussBoundsMap() const {
  return m_impl->trussBounds;
}

const std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns object Bounds Map.
Viewer3DController::GetObjectBoundsMap() const {
  return m_impl->objectBounds;
}

// Returns nanoVG Context.
NVGcontext *Viewer3DController::GetNanoVGContext() const { return m_impl->vg; }

// Returns label Font.
int Viewer3DController::GetLabelFont() const { return m_impl->font; }

// Returns label Bold Font.
int Viewer3DController::GetLabelBoldFont() const { return m_impl->fontBold; }

// Checks whether dark Mode.
bool Viewer3DController::IsDarkMode() const { return m_impl->darkMode; }

// Returns resource Sync State.
ResourceSyncState &Viewer3DController::GetResourceSyncState() {
  return m_impl->resourceSyncState;
}

std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns model Bounds.
Viewer3DController::GetModelBounds() {
  return m_impl->modelBounds;
}

std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns fixture Bounds.
Viewer3DController::GetFixtureBounds() {
  return m_impl->fixtureBounds;
}

std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns truss Bounds.
Viewer3DController::GetTrussBounds() {
  return m_impl->trussBounds;
}

std::unordered_map<std::string, Viewer3DController::BoundingBox> &
// Returns object Bounds.
Viewer3DController::GetObjectBounds() {
  return m_impl->objectBounds;
}

// Returns scene Version.
size_t Viewer3DController::GetSceneVersion() const {
  return m_impl->sceneVersion;
}

const std::vector<const std::pair<const std::string, Fixture> *> &
// Returns sorted Fixtures.
Viewer3DController::GetSortedFixtures() const {
  return m_impl->sortedFixtures;
}

const std::vector<const std::pair<const std::string, Truss> *> &
// Returns sorted Trusses.
Viewer3DController::GetSortedTrusses() const {
  return m_impl->sortedTrusses;
}

const std::vector<const std::pair<const std::string, SceneObject> *> &
// Returns sorted Objects.
Viewer3DController::GetSortedObjects() const {
  return m_impl->sortedObjects;
}

// Returns sorted Lists Mutex.
std::mutex &Viewer3DController::GetSortedListsMutex() const {
  return m_impl->sortedListsMutex;
}

// Returns cached Visible Set.
Viewer3DController::VisibleSet &
Viewer3DController::GetCachedVisibleSet() const {
  return m_impl->cachedVisibleSet;
}

Viewer3DController::VisibleSet &
// Returns cached Layer Visible Candidates.
Viewer3DController::GetCachedLayerVisibleCandidates() const {
  return m_impl->cachedLayerVisibleCandidates;
}

// Returns layer Visible Candidates Scene Version.
size_t &Viewer3DController::GetLayerVisibleCandidatesSceneVersion() const {
  return m_impl->layerVisibleCandidatesSceneVersion;
}

std::unordered_set<std::string> &
// Returns layer Visible Candidates Hidden Layers.
Viewer3DController::GetLayerVisibleCandidatesHiddenLayers() const {
  return m_impl->layerVisibleCandidatesHiddenLayers;
}

std::unordered_set<std::string> &
// Returns layer Visible Candidates Hidden Fixture Types.
Viewer3DController::GetLayerVisibleCandidatesHiddenFixtureTypes() const {
  return m_impl->layerVisibleCandidatesHiddenFixtureTypes;
}

// Returns layer Visible Candidates Revision.
size_t &Viewer3DController::GetLayerVisibleCandidatesRevision() const {
  return m_impl->layerVisibleCandidatesRevision;
}

// Returns visible Set Layer Candidates Revision.
size_t &Viewer3DController::GetVisibleSetLayerCandidatesRevision() const {
  return m_impl->visibleSetLayerCandidatesRevision;
}

// Returns visible Set Frustum Culling.
bool &Viewer3DController::GetVisibleSetFrustumCulling() const {
  return m_impl->visibleSetFrustumCulling;
}

// Returns visible Set Min Pixels.
float &Viewer3DController::GetVisibleSetMinPixels() const {
  return m_impl->visibleSetMinPixels;
}

// Returns visible Set Viewport.
std::array<int, 4> &Viewer3DController::GetVisibleSetViewport() const {
  return m_impl->visibleSetViewport;
}

// Returns visible Set Model.
std::array<double, 16> &Viewer3DController::GetVisibleSetModel() const {
  return m_impl->visibleSetModel;
}

// Returns visible Set Projection.
std::array<double, 16> &Viewer3DController::GetVisibleSetProjection() const {
  return m_impl->visibleSetProjection;
}

// Returns whether the cached visible set was built for the 2D viewer.
bool &Viewer3DController::GetVisibleSetIs2DViewer() const {
  return m_impl->visibleSetIs2DViewer;
}

// Returns the cached 2D view orientation for visible-set culling.
Viewer2DView &Viewer3DController::GetVisibleSetView() const {
  return m_impl->visibleSetView;
}
