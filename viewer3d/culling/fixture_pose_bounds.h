// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "resource_sync_system.h"
#include "viewer3d_types.h"

#include <algorithm>
#include <cmath>

namespace viewer3d::culling {
inline float VectorLength(const std::array<float, 3> &v) {
  return std::hypot(v[0], v[1], v[2]);
}

inline float PoseBasisNorm(const Matrix &m) {
  const auto dot = [](const auto &a, const auto &b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
  };
  if (std::abs(dot(m.u, m.v)) < 1e-5f && std::abs(dot(m.u, m.w)) < 1e-5f &&
      std::abs(dot(m.v, m.w)) < 1e-5f)
    return std::max({VectorLength(m.u), VectorLength(m.v), VectorLength(m.w)});
  return std::sqrt(dot(m.u, m.u) + dot(m.v, m.v) + dot(m.w, m.w));
}

// A sphere around the fixture origin includes the sweep of every pivot.
// Compute it once from the mode's tree and immutable meshes.
inline float FixturePoseRadius(const GdtfGeometryTree &tree) {
  struct Envelope { float offset = 0; float scale = 1; };
  std::vector<Envelope> envelopes;
  envelopes.reserve(tree.nodes.size());
  float radius = 0;
  for (const auto &node : tree.nodes) {
    const auto parent = node.parentIndex < 0 ? Envelope{} : envelopes.at(node.parentIndex);
    const Envelope next{parent.offset + parent.scale * VectorLength(node.localTransform.o),
                         parent.scale * PoseBasisNorm(node.localTransform)};
    envelopes.push_back(next);
    if (!node.hasMesh) continue;
    for (std::size_t i = 0; i + 2 < node.mesh.vertices.size(); i += 3) {
      const auto &p = node.mesh.vertices;
      radius = std::max(radius, next.offset + next.scale * RENDER_SCALE *
                         std::hypot(p[i], p[i+1], p[i+2]));
    }
  }
  return std::isfinite(radius) ? radius : 0;
}

inline void IncludePoseSweep(const ResourceSyncState &state, const Fixture &fixture,
                            const std::string &key, const Matrix &world,
                            Viewer3DBoundingBox &bounds) {
  if (fixture.focus.empty()) return;
  const auto entry = state.fixturePoseRadii.find(key);
  if (entry == state.fixturePoseRadii.end()) return;
  const auto radius = entry->second * PoseBasisNorm(world);
  if (!std::isfinite(radius)) return;
  for (int i = 0; i < 3; ++i) {
    bounds.min[i] = std::min(bounds.min[i], world.o[i] - radius);
    bounds.max[i] = std::max(bounds.max[i], world.o[i] + radius);
  }
}
} // namespace viewer3d::culling
