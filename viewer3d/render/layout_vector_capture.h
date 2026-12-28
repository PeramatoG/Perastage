// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "canvas2d.h"
#include "mesh.h"
#include "types.h"
#include "viewer3d_types.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>

namespace viewer3d::layout {
// Checks whether a scene object symbol can be placed with an affine view
// transform.
inline bool CanUseAffineSymbolInstance(const Matrix &transform, Viewer2DView view) {
  constexpr float kEpsilon = 1e-4f;
  switch (view) {
  case Viewer2DView::Top:
  case Viewer2DView::Bottom:
    return std::abs(transform.w[0]) <= kEpsilon &&
           std::abs(transform.w[1]) <= kEpsilon;
  case Viewer2DView::Front:
    return std::abs(transform.v[0]) <= kEpsilon &&
           std::abs(transform.v[2]) <= kEpsilon;
  case Viewer2DView::Side:
    return std::abs(transform.u[1]) <= kEpsilon &&
           std::abs(transform.u[2]) <= kEpsilon;
  }
  return false;
}

struct Capture {
  double left{}, bottom{}, right{}, top{};
  std::function<void(size_t, size_t)> progress;
};

// This key is local to one synchronous render. A resolved mesh is immutable
// for that interval and identifies its geometry, materials and variant. Never
// persist these keys or use them across resource synchronization boundaries.
template<class Parts>
std::string DefinitionKey(const Parts &parts, Viewer2DView view, int mode,
                          float r, float g, float b, bool reverse) {
  std::string key = "layout-object:";
  const auto append = [&](const auto &value) {
    key.append(reinterpret_cast<const char *>(&value), sizeof(value));
  };
  append(view);
  append(mode);
  append(r);
  append(g);
  append(b);
  append(reverse);
  for (const auto &part : parts) {
    append(part.mesh);
    const auto &m = part.localTransform;
    for (const auto &axis : {m.u, m.v, m.w, m.o})
      for (float value : axis) append(value);
  }
  return key;
}

// Use the same projected local coordinates and instance transform as the
// PDF commands. Bounds belong to this pass, independent of interactive LOD.
class MeshBounds {
  struct Box {
    std::array<float, 3> low{}, high{};
    bool valid = false;
  };
  std::unordered_map<const Mesh *, Box> boxes_;

  const Box &Get(const Mesh &mesh) {
    auto [entry, added] = boxes_.try_emplace(&mesh);
    auto &box = entry->second;
    if (!added || mesh.vertices.empty() || mesh.vertices.size() % 3) return box;
    box.low.fill(std::numeric_limits<float>::max());
    box.high.fill(std::numeric_limits<float>::lowest());
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
      const auto v = mesh.vertices[i];
      if (!std::isfinite(v)) return box;
      box.low[i % 3] = std::min(box.low[i % 3], v);
      box.high[i % 3] = std::max(box.high[i % 3], v);
    }
    box.valid = true;
    return box;
  }

public:
  template<class Parts, class Project>
  bool Outside(const Capture &crop, const Parts &parts, const Transform2D &t,
               float scale, Project project) {
    if (!(crop.left < crop.right && crop.bottom < crop.top) || parts.empty()) return false;
    for (const auto &part : parts) {
      if (!part.mesh) return false;
      const auto &box = Get(*part.mesh);
      if (!box.valid) return false;
      bool left = true, right = true, above = true, below = true;
      for (unsigned i = 0; i < 8; ++i) {
        std::array<float, 3> p;
        for (unsigned j = 0; j < 3; ++j)
          p[j] = (i & (1u << j) ? box.high[j] : box.low[j]) * scale;
        const auto q = project(part.localTransform, p);
        const double x = t.a * q[0] + t.c * q[1] + t.tx;
        const double y = t.b * q[0] + t.d * q[1] + t.ty;
        if (!std::isfinite(x) || !std::isfinite(y)) return false;
        left &= x < crop.left;
        right &= x > crop.right;
        above &= y > crop.top;
        below &= y < crop.bottom;
      }
      if (!left && !right && !above && !below) return false;
    }
    return true;
  }
};
} // namespace viewer3d::layout
