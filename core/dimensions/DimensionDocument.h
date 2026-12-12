// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LinearDimension.h"
#include "json.hpp"

#include <set>
#include <vector>

namespace dimensions {

struct Document {
  std::vector<LinearDimension> records;
  // Unknown and invalid records stay in the native metadata on subsequent saves.
  nlohmann::json retained = nlohmann::json::array();
  bool supported = true;
  std::size_t generation = 0;
  std::array<std::size_t, 3> fingerprints{};
};

inline Document Read(const std::optional<std::string> &metadata) {
  Document document;
  if (!metadata) return document;
  const auto root = nlohmann::json::parse(*metadata, nullptr, false);
  if (!root.is_object() || !root.contains("version") || root["version"] != 1 ||
      !root.contains("records") || !root["records"].is_array()) {
    document.supported = false;
    return document;
  }
  std::set<std::string> ids;
  for (const auto &entry : root["records"]) {
    try {
      LinearDimension d;
      entry.at("id").get_to(d.id);
      if (d.id.empty() || d.id.size() > 64 || ids.contains(d.id))
        throw std::invalid_argument("Invalid dimension identity");
      entry.at("kind").get_to(d.kind);
      entry.at("plane").get_to(d.plane);
      entry.at("first").get_to(d.first);
      entry.at("second").get_to(d.second);
      entry.at("offset").get_to(d.offset);
      entry.at("visible").get_to(d.visible);
      entry.at("units").get_to(d.units);
      entry.at("precision").get_to(d.precision);
      entry.at("textSize").get_to(d.textSize);
      entry.at("lineWidth").get_to(d.lineWidth);
      const auto color = [&](const char *name) {
        const auto values = entry.at(name).get<std::array<int, 3>>();
        if (!std::ranges::all_of(values, [](int v) { return v >= 0 && v <= 255; }))
          throw std::invalid_argument("Invalid dimension color");
        return Color{static_cast<unsigned char>(values[0]), static_cast<unsigned char>(values[1]),
                     static_cast<unsigned char>(values[2])};
      };
      d.textColor = color("textColor");
      d.lineColor = color("lineColor");
      if (entry.size() != 13 || !Valid(d) || document.records.size() == kMaxDimensions)
        throw std::invalid_argument("Unsupported dimension record");
      ids.insert(d.id);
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
    records.push_back({{"id", d.id}, {"kind", d.kind}, {"plane", d.plane},
                       {"first", d.first}, {"second", d.second}, {"offset", d.offset},
                       {"visible", d.visible}, {"units", d.units}, {"precision", d.precision},
                       {"textSize", d.textSize}, {"lineWidth", d.lineWidth},
                       {"textColor", d.textColor}, {"lineColor", d.lineColor}});
  }
  for (const auto &entry : document.retained) records.push_back(entry);
  return nlohmann::json{{"version", 1}, {"records", std::move(records)}}.dump();
}

} // namespace dimensions
