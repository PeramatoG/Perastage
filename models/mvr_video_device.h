// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "fixture_dmx_addresses.h"

#include <optional>
#include <string>
#include <vector>

enum class MvrVideoSourceType { Ndi, File, Citp, CaptureDevice };
enum class MvrProjectionScale { KeepRatio, IgnoreRatio, KeepSizeCenter };

struct MvrVideoSource {
  MvrVideoSourceType type = MvrVideoSourceType::Ndi;
  std::string linkedGeometry;
  std::string value;
  bool operator==(const MvrVideoSource &) const = default;
};

struct MvrVideoProjection {
  std::vector<MvrVideoSource> sources;
  // An entry with an absent enum represents an explicit empty element.
  std::vector<std::optional<MvrProjectionScale>> scaling;
  bool operator==(const MvrVideoProjection &) const = default;
};

struct MvrVideoDevice {
  std::optional<std::vector<MvrVideoSource>> sources;
  std::vector<MvrVideoProjection> projections;
  std::optional<std::string> function, gdtfSpec, gdtfMode;
  std::optional<bool> castShadow;
  std::optional<int> fixtureIdNumeric, unitNumber, customId, customIdType;
  std::optional<FixtureDmxAddresses> addresses;
};

inline constexpr const char *MvrVideoSourceName(MvrVideoSourceType type) {
  switch (type) {
  case MvrVideoSourceType::Ndi: return "NDI";
  case MvrVideoSourceType::File: return "File";
  case MvrVideoSourceType::Citp: return "CITP";
  case MvrVideoSourceType::CaptureDevice: return "CaptureDevice";
  }
  return "";
}

inline constexpr const char *MvrProjectionScaleName(MvrProjectionScale scale) {
  switch (scale) {
  case MvrProjectionScale::KeepRatio: return "ScaleKeepRatio";
  case MvrProjectionScale::IgnoreRatio: return "ScaleIgnoreRatio";
  case MvrProjectionScale::KeepSizeCenter: return "KeepSizeCenter";
  }
  return "";
}

inline void VisitMvrVideoSources(MvrVideoDevice &device, const auto &visit) {
  if (device.sources)
    for (auto &source : *device.sources) visit(source);
  for (auto &projection : device.projections)
    for (auto &source : projection.sources) visit(source);
}
