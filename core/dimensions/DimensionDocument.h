// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LinearDimension.h"
#include "json.hpp"

#include <set>
#include <map>
#include <vector>

namespace dimensions {

struct Document {
  std::vector<LinearDimension> records;
  // Unknown and invalid records stay in the native metadata on subsequent saves.
  nlohmann::json retained = nlohmann::json::array();
  bool supported = true;
  std::size_t generation = 0;
  nlohmann::json extensions = nlohmann::json::object();
  std::map<std::string, nlohmann::json> recordExtensions;
  std::array<std::size_t, 3> fingerprints{};
};

inline Document Read(const std::optional<std::string> &metadata) {
  Document document;
  if (!metadata) return document;
  const auto root = nlohmann::json::parse(*metadata, nullptr, false);
  if (!root.is_object() || !root.contains("version") || (root["version"] != 1 && root["version"] != 2) ||
      !root.contains("records") || !root["records"].is_array()) {
    document.supported = false;
    return document;
  }
  document.extensions = root;
  document.extensions.erase("version");
  document.extensions.erase("records");
  std::set<std::string> ids;
  for (const auto &entry : root["records"]) {
    try {
      LinearDimension d;
      entry.at("id").get_to(d.id);
      if (d.id.empty() || d.id.size() > 64 || ids.contains(d.id))
        throw std::invalid_argument("Invalid dimension identity");
      entry.at("kind").get_to(d.kind);
      entry.at("plane").get_to(d.plane);
      for (const char *key : {"first", "second", "textColor", "lineColor"})
        if (!entry.at(key).is_array() || entry.at(key).size() != 3)
          throw std::invalid_argument("Invalid dimension vector");
      entry.at("first").get_to(d.first);
      entry.at("second").get_to(d.second);
      entry.at("offset").get_to(d.offset);
      entry.at("visible").get_to(d.visible);
      entry.at("units").get_to(d.units);
      entry.at("precision").get_to(d.precision);
      entry.at("textSize").get_to(d.textSize);
      entry.at("lineWidth").get_to(d.lineWidth);
      if (entry.contains("name")) entry.at("name").get_to(d.name);
      if (entry.contains("layerUuid")) entry.at("layerUuid").get_to(d.layerUuid);
      if (entry.contains("font")) entry.at("font").get_to(d.font);
      if (entry.contains("textAlignment")) entry.at("textAlignment").get_to(d.textAlignment);
      const auto color = [&](const char *name) {
        const auto values = entry.at(name).get<std::array<int, 3>>();
        if (!std::ranges::all_of(values, [](int v) { return v >= 0 && v <= 255; }))
          throw std::invalid_argument("Invalid dimension color");
        return Color{static_cast<unsigned char>(values[0]), static_cast<unsigned char>(values[1]),
                     static_cast<unsigned char>(values[2])};
      };
      d.textColor = color("textColor");
      d.lineColor = color("lineColor");
      if (!Valid(d) || document.records.size() == kMaxDimensions)
        throw std::invalid_argument("Unsupported dimension record");
      ids.insert(d.id);
      auto extra = entry;
      for (const char *key : {"id", "kind", "plane", "first", "second", "offset", "visible",
                               "units", "precision", "textSize", "lineWidth", "textColor",
                               "lineColor", "name", "layerUuid", "font", "textAlignment"})
        extra.erase(key);
      if (!extra.empty()) document.recordExtensions.emplace(d.id, std::move(extra));
      document.records.push_back(std::move(d));
    } catch (const nlohmann::json::exception &) {
      document.retained.push_back(entry);
    } catch (const std::invalid_argument &) {
      document.retained.push_back(entry);
    }
  }
  return document;
}

inline std::string Write(const Document &document) {
  auto records = nlohmann::json::array();
  for (const auto &d : document.records) {
    nlohmann::json entry{{"id", d.id}, {"kind", d.kind}, {"plane", d.plane},
                       {"first", d.first}, {"second", d.second}, {"offset", d.offset},
                       {"visible", d.visible}, {"units", d.units}, {"precision", d.precision},
                       {"textSize", d.textSize}, {"lineWidth", d.lineWidth},
                       {"textColor", d.textColor}, {"lineColor", d.lineColor},
                       {"name", d.name}, {"layerUuid", d.layerUuid}, {"font", d.font},
                       {"textAlignment", d.textAlignment}};
    if (const auto it = document.recordExtensions.find(d.id); it != document.recordExtensions.end()) {
      auto extra = it->second;
      extra.update(entry);
      entry = std::move(extra);
    }
    records.push_back(std::move(entry));
  }
  for (const auto &entry : document.retained) records.push_back(entry);
  auto root = document.extensions;
  root["version"] = 2;
  root["records"] = std::move(records);
  return root.dump();
}

} // namespace dimensions
