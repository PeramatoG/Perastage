// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "configmanager.h"
#include "dimensions/DimensionComposition.h"
#include "dimensions/DimensionDocument.h"
#include "logger.h"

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

} // namespace viewer_common
