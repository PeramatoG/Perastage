// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "nanovg.h"
#include "projectutils.h"
#include "typography/font_resources.h"

#include <cstdlib>
#include <cstring>
#include <limits>

inline int ResolveOverlayFont(NVGcontext &context, int fallback, const std::string &reference) {
  if (reference.empty()) return fallback;
  const auto catalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
  const auto resolution = catalog->Resolve(reference, false, false, typography::FontUsage::Local);
  if (!resolution.face) return fallback;
  const auto &metrics = resolution.face->metrics;
  const auto key = "dimension-" + resolution.face->fingerprint.substr(0, 40) +
                   "-" + std::to_string(metrics.faceIndex);
  const int existing = nvgFindFont(&context, key.c_str());
  if (existing >= 0) return existing;
  if (metrics.data.empty() || metrics.data.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    return fallback;
  auto *data = static_cast<unsigned char *>(std::malloc(metrics.data.size()));
  if (!data) return fallback;
  std::memcpy(data, metrics.data.data(), metrics.data.size());
  const int id = nvgCreateFontMemAtIndex(&context, key.c_str(), data,
      static_cast<int>(metrics.data.size()), 1, static_cast<int>(metrics.faceIndex));
  return id >= 0 ? id : fallback;
}
