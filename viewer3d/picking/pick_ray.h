/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once

#include "viewer3d_types.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace viewer3d::picking {
struct Ray {
  std::array<double, 3> origin{0.0, 0.0, 0.0};
  std::array<double, 3> direction{0.0, 0.0, 1.0};
};

inline bool IntersectRayWithAabb(const Ray &ray, const Viewer3DBoundingBox &bb,
                                 double &outHitDistance) {
  constexpr double kEpsilon = 1e-9;
  double tMin = 0.0;
  double tMax = DBL_MAX;

  for (int axis = 0; axis < 3; ++axis) {
    const double origin = ray.origin[axis];
    const double direction = ray.direction[axis];
    const double minBound = bb.min[axis];
    const double maxBound = bb.max[axis];

    if (std::abs(direction) <= kEpsilon) {
      if (origin < minBound || origin > maxBound)
        return false;
      continue;
    }

    const double invDirection = 1.0 / direction;
    double t1 = (minBound - origin) * invDirection;
    double t2 = (maxBound - origin) * invDirection;
    if (t1 > t2)
      std::swap(t1, t2);

    tMin = std::max(tMin, t1);
    tMax = std::min(tMax, t2);
    if (tMin > tMax)
      return false;
  }

  outHitDistance = tMin;
  return true;
}
} // namespace viewer3d::picking
