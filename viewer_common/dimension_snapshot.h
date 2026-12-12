// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "configmanager.h"
#include "dimensions/DimensionComposition.h"
#include "dimensions/DimensionDocument.h"
#include "logger.h"
#include "dimension_project.h"

namespace viewer_common {

// This adapter is called on the GUI thread. Exporters receive owned commands.
inline const dimensions::Document &DimensionSnapshot(const ConfigManager &config) {
  struct Cache {
    const ConfigManager *owner = nullptr;
    std::size_t epoch = 0, revision = 0;
    std::optional<std::string> metadata;
    dimensions::Document document;
  };
  static thread_local Cache cache;
  const auto epoch = config.GetSceneEpoch();
  const auto revision = config.CaptureDirtyState().revision;
  if (cache.owner != &config || cache.epoch != epoch || cache.revision != revision) {
    auto metadata = config.GetValue(dimensions::kProjectKey);
    if (cache.owner != &config || cache.epoch != epoch || cache.metadata != metadata) {
      auto document = dimensions::Read(metadata);
      document.generation = cache.document.generation + 1;
      for (const auto &d : document.records) {
        if (!d.visible) continue;
        const auto hash = std::hash<std::string>{}(dimensions::Write({{d}}));
        auto &key = document.fingerprints[static_cast<int>(d.plane)];
        key ^= hash + 0x9e3779b9 + (key << 6) + (key >> 2);
      }
      cache.document = std::move(document);
      cache.metadata = std::move(metadata);
      if (!cache.document.supported || !cache.document.retained.empty())
        Logger::Instance().Log(Logger::Level::Warn,
            "Unsupported or invalid technical dimensions were retained in PSTG metadata and omitted from drawing.");
    }
    cache.owner = &config;
    cache.epoch = epoch;
    cache.revision = revision;
  }
  return cache.document;
}

inline std::optional<dimensions::Plane> DimensionPlane(int orientation) {
  if (orientation < 0 || orientation > 2) return {};
  return static_cast<dimensions::Plane>(orientation);
}

template <typename Bounds>
std::optional<Bounds> DimensionFitBounds(
    const ConfigManager &config, std::optional<dimensions::Plane> plane) {
  const auto &document = DimensionSnapshot(config);
  const auto selected = config.GetSelectedDimensions();
  const auto hidden = config.GetHiddenLayers();
  std::optional<Bounds> result;
  const auto accumulate = [&](bool selectionOnly) {
    for (const auto &d : document.records) {
      if (!d.visible || (plane && d.plane != *plane) ||
          dimensions::LayerHidden(config.GetScene(), d, hidden) ||
          (selectionOnly && std::ranges::find(selected, d.id) == selected.end())) continue;
      const auto measurement = dimensions::Measure(d);
      if (!measurement) continue;
      const auto axis = dimensions::Axes(d.plane).normal;
      const auto depth = (d.first[axis] + d.second[axis]) / 2;
      for (const auto &world : {d.first, d.second,
          dimensions::AtDepth(measurement->lineFirst, d.plane, depth),
          dimensions::AtDepth(measurement->lineSecond, d.plane, depth)}) {
        const std::array p{static_cast<float>(world[0]), static_cast<float>(world[1]), static_cast<float>(world[2])};
        if (!result) result = Bounds{p, p};
        for (int i = 0; i < 3; ++i) {
          result->min[i] = std::min(result->min[i], p[i]);
          result->max[i] = std::max(result->max[i], p[i]);
        }
      }
    }
  };
  if (!selected.empty()) accumulate(true);
  if (!result && selected.empty()) accumulate(false);
  return result;
}

} // namespace viewer_common
