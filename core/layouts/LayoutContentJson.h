#pragma once
#include "LayoutContent.h"
#include "json.hpp"
#include <limits>

namespace layouts {
inline nlohmann::json FilterJson(const LayoutContentFilter &f) {
  return {{"hiddenLayers", f.hiddenLayers}, {"hiddenFixtureTypes", f.hiddenFixtureTypes},
          {"classes", f.classes}, {"groups", f.groups}, {"positions", f.positions},
          {"legacyPositions", f.legacyPositions}, {"categories", f.categories}};
}
inline void ReadFilter(const nlohmann::json &data, LayoutContentFilter &f, bool legacyParsed = false) {
  auto read = [&](const char *key, auto &values) {
    if (auto it = data.find(key); it != data.end() && it->is_array())
      for (const auto &value : *it)
        if (value.is_string()) values.push_back(value.template get<std::string>());
  };
  if (!legacyParsed) {
    read("hiddenLayers", f.hiddenLayers);
    read("hiddenFixtureTypes", f.hiddenFixtureTypes);
  }
  read("classes", f.classes);
  read("groups", f.groups);
  read("positions", f.positions);
  read("legacyPositions", f.legacyPositions);
  read("categories", f.categories);
}
inline nlohmann::json OptionsJson(const LegendOptions &o) {
  return {{"source", o.source == LegendSource::Project ? "project" :
                     o.source == LegendSource::Viewport ? "viewport" :
                     o.source == LegendSource::Custom ? "custom" : o.unknownSource},
          {"viewportId", o.viewport.id}, {"ambiguous", o.ambiguous},
          {"filter", FilterJson(o.filter)}, {"quantity", o.quantity},
          {"manufacturer", o.manufacturer}, {"mode", o.mode}, {"total", o.total},
          {"textSize", o.textSize}, {"rowHeight", o.rowHeight}};
}
inline void ReadOptions(const nlohmann::json &data, LegendOptions &o) {
  auto get = [&](const char *key, auto &value) {
    if (data.contains(key) && data[key].is_boolean()) value = data[key].get<bool>();
  };
  get("quantity", o.quantity);
  get("manufacturer", o.manufacturer);
  get("mode", o.mode);
  get("total", o.total);
  get("ambiguous", o.ambiguous);
  if (data.contains("filter")) ReadFilter(data["filter"], o.filter);
  if (data.contains("source")) {
    const auto &s = data["source"];
    if (s == "viewport") o.source = LegendSource::Viewport;
    else if (s == "custom") o.source = LegendSource::Custom;
    else if (s != "project") {
      o.source = LegendSource::Unknown;
      if (s.is_string()) o.unknownSource = s.get<std::string>();
    }
  }
  if (data.contains("viewportId")) {
    const auto &id = data["viewportId"];
    if (id.is_number_integer() && id > 0 && id <= std::numeric_limits<int>::max())
      o.viewport.id = id.get<int>();
  }
  auto points = [&](const char *key, double maximum) {
    if (!data.contains(key) || !data[key].is_number()) return 0.;
    const double n = data[key].get<double>();
    return n >= 1 && n <= maximum ? n : 0.;
  };
  o.textSize = points("textSize", 72);
  o.rowHeight = points("rowHeight", 500);
}
} // namespace layouts
