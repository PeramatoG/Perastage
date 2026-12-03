#pragma once

#include "matrixutils.h"

#include <array>
#include <cmath>

namespace transform_space {

enum class TransformSpace { World, Local };

using MatrixUtils::ExtractOrientation;

// Transforms a direction by a normalized orientation basis.
inline std::array<float, 3> TransformDirection(
    const Matrix &orientation, const std::array<float, 3> &direction) {
  return {orientation.u[0] * direction[0] + orientation.v[0] * direction[1] +
              orientation.w[0] * direction[2],
          orientation.u[1] * direction[0] + orientation.v[1] * direction[1] +
              orientation.w[1] * direction[2],
          orientation.u[2] * direction[0] + orientation.v[2] * direction[1] +
              orientation.w[2] * direction[2]};
}

// Applies an incremental translation in world or target-local coordinates.
inline Matrix ApplyIncrementalTranslation(
    const Matrix &source, const std::array<float, 3> &delta,
    TransformSpace space) {
  Matrix out = source;
  const auto worldDelta = space == TransformSpace::Local
                              ? TransformDirection(ExtractOrientation(source), delta)
                              : delta;
  for (int i = 0; i < 3; ++i)
    out.o[i] += worldDelta[i];
  return out;
}

// A local increment is expressed in the proper local basis, even for an
// affine source. Conjugate it into world space before rotating the full basis.
inline Matrix ApplyIncrementalRotation(const Matrix &source,
                                       const Matrix &deltaRotation,
                                       TransformSpace space) {
  if (space == TransformSpace::World)
    return MatrixUtils::RotateBasis(source, deltaRotation);
  const Matrix orientation = ExtractOrientation(source);
  const Matrix worldDelta = MatrixUtils::Multiply(
      MatrixUtils::Multiply(orientation, deltaRotation),
      MatrixUtils::TransposeOrientation(orientation));
  return MatrixUtils::RotateBasis(source, worldDelta);
}

} // namespace transform_space
