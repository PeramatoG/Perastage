#include "matrixutils.h"
#include "transform_space.h"

#include <cassert>
#include <cmath>
#include <limits>
#include <random>
#include <iostream>

namespace {
bool Near(float a, float b, float eps = 1e-6f) { return std::fabs(a - b) <= eps; }

bool BasisNear(const Matrix &a, const Matrix &b, float tolerance = 2e-6f) {
  for (int i = 0; i < 3; ++i) {
    if (!Near(a.u[i], b.u[i], tolerance) || !Near(a.v[i], b.v[i], tolerance) ||
        !Near(a.w[i], b.w[i], tolerance))
      return false;
  }
  return true;
}

Matrix Read(const char *text) {
  Matrix matrix;
  if (!MatrixUtils::ParseMatrix(text, matrix))
    std::abort();
  return matrix;
}

void CheckOrthonormal(const Matrix &matrix) {
  const auto dot = [](const auto &a, const auto &b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
  };
  assert(Near(dot(matrix.u, matrix.u), 1.0f));
  assert(Near(dot(matrix.v, matrix.v), 1.0f));
  assert(Near(dot(matrix.w, matrix.w), 1.0f));
  assert(Near(dot(matrix.u, matrix.v), 0.0f));
  assert(Near(dot(matrix.u, matrix.w), 0.0f));
  assert(Near(dot(matrix.v, matrix.w), 0.0f));
  const auto &a = matrix.u, &b = matrix.v, &c = matrix.w;
  assert(Near(a[0]*(b[1]*c[2] - b[2]*c[1]) -
              a[1]*(b[0]*c[2] - b[2]*c[0]) +
              a[2]*(b[0]*c[1] - b[1]*c[0]), 1.0f));
}

void CheckCanonicalRotations() {
  using MatrixUtils::EulerToMatrix;
  using MatrixUtils::MatrixToEuler;
  const Matrix x = Read("{1,0,0}{0,0,1}{0,-1,0}{0,0,0}");
  const Matrix y = Read("{0,0,-1}{0,1,0}{1,0,0}{0,0,0}");
  const Matrix z = Read("{0,1,0}{-1,0,0}{0,0,1}{0,0,0}");
  assert(BasisNear(EulerToMatrix(0, 0, 90), x));
  assert(BasisNear(EulerToMatrix(0, 90, 0), y));
  assert(BasisNear(EulerToMatrix(90, 0, 0), z));
  assert(BasisNear(EulerToMatrix(0, 0, -90),
                   Read("{1,0,0}{0,0,-1}{0,1,0}{0,0,0}")));
  assert(BasisNear(EulerToMatrix(0, -90, 0),
                   Read("{0,0,1}{0,1,0}{-1,0,0}{0,0,0}")));
  assert(BasisNear(EulerToMatrix(-90, 0, 0),
                   Read("{0,-1,0}{1,0,0}{0,0,1}{0,0,0}")));
  assert(BasisNear(EulerToMatrix(810, 0, 0), z));
  assert(BasisNear(EulerToMatrix(90, 0, 90),
                   Read("{0,1,0}{0,0,1}{1,0,0}{0,0,0}")));
  assert(MatrixToEuler(EulerToMatrix(540, 0, 0))[0] == -180.0);
  for (double angle : MatrixToEuler(EulerToMatrix(-0.0, -0.0, -0.0)))
    assert(angle == 0.0 && !std::signbit(angle));

  const auto world = transform_space::ApplyIncrementalRotation(
      z, x, transform_space::TransformSpace::World);
  const auto local = transform_space::ApplyIncrementalRotation(
      z, x, transform_space::TransformSpace::Local);
  assert(BasisNear(world, Read("{0,0,1}{-1,0,0}{0,-1,0}{0,0,0}")));
  assert(BasisNear(local, Read("{0,1,0}{0,0,1}{1,0,0}{0,0,0}")));
}

void CheckLegacyMatrices() {
  // Reference columns obtained by applying inverse Z, Y and X rotations to
  // each unit axis. The angle triples below are in canonical Z, Y, X order.
  const struct {
    const char *columns;
    std::array<double, 3> angles;
  } cases[] = {
      {"{1,0,0}{0,1,0}{0,0,1}{0,0,0}", {0, 0, 0}},
      {"{1,0,0}{0,0.8660254038,-0.5}{0,0.5,0.8660254038}{0,0,0}", {0, 0, -30}},
      {"{0.8660254038,0,0.5}{0,1,0}{-0.5,0,0.8660254038}{0,0,0}", {0, -30, 0}},
      {"{0.8660254038,-0.5,0}{0.5,0.8660254038,0}{0,0,1}{0,0,0}", {-30, 0, 0}},
      {"{0.3535533906,-0.5732233047,0.7391989197}{0.6123724357,0.7391989197,0.2803300859}"
       "{-0.7071067812,0.3535533906,0.6123724357}{100.125,-200.25,300.125}",
       {-58.334492452, -47.663220464, 24.597222684}},
      {"{-0.2801664996,-0.8159265243,0.5057377181}{0.7697511313,-0.5057377181,-0.3895029606}"
       "{0.5735764364,0.2801664996,0.7697511313}{-1200.5,4.251,0.125}",
       {-108.951047607, -30.380335986, -26.839937076}},
  };
  for (const auto &reference : cases) {
    const Matrix stored = Read(reference.columns);
    const auto angles = MatrixUtils::MatrixToEuler(stored);
    for (int axis = 0; axis < 3; ++axis)
      assert(std::abs(angles[axis] - reference.angles[axis]) < 1e-5);
    assert(BasisNear(stored, MatrixUtils::EulerToMatrix(angles[0], angles[1], angles[2])));
    const std::string serialized = MatrixUtils::FormatMatrix(stored);
    const Matrix reloaded = Read(serialized.c_str());
    assert(BasisNear(stored, reloaded, 0.0f) && stored.o == reloaded.o);
  }
}

void CheckSingularitiesAndAffineBasis() {
  using MatrixUtils::EulerToMatrix;
  using MatrixUtils::MatrixToEuler;
  const Matrix positive = Read("{0,0,-1}{-0.5,0.8660254038,0}{0.8660254038,0.5,0}{0,0,0}");
  const Matrix negative = Read("{0,0,1}{-0.5,0.8660254038,0}{-0.8660254038,-0.5,0}{0,0,0}");
  for (const auto &matrix : {positive, negative}) {
    const auto angles = MatrixToEuler(matrix);
    assert(angles[0] == 0 && angles[1] == (matrix.u[2] < 0 ? 90 : -90));
    assert(std::abs(angles[2] - (matrix.u[2] < 0 ? -30 : 30)) < 1e-5);
    assert(BasisNear(matrix, EulerToMatrix(angles[0], angles[1], angles[2])));
  }
  for (double pitch : {-90.00001, -89.99999, 89.99999, 90.00001}) {
    const Matrix matrix = EulerToMatrix(63, pitch, -27);
    const auto angles = MatrixToEuler(matrix);
    assert(std::abs(angles[0]) > 1.0);
    assert(BasisNear(matrix, EulerToMatrix(angles[0], angles[1], angles[2])));
  }

  const Matrix scaled = Read("{0,1e-25,0}{-3,0,0}{0,0,4}{1,2,3}");
  assert(MatrixToEuler(scaled)[0] == 90);
  const Matrix affine = Read("{2,0,0}{1,3,0}{2,-1,-4}{1,2,3}");
  const auto expected = Read("{0,2,0}{-3,1,0}{1,2,-4}{1,2,3}");
  const Matrix rotated = MatrixUtils::ReplaceOrientation(affine, EulerToMatrix(90, 0, 0));
  assert(BasisNear(rotated, expected) && rotated.o == affine.o);
  const Matrix degenerate = Read("{1,0,0}{2,0,0}{0,0,0}{0,0,0}");
  CheckOrthonormal(MatrixUtils::ExtractOrientation(degenerate));
  assert(BasisNear(MatrixUtils::ReplaceOrientation(degenerate, EulerToMatrix(90, 0, 0)),
                   Read("{0,1,0}{0,2,0}{0,0,0}{0,0,0}")));
  const float infinity = std::numeric_limits<float>::infinity();
  Matrix invalid = affine;
  invalid.w[1] = infinity;
  const auto angles = MatrixToEuler(invalid);
  assert(angles[0] == 0 && angles[1] == 0 && angles[2] == 0);
  const auto unchanged = MatrixUtils::ReplaceOrientation(invalid, EulerToMatrix(45, 0, 0));
  assert(unchanged.u == invalid.u && unchanged.v == invalid.v && unchanged.w == invalid.w);
  assert(BasisNear(EulerToMatrix(infinity, 30, 20), Matrix{}));
}

void CheckRotationRoundTrips() {
  std::mt19937 engine(180);
  for (int i = 0; i < 1000; ++i) {
    const auto sample = [&] { return static_cast<double>(engine() % 144001) / 100 - 720; };
    const Matrix original = MatrixUtils::EulerToMatrix(sample(), sample(), sample());
    CheckOrthonormal(original);
    const auto angles = MatrixUtils::MatrixToEuler(original);
    assert(angles[0] >= -180 && angles[0] < 180 && angles[2] >= -180 && angles[2] < 180);
    assert(angles[1] >= -90 && angles[1] <= 90);
    assert(BasisNear(original, MatrixUtils::EulerToMatrix(angles[0], angles[1], angles[2])));
  }
}

}

int main() {
  CheckCanonicalRotations();
  CheckLegacyMatrices();
  CheckSingularitiesAndAffineBasis();
  CheckRotationRoundTrips();
  {
    Matrix m;
    const std::string text =
        "{0.035,0,8.53590478e-08}{0,0.035,0}{-8.53590478e-08,0,0.035}{1000,-2000,3000}";
    if (!MatrixUtils::ParseMatrix(text, m)) {
      std::cerr << "ParseMatrix rejected scientific notation input\n";
      return 1;
    }

    if (!Near(m.u[0], 0.035f) || !Near(m.u[2], 8.53590478e-08f) ||
        !Near(m.w[0], -8.53590478e-08f) || !Near(m.o[0], 1000.0f) ||
        !Near(m.o[2], 3000.0f)) {
      std::cerr << "ParseMatrix values mismatch\n";
      return 1;
    }
  }

  {
    Matrix parent;
    MatrixUtils::ParseMatrix("{1,0,0}{0,1,0}{0,0,1}{10,20,30}", parent);
    Matrix geo;
    MatrixUtils::ParseMatrix("{0.0254,0,0}{0,0.0254,0}{0,0,0.0254}{1,2,3}", geo);

    Matrix composed = MatrixUtils::Multiply(parent, geo);
    if (!Near(composed.u[0], 0.0254f) || !Near(composed.v[1], 0.0254f) ||
        !Near(composed.w[2], 0.0254f) || !Near(composed.o[0], 11.0f) ||
        !Near(composed.o[1], 22.0f) || !Near(composed.o[2], 33.0f)) {
      std::cerr << "Matrix multiply failed to preserve geometry scale\n";
      return 1;
    }
  }


  {
    Matrix source;
    MatrixUtils::ParseMatrix("{0.0254,0,0}{0,0.0508,0}{0,0,0.1016}{100,200,300}", source);

    Matrix rotation = MatrixUtils::EulerToMatrix(90.0f, 0.0f, 0.0f);
    Matrix updated = MatrixUtils::ReplaceOrientation(source, rotation);

    auto scales = MatrixUtils::ExtractScale(updated);
    if (!Near(scales[0], 0.0254f) || !Near(scales[1], 0.0508f) ||
        !Near(scales[2], 0.1016f) || !Near(updated.o[0], 100.0f) ||
        !Near(updated.o[1], 200.0f) || !Near(updated.o[2], 300.0f)) {
      std::cerr << "ReplaceOrientation did not keep source scale\n";
      return 1;
    }
  }



  {
    Matrix rotated = MatrixUtils::EulerToMatrix(90.0f, 0.0f, 0.0f);
    Matrix worldMoved = transform_space::ApplyIncrementalTranslation(
        rotated, {1000.0f, 0.0f, 0.0f}, transform_space::TransformSpace::World);
    Matrix localMoved = transform_space::ApplyIncrementalTranslation(
        rotated, {1000.0f, 0.0f, 0.0f}, transform_space::TransformSpace::Local);
    if (!Near(worldMoved.o[0], 1000.0f) || !Near(worldMoved.o[1], 0.0f) ||
        !Near(localMoved.o[0], 0.0f, 1e-3f) || !Near(localMoved.o[1], 1000.0f, 1e-3f)) {
      std::cerr << "Transform-space translation mismatch\n";
      return 1;
    }
  }

  {
    Matrix source = MatrixUtils::EulerToMatrix(30.0f, 20.0f, 10.0f);
    source.o = {10.0f, 20.0f, 30.0f};
    for (int i = 0; i < 3; ++i) {
      source.u[i] *= 2.0f;
      source.v[i] *= 3.0f;
      source.w[i] *= 4.0f;
    }
    Matrix delta = MatrixUtils::EulerToMatrix(0.0f, 0.0f, 45.0f);
    Matrix worldRotated = transform_space::ApplyIncrementalRotation(
        source, delta, transform_space::TransformSpace::World);
    Matrix localRotated = transform_space::ApplyIncrementalRotation(
        source, delta, transform_space::TransformSpace::Local);
    auto worldScale = MatrixUtils::ExtractScale(worldRotated);
    auto localScale = MatrixUtils::ExtractScale(localRotated);
    if (Near(worldRotated.v[0], localRotated.v[0], 1e-4f) ||
        !Near(worldRotated.o[0], 10.0f) || !Near(worldRotated.o[1], 20.0f) ||
        !Near(worldScale[0], 2.0f, 1e-4f) || !Near(worldScale[1], 3.0f, 1e-4f) ||
        !Near(localScale[2], 4.0f, 1e-4f)) {
      std::cerr << "Transform-space rotation did not preserve expected state\n";
      return 1;
    }
  }

  {
    Matrix degenerate;
    degenerate.u = {0.0f, 0.0f, 0.0f};
    Matrix rotated = transform_space::ApplyIncrementalRotation(
        degenerate, MatrixUtils::EulerToMatrix(0.0f, 45.0f, 0.0f),
        transform_space::TransformSpace::Local);
    for (float value : {rotated.u[0], rotated.u[1], rotated.u[2], rotated.v[0],
                        rotated.v[1], rotated.v[2], rotated.w[0], rotated.w[1], rotated.w[2]}) {
      if (!std::isfinite(value)) {
        std::cerr << "Degenerate transform produced non-finite output\n";
        return 1;
      }
    }
  }

  return 0;
}
