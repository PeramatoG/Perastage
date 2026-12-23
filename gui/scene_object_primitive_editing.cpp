#include "scene_object_primitive_editing.h"

#include "configmanager.h"
#include "scene_object_primitive_dialogs.h"
#include "sceneobject.h"
#include "matrixutils.h"
#include "scene_grouping.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <string>

namespace scene_object_primitives {
namespace {

constexpr const char *kPrimitiveSphereToken = "primitive:sphere";
constexpr const char *kPrimitiveCubeToken = "primitive:cube";
constexpr const char *kPrimitiveCylinderToken = "primitive:cylinder";
constexpr double kCylinderRoundToleranceMeters = 1e-6;

enum class PrimitiveKind {
  None,
  Sphere,
  Cube,
  Cylinder,
};

struct PrimitiveGeometryTarget {
  PrimitiveKind kind = PrimitiveKind::None;
  size_t geometryIndex = 0;
  bool usesGeometryEntry = false;
};

float AxisLength(const std::array<float, 3> &axis) {
  return std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
}

std::string ToLowerTrimmed(std::string value) {
  value.erase(value.begin(),
              std::find_if(value.begin(), value.end(), [](unsigned char c) {
                return !std::isspace(c);
              }));
  value.erase(std::find_if(value.rbegin(), value.rend(),
                           [](unsigned char c) { return !std::isspace(c); })
                  .base(),
              value.end());
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

PrimitiveKind PrimitiveKindFromToken(const std::string &token) {
  const std::string normalized = ToLowerTrimmed(token);
  if (normalized.rfind(kPrimitiveSphereToken, 0) == 0)
    return PrimitiveKind::Sphere;
  if (normalized.rfind(kPrimitiveCubeToken, 0) == 0)
    return PrimitiveKind::Cube;
  if (normalized.rfind(kPrimitiveCylinderToken, 0) == 0)
    return PrimitiveKind::Cylinder;
  return PrimitiveKind::None;
}
std::array<float, 3> AxisWithLength(const std::array<float, 3> &axis,
                                    float length) {
  const float current = AxisLength(axis);
  if (current < 1e-6f)
    return {length, 0.0f, 0.0f};
  const float scale = length / current;
  return {axis[0] * scale, axis[1] * scale, axis[2] * scale};
}

bool IsScreenObject(const SceneObject &object) {
  if (object.geometries.size() != 1)
    return false;
  const auto &geometry = object.geometries.front();
  if (geometry.modelFile != kPrimitiveCubeToken ||
      !geometry.sourceSymbolUuid.empty() || !geometry.sourceSymdefUuid.empty())
    return false;
  if (object.kind == SceneObjectKind::VideoScreen)
    return true;
  if (object.kind != SceneObjectKind::SceneObject)
    return false;
  const std::string name = ToLowerTrimmed(object.name);
  return name.find("screen") != std::string::npos ||
         name.find("pantalla") != std::string::npos;
}

bool IsPipeObject(const SceneObject &object) {
  const std::string name = ToLowerTrimmed(object.name);
  return name.rfind("pipe", 0) == 0;
}

PrimitiveGeometryTarget ResolvePrimitiveTarget(const SceneObject &object) {
  for (size_t i = 0; i < object.geometries.size(); ++i) {
    const PrimitiveKind kind =
        PrimitiveKindFromToken(object.geometries[i].modelFile);
    if (kind != PrimitiveKind::None) {
      PrimitiveGeometryTarget target;
      target.kind = kind;
      target.geometryIndex = i;
      target.usesGeometryEntry = true;
      return target;
    }
  }

  const PrimitiveKind modelKind = PrimitiveKindFromToken(object.modelFile);
  if (modelKind != PrimitiveKind::None) {
    PrimitiveGeometryTarget target;
    target.kind = modelKind;
    target.geometryIndex = 0;
    target.usesGeometryEntry = false;
    return target;
  }

  return {};
}


PrimitivePlacementRequest PlacementFromObject(const SceneObject &object) {
  PrimitivePlacementRequest request;
  request.positionXMeters = object.transform.o[0];
  request.positionYMeters = object.transform.o[1];
  request.positionZMeters = object.transform.o[2];
  const auto euler = MatrixUtils::MatrixToEuler(object.transform);
  request.rotationZDegrees = euler[0];
  request.rotationYDegrees = euler[1];
  request.rotationXDegrees = euler[2];
  return request;
}

// Preserve the basis for translation-only edits, and preserve the original
// affine residual when an angle actually changes.
Matrix BuildPlacementTransform(const Matrix &source,
                               const PrimitivePlacementRequest &before,
                               const PrimitivePlacementRequest &request) {
  Matrix result = source;
  if (request.rotationZDegrees != before.rotationZDegrees ||
      request.rotationYDegrees != before.rotationYDegrees ||
      request.rotationXDegrees != before.rotationXDegrees) {
    result = MatrixUtils::ReplaceOrientation(
        source, MatrixUtils::EulerToMatrix(request.rotationZDegrees,
                                           request.rotationYDegrees,
                                           request.rotationXDegrees));
  }
  result.o = {static_cast<float>(request.positionXMeters),
              static_cast<float>(request.positionYMeters),
              static_cast<float>(request.positionZMeters)};
  return result;
}

Matrix ResolveEditableTransform(const SceneObject &object,
                               const PrimitiveGeometryTarget &target) {
  if (target.usesGeometryEntry && target.geometryIndex < object.geometries.size())
    return object.geometries[target.geometryIndex].localTransform;
  return Matrix{};
}

} // namespace

bool CanEditPrimitiveObject(const SceneObject &object) {
  return IsScreenObject(object) || IsPipeObject(object) ||
         ResolvePrimitiveTarget(object).kind != PrimitiveKind::None;
}

// Opens the matching primitive edit dialog and applies accepted geometry changes.
bool EditPrimitiveObjectByUuid(wxWindow *parent, ConfigManager &cfg,
                               const std::string &uuid) {
  auto &scene = cfg.GetScene();
  auto it = scene.sceneObjects.find(uuid);
  if (it == scene.sceneObjects.end())
    return false;

  const perastage::scene_identity::ObjectReference targetRef{
      perastage::scene_identity::ObjectKind::SceneObject, uuid};
  const auto epoch = cfg.GetSceneEpoch();
  auto revision = cfg.GetRenderRevision();
  const auto isEditable = [&] {
    return cfg.GetSceneEpoch() == epoch && cfg.GetRenderRevision() == revision &&
           !cfg.GetSceneAccessIndex().Validate(std::span(&targetRef, 1), false, false);
  };
  if (!isEditable())
    return false;

  SceneObject &object = it->second;

  if (IsScreenObject(object)) {
    const Matrix geometry = object.geometries.front().localTransform;
    // Measure each cube axis after the object's existing linear transform.
    // Translation does not contribute to physical dimensions.
    const auto physicalLength = [&](const std::array<float, 3> &axis) {
      const auto &m = object.transform;
      std::array<float, 3> composed{};
      for (size_t i = 0; i < composed.size(); ++i)
        composed[i] = m.u[i] * axis[0] + m.v[i] * axis[1] + m.w[i] * axis[2];
      return static_cast<double>(AxisLength(composed));
    };
    ScreenEditRequest request;
    request.widthMeters = physicalLength(geometry.u);
    request.thicknessMeters = physicalLength(geometry.v);
    request.heightMeters = physicalLength(geometry.w);
    if (!std::isfinite(request.widthMeters) || request.widthMeters < 0.01 ||
        !std::isfinite(request.thicknessMeters) || request.thicknessMeters < 0.01 ||
        !std::isfinite(request.heightMeters) || request.heightMeters < 0.01)
      return false;
    const ScreenEditRequest before = request;
    if (!ShowScreenEditDialog(parent, request) || !isEditable())
      return false;

    Matrix resized = geometry;
    const auto resize = [](std::array<float, 3> &axis, double oldSize, double newSize) {
      if (oldSize != newSize)
        for (auto &component : axis)
          component *= static_cast<float>(newSize / oldSize);
    };
    resize(resized.u, before.widthMeters, request.widthMeters);
    resize(resized.v, before.thicknessMeters, request.thicknessMeters);
    resize(resized.w, before.heightMeters, request.heightMeters);
    if (resized.u == geometry.u && resized.v == geometry.v && resized.w == geometry.w)
      return false;
    cfg.PushUndoState("edit screen geometry");
    object.geometries.front().localTransform = resized;
    return true;
  }

  if (IsPipeObject(object)) {
    PipeEditRequest request;
    request.lengthMeters = std::max(0.01, static_cast<double>(AxisLength(object.transform.u)));
    const double originalLength = request.lengthMeters;
    if (!ShowPipeEditDialog(parent, request) || !isEditable() || request.lengthMeters == originalLength)
      return false;

    Matrix requestedTransform = object.transform;
    requestedTransform.u = AxisWithLength(
        requestedTransform.u, static_cast<float>(request.lengthMeters));
    if (requestedTransform.u == object.transform.u)
      return false;
    cfg.PushUndoState("edit pipe geometry");
    scene_grouping::SetTargetWorldTransform(
        scene, {MvrNodeType::SceneObject, uuid}, requestedTransform);
    return true;
  }

  PrimitiveGeometryTarget target = ResolvePrimitiveTarget(object);
  if (target.kind == PrimitiveKind::None)
    return false;

  const Matrix geometryTransform = ResolveEditableTransform(object, target);
  PrimitivePlacementRequest placement = PlacementFromObject(object);
  PrimitivePlacementRequest appliedPlacement = placement;
  bool changed = false;

  const auto apply = [&](const std::string &name,
                         const std::optional<Matrix> &geometry,
                         const std::string &token) {
    if (!isEditable())
      return;
    const Matrix before = object.transform;
    const Matrix after = BuildPlacementTransform(before, appliedPlacement, placement);
    const bool placementChanged = before.u != after.u || before.v != after.v ||
                                  before.w != after.w || before.o != after.o;
    if (!geometry && !placementChanged && object.name == name)
      return;
    cfg.PushUndoState("edit primitive geometry");
    object.name = name;
    if (placementChanged) {
      scene_grouping::SetTargetWorldTransform(
          scene, {MvrNodeType::SceneObject, uuid}, after);
      appliedPlacement = placement;
    }
    if (geometry) {
      if (target.usesGeometryEntry) {
        auto &entry = object.geometries[target.geometryIndex];
        if (target.kind == PrimitiveKind::Cylinder)
          entry.modelFile = token;
        entry.localTransform = *geometry;
      } else {
        GeometryInstance entry;
        entry.modelFile = token;
        entry.localTransform = *geometry;
        target.geometryIndex = object.geometries.size();
        object.geometries.push_back(std::move(entry));
        target.usesGeometryEntry = true;
        object.modelFile = token;
      }
    }
    revision = cfg.GetRenderRevision();
    changed = true;
  };

  if (target.kind == PrimitiveKind::Sphere) {
    SphereRequest request;
    request.name = object.name;
    const double uniformScale = std::max(
        {static_cast<double>(AxisLength(geometryTransform.u)),
         static_cast<double>(AxisLength(geometryTransform.v)),
         static_cast<double>(AxisLength(geometryTransform.w)), 0.01});
    request.radiusMeters = std::max(uniformScale * 0.5, 0.01);
    double radius = request.radiusMeters;
    const auto commit = [&] {
      const auto geometry = request.radiusMeters != radius
                                ? std::optional{BuildSphereScaleTransform(request.radiusMeters)}
                                : std::nullopt;
      apply(request.name, geometry, kPrimitiveSphereToken);
      radius = request.radiusMeters;
    };
    if (ShowSphereEditDialog(parent, request, placement, commit))
      commit();
  } else if (target.kind == PrimitiveKind::Cube) {
    CubeRequest request;
    request.name = object.name;
    request.lengthMeters =
        std::max(static_cast<double>(AxisLength(geometryTransform.u)), 0.01);
    request.widthMeters =
        std::max(static_cast<double>(AxisLength(geometryTransform.v)), 0.01);
    request.heightMeters =
        std::max(static_cast<double>(AxisLength(geometryTransform.w)), 0.01);
    CubeRequest applied = request;
    const auto commit = [&] {
      const bool resized = request.lengthMeters != applied.lengthMeters ||
                           request.widthMeters != applied.widthMeters ||
                           request.heightMeters != applied.heightMeters;
      const auto geometry = resized
                                ? std::optional{BuildCubeScaleTransform(
                                      request.lengthMeters, request.heightMeters,
                                      request.widthMeters)}
                                : std::nullopt;
      apply(request.name, geometry, kPrimitiveCubeToken);
      applied = request;
    };
    if (ShowCubeEditDialog(parent, request, placement, commit))
      commit();
  } else if (target.kind == PrimitiveKind::Cylinder) {
    CylinderRequest request = ParseCylinderPrimitiveToken(
        target.usesGeometryEntry ? object.geometries[target.geometryIndex].modelFile
                                 : object.modelFile,
        geometryTransform);
    request.name = object.name;
    CylinderRequest applied = request;
    const auto commit = [&] {
      const bool resized = request.topRadiusMeters != applied.topRadiusMeters ||
                           request.bottomRadiusMeters != applied.bottomRadiusMeters ||
                           request.heightMeters != applied.heightMeters;
      const bool round = std::abs(request.topRadiusMeters - request.bottomRadiusMeters) <
                         kCylinderRoundToleranceMeters;
      const auto geometry = resized ? std::optional{
          round ? BuildCylinderScaleTransform(request.topRadiusMeters, request.heightMeters)
                : Matrix{}} : std::nullopt;
      const std::string token = round ? std::string(kPrimitiveCylinderToken)
          : BuildCylinderPrimitiveToken(request.topRadiusMeters,
                                       request.bottomRadiusMeters, request.heightMeters);
      apply(request.name, geometry, token);
      applied = request;
    };
    if (ShowCylinderEditDialog(parent, request, placement, commit))
      commit();
  }

  return changed;
}

} // namespace scene_object_primitives
