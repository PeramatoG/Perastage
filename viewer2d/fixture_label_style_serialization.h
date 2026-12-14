#pragma once
#include "label_rotation.h"
#include "fixture_label_style.h"
#include "json.hpp"
#include <algorithm>
#include <cmath>

namespace viewer2d {
inline void ReadFieldStyles(const nlohmann::json &json, LabelFieldStyles &styles) {
  const auto it = json.find("presentation");
  if (it == json.end() || !it->is_object()) return;
  const auto version = it->find("version");
  if (version == it->end() || !version->is_number_integer() || (*version != 1 && *version != 2 && *version != 3 && *version != 4 && *version != 5)) return;
  auto a = it->find("fields");
  if (a == it->end() || !a->is_array()) return;
  for (size_t v = 0; v < (*version == 5 ? styles.size() : 3) && v < a->size(); ++v) {
    const auto &row = (*a)[v];
    if (*version == 5 ? !row.is_object() : !row.is_array()) continue;
    size_t index = 0;
    for (const auto &[key, j] : row.items()) {
      if (*version != 5 && index >= fixture_labels::legacy.size()) break;
      const auto slot = *version == 5 ? fixture_labels::Find(key) :
          std::optional{fixture_labels::Index(fixture_labels::legacy[index++])};
      if (!slot) {
        if (j.is_object()) styles[v].unknown[key] = j.dump();
        continue;
      }
      const int f = *slot;
      if (!j.is_object()) continue;
      try {
        LabelFieldStyle s;
        s.visible = j.value("visible", true); s.bold = j.value("bold", false);
        if (*version >= 3) s.fontFamily = j.value("fontFamily", std::string{});
        if (*version >= 4) s.italic = j.value("italic", false);
        if (*version >= 5 && j.contains("rotationDegrees") && j["rotationDegrees"].is_number())
          s.rotationDegrees = NormalizeDegrees(j["rotationDegrees"].get<double>());
        s.size = j.value("sizeMetres", 0.12f);
        s.x = j.value("xMetres", 0.f); s.y = j.value("yMetres", 0.f);
        s.anchor = j.value("anchor", 1); s.alignment = j.value("alignment", 1);
        s.color = j.value("color", s.color);
        s.outlineEnabled = j.value("outlineEnabled", true);
        if (*version == 1 && s.color[0]+s.color[1]+s.color[2] > 1.5f)
          s.outlineColor = {0,0,0};
        s.outlineColor = j.value("outlineColor", s.outlineColor);
        s.outlineWidth = j.value("outlineWidthMetres", s.outlineWidth);
        if (!std::isfinite(s.size) || s.size < 0.004 || s.size > 4 ||
            !std::isfinite(s.x) || !std::isfinite(s.y) ||
            std::abs(s.x) > 100 || std::abs(s.y) > 100 ||
            s.anchor < 0 || s.anchor > 4 || s.alignment < 0 || s.alignment > 2 ||
            !std::isfinite(s.outlineWidth) || s.outlineWidth < 0 || s.outlineWidth > 1 ||
            !std::all_of(s.outlineColor.begin(), s.outlineColor.end(), [](float c) { return std::isfinite(c) && c >= 0 && c <= 1; }) ||
            !std::all_of(s.color.begin(), s.color.end(), [](float c) { return std::isfinite(c) && c >= 0 && c <= 1; })) continue;
        styles[v][f] = s;
      } catch (const nlohmann::json::exception &) { }
    }
  }
}
inline void WriteFieldStyles(nlohmann::json &json, const LabelFieldStyles &styles) {
  nlohmann::json a = nlohmann::json::array();
  bool any = false, hasFont = false, hasItalic = false;
  const auto &bottom = styles.back();
  const bool hasBottom = !bottom.unknown.empty() || std::ranges::any_of(
      bottom.authored, [](const auto &entry) { return entry.second.has_value(); });
  bool keyed = hasBottom;
  for (const auto &view : styles) {
    keyed |= !view.unknown.empty();
    for (const auto &[field, style] : view.authored)
      keyed |= style && (field >= int(fixture_labels::legacy.size()) || NormalizeDegrees(style->rotationDegrees) != 0);
  }
  for (size_t v = 0; v < (hasBottom ? styles.size() : 3); ++v) {
    const auto &view = styles[v];
    nlohmann::json row = keyed ? nlohmann::json::object() : nlohmann::json::array();
    for (const auto &[key, value] : view.unknown) {
      row[key] = nlohmann::json::parse(value);
      any = true;
    }
    for (int i = 0; i < (keyed ? fixture_labels::count : int(fixture_labels::legacy.size())); ++i) {
      const auto &s = view[keyed ? i : fixture_labels::Index(fixture_labels::legacy[i])];
      if (!s) { if (!keyed) row.push_back(nullptr); continue; }
      any = true;
      nlohmann::json record = {{"visible", s->visible}, {"bold", s->bold}, {"sizeMetres", s->size},
        {"xMetres", s->x}, {"yMetres", s->y}, {"anchor", s->anchor},
        {"alignment", s->alignment}, {"color", s->color},
        {"outlineEnabled", s->outlineEnabled}, {"outlineColor", s->outlineColor},
        {"outlineWidthMetres", s->outlineWidth}};
      if (const auto degrees = NormalizeDegrees(s->rotationDegrees); degrees != 0)
        record["rotationDegrees"] = degrees;
      if (!s->fontFamily.empty()) {
        record["fontFamily"] = s->fontFamily;
        hasFont = true;
      }
      if (s->italic) {
        record["italic"] = true;
        hasItalic = true;
      }
      if (keyed) row[std::string(fixture_labels::Describe(i).key)] = std::move(record);
      else row.push_back(std::move(record));
    }
    a.push_back(row);
  }
  if (any) json["presentation"] = {{"version", keyed ? 5 : hasItalic ? 4 : hasFont ? 3 : 2}, {"fields", a}};
}
} // namespace viewer2d
