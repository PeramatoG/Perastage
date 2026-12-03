#include "command_transform_apply.h"

#include "matrixutils.h"

#include <cmath>

namespace perastage::command::transform::detail {
namespace {

// Applies one position component to the already resolved effective targets.
void ApplyPosition(
    MvrScene &scene,
    const std::vector<scene_grouping::SceneTransformTarget> &targets,
    const Component &component) {
  const double start = component.values.front();
  const double end = component.values.back();
  for (size_t index = 0; index < targets.size(); ++index) {
    const double value =
        component.values.size() == 2 && targets.size() > 1
            ? std::lerp(start, end, static_cast<double>(index) / (targets.size() - 1))
            : start;
    Matrix matrix =
        scene_grouping::GetTargetWorldTransform(scene, targets[index]);
    if (component.relative) {
      std::array<float, 3> delta{};
      delta[component.axis] = static_cast<float>(value);
      matrix = transform_space::ApplyIncrementalTranslation(matrix, delta,
                                                            component.space);
    } else {
      matrix.o[component.axis] = static_cast<float>(value);
    }
    scene_grouping::SetTargetWorldTransform(scene, targets[index], matrix);
  }
}

// Applies one rotation component with the Roll X, Pitch Y, Yaw Z axis mapping.
void ApplyRotation(
    MvrScene &scene,
    const std::vector<scene_grouping::SceneTransformTarget> &targets,
    const Component &component) {
  const double start = component.values.front();
  const double end = component.values.back();
  const int eulerAxis = 2 - component.axis;
  for (size_t index = 0; index < targets.size(); ++index) {
    const double angle =
        component.values.size() == 2 && targets.size() > 1
            ? std::lerp(start, end, static_cast<double>(index) / (targets.size() - 1))
            : start;
    const Matrix matrix =
        scene_grouping::GetTargetWorldTransform(scene, targets[index]);
    Matrix rotated;
    if (component.relative) {
      if (std::remainder(angle, 360.0) == 0.0)
        continue;
      std::array<double, 3> delta{};
      delta[eulerAxis] = angle;
      rotated = transform_space::ApplyIncrementalRotation(
          matrix, MatrixUtils::EulerToMatrix(delta[0], delta[1], delta[2]),
          component.space);
    } else {
      auto euler = MatrixUtils::MatrixToEuler(matrix);
      if (std::remainder(angle - euler[eulerAxis], 360.0) == 0.0)
        continue;
      euler[eulerAxis] = angle;
      rotated = MatrixUtils::ReplaceOrientation(
          matrix, MatrixUtils::EulerToMatrix(euler[0], euler[1], euler[2]));
    }
    scene_grouping::SetTargetWorldTransform(scene, targets[index], rotated);
  }
}

} // namespace

// Shares one transform implementation between selection and explicit targets.
void ApplyComponent(
    MvrScene &scene,
    const std::vector<scene_grouping::SceneTransformTarget> &targets, Kind kind,
    const Component &component) {
  if (kind == Kind::Position)
    ApplyPosition(scene, targets, component);
  else
    ApplyRotation(scene, targets, component);
}

} // namespace perastage::command::transform::detail
