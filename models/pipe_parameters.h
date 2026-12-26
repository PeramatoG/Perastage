#pragma once
#include <cmath>
#include <optional>

struct PipeParameters {
  float lengthMm;
  float diameterMm;
  std::optional<float> wallMm{};
  bool operator==(const PipeParameters &) const = default;
  bool Valid() const {
    return lengthMm >= 1 && lengthMm <= 1000000 && diameterMm >= 1 &&
           diameterMm <= 2000 &&
           (!wallMm || (*wallMm > 0 && *wallMm < diameterMm / 2));
  }
};
