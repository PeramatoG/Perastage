// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "sceneobject.h"
#include <array>
#include <cmath>
#include <optional>

namespace perastage::screen {
using Sizes = std::array<double, 3>; // Width, height, thickness in metres.

inline bool Compatible(const SceneObject &object, bool legacy = false) {
  if (object.kind != SceneObjectKind::VideoScreen &&
      !(legacy && object.kind == SceneObjectKind::SceneObject))
    return false;
  if (object.geometries.size() != 1 ||
      (object.video && object.video->gdtfSpec &&
       !object.video->gdtfSpec->empty()))
    return false;
  const auto &g = object.geometries.front();
  return g.modelFile == "primitive:cube" && g.sourceSymbolUuid.empty() &&
         g.sourceSymdefUuid.empty();
}

inline bool Valid(const Matrix &m) {
  const auto &[a, b, c] = m.u;
  const auto &[d, e, f] = m.v;
  const auto &[g, h, i] = m.w;
  const double determinant =
      a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  const double volume =
      std::hypot(a, b, c) * std::hypot(d, e, f) * std::hypot(g, h, i);
  return std::isfinite(determinant) && std::abs(determinant) > volume * 1e-7 &&
         std::isfinite(m.o[0]) && std::isfinite(m.o[1]) &&
         std::isfinite(m.o[2]);
}

inline std::optional<Sizes> Measure(const SceneObject &object,
                                    bool legacy = false) {
  if (!Compatible(object, legacy))
    return {};
  const auto &m = object.transform;
  const auto &g = object.geometries.front().localTransform;
  if (!Valid(m) || !Valid(g))
    return {};
  const auto length = [&](const auto &axis) {
    std::array<double, 3> linear{};
    for (int j = 0; j < 3; ++j)
      linear[j] = m.u[j] * axis[0] + m.v[j] * axis[1] + m.w[j] * axis[2];
    return std::hypot(linear[0], linear[1], linear[2]);
  };
  Sizes sizes{length(g.u), length(g.w), length(g.v)};
  for (auto size : sizes)
    if (!std::isfinite(size) || size < 0.01 - 1e-8 || size > 1000.0001)
      return {};
  return sizes;
}

// Compute a replacement without touching the live scene or its other axes.
inline std::optional<Matrix> Resize(const SceneObject &object,
                                    const Sizes &sizes, bool legacy = false) {
  auto before = Measure(object, legacy);
  if (!before)
    return {};
  auto matrix = object.geometries.front().localTransform;
  const std::array axes{&matrix.u, &matrix.w, &matrix.v};
  bool changed = false;
  for (int j = 0; j < 3; ++j) {
    if (sizes[j] == (*before)[j])
      continue;
    if (!std::isfinite(sizes[j]) || sizes[j] < 0.01 || sizes[j] > 1000)
      return {};
    for (auto &v : *axes[j]) {
      const auto scaled = static_cast<float>(v * (sizes[j] / (*before)[j]));
      changed |= scaled != v;
      v = scaled;
    }
  }
  if (!changed || !Valid(matrix))
    return {};
  return matrix;
}
} // namespace perastage::screen
