#pragma once
#include <string>
#include "typography/text_outline.h"
#include "fixture_label_keys.h"
#include <array>
#include <map>
#include "../core/fixture_label_fields.h"
#include <optional>

namespace viewer2d {
inline constexpr const char *kLabelDefaultsKey = fixture_labels::kProjectDefaultsEntry;
struct LabelFieldStyle {
  bool visible = true;
  bool bold = false;
  bool italic = false;
  float size = 0.12f; // Scene metres, independent of zoom and DPI.
  std::array<float, 3> color{0, 0, 0};
  bool outlineEnabled = true;
  std::array<float, 3> outlineColor{1, 1, 1};
  float outlineWidth = typography::kFixtureLabelOutlineReferenceMetres; // Physical export radius; relative screen weight.
  int anchor = 1; // Center, top, bottom, left, right of projected fixture bounds.
  int alignment = 1;
  float x = 0, y = 0;
  std::string fontFamily; // Empty retains the historical default.
  double rotationDegrees = 0;
  bool operator==(const LabelFieldStyle &) const = default;
};
struct LabelOrientation {
  std::map<int, std::optional<LabelFieldStyle>> authored;
  std::map<std::string, std::string> unknown;
  auto &operator[](int field) { return authored[field]; }
  const std::optional<LabelFieldStyle> &operator[](int field) const {
    static const std::optional<LabelFieldStyle> absent;
    const auto it = authored.find(field);
    return it == authored.end() ? absent : it->second;
  }
  bool operator==(const LabelOrientation &) const = default;
};
using LabelFieldStyles = std::array<LabelOrientation, 4>;
using ResolvedFields = std::array<LabelFieldStyle, fixture_labels::count>;
inline void OverlayFields(LabelFieldStyles &to, const LabelFieldStyles &from) {
  for (size_t v = 0; v < from.size(); ++v)
    for (const auto &[field, style] : from[v].authored)
      if (style) to[v][field] = style;
}
} // namespace viewer2d
