// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "PerastageSvgSymbol.h"
#include "matrixutils.h"

#include <optional>
#include <string_view>
#include <unordered_map>
#include <tinyxml2.h>

namespace symbols {
namespace legend_svg {
using Element = tinyxml2::XMLElement;

struct Part {
  const Element *model;
  Matrix transform;
};

inline std::optional<std::vector<Part>> ResolveParts(const Element &fixtureType) {
  const auto *geometries = fixtureType.FirstChildElement("Geometries");
  const auto *models = fixtureType.FirstChildElement("Models");
  if (!geometries || !models) return std::nullopt;
  std::unordered_map<std::string_view, const Element *> definitions, modelByName;
  auto index = [](auto &byName, const Element *parent) {
    for (auto *node = parent->FirstChildElement(); node; node = node->NextSiblingElement()) {
      if (const char *name = node->Attribute("Name"); name && *name)
        if (!byName.emplace(name, node).second) return false;
    }
    return true;
  };
  if (!index(definitions, geometries) || !index(modelByName, models)) return std::nullopt;
  const Element *root = nullptr;
  if (const auto *modes = fixtureType.FirstChildElement("DMXModes")) {
    for (auto *mode = modes->FirstChildElement("DMXMode"); mode; mode = mode->NextSiblingElement("DMXMode")) {
      const auto *name = mode->Attribute("Geometry");
      const auto found = name ? definitions.find(name) : definitions.end();
      if (found == definitions.end() || (root && root != found->second)) return std::nullopt;
      root = found->second;
    }
  }
  if (!root && definitions.size() == 1) root = definitions.begin()->second;
  if (!root) return std::nullopt;
  std::vector<Part> parts;
  std::vector<const Element *> active;
  size_t visited = 0;
  auto walk = [&](auto &recurse, const Element &node, const Matrix &parent,
                  const char *overrideModel) -> bool {
    if (active.size() >= 64 || ++visited > 8192 ||
        std::ranges::find(active, &node) != active.end()) return false;
    active.push_back(&node);
    Matrix local = MatrixUtils::Identity();
    if (const char *position = node.Attribute("Position"); position &&
        !MatrixUtils::ParseMatrix(position, local)) return false;
    const Matrix world = MatrixUtils::Multiply(parent, local);
    const std::string_view kind = node.Name();
    const auto *model = overrideModel ? overrideModel : node.Attribute("Model");
    if (kind == "GeometryReference") {
      const auto *reference = node.Attribute("Geometry");
      const auto found = reference ? definitions.find(reference) : definitions.end();
      if (found == definitions.end() || !recurse(recurse, *found->second, world, model)) return false;
    } else {
      // Wiring and mounting nodes do not represent fixture body geometry.
      if (model && *model && kind != "WiringObject" && kind != "Magnet") {
        const auto found = modelByName.find(model);
        if (found == modelByName.end()) return false;
        parts.push_back({found->second, world});
      }
      for (auto *child = node.FirstChildElement(); child; child = child->NextSiblingElement())
        if (!recurse(recurse, *child, world, nullptr)) return false;
    }
    active.pop_back();
    return true;
  };
  if (!walk(walk, *root, MatrixUtils::Identity(), nullptr) || parts.empty()) return std::nullopt;
  return parts;
}

// Maps SVG coordinates (right/down) into the fixture's parallel plane. A
// tilted component changes the visible 3D silhouette and requires projection.
inline bool AppendPart(PerastageSvgSymbolData &target, PerastageSvgSymbolData part,
                       const Matrix &world, SymbolViewKind view) {
  const bool side = view == SymbolViewKind::Left || view == SymbolViewKind::Right;
  const bool front = view == SymbolViewKind::Front;
  const int horizontal = side ? 1 : 0;
  const int vertical = side || front ? 2 : 1;
  const int depth = 3 - horizontal - vertical;
  const double signX = side || view == SymbolViewKind::Bottom ? -1 : 1;
  const double signY = -1;
  const std::array bases{world.u, world.v, world.w};
  constexpr double tolerance = 0.00001;
  if (std::abs(bases[horizontal][depth]) > tolerance ||
      std::abs(bases[vertical][depth]) > tolerance ||
      bases[depth][depth] <= tolerance) return false;
  auto transform = [&](auto &points) {
    for (auto &point : points) {
      const double x = signX * (point.x - part.offsetXmm);
      const double y = signY * (point.y - part.offsetYmm);
      point = {signX * (world.o[horizontal] * 1000.0 + bases[horizontal][horizontal] * x + bases[vertical][horizontal] * y),
               signY * (world.o[vertical] * 1000.0 + bases[horizontal][vertical] * x + bases[vertical][vertical] * y)};
      if (!std::isfinite(point.x) || !std::isfinite(point.y)) return false;
    }
    return true;
  };
  const double area = bases[horizontal][horizontal] * bases[vertical][vertical] -
                      bases[horizontal][vertical] * bases[vertical][horizontal];
  if (!std::isfinite(area) || std::abs(area) <= tolerance) return false;
  // Keep the contour of every model in a composite, including parts that
  // encode the outline directly on a filled polygon.
  if (part.strokes.empty()) {
    auto addContour = [&](const auto &points) {
      if (points.size() < 3) return;
      auto &stroke = part.strokes.emplace_back();
      stroke.points = points;
      stroke.points.push_back(points.front());
    };
    for (const auto &fill : part.fills) {
      addContour(fill.points);
      for (const auto &hole : fill.holes) addContour(hole);
    }
  }
  for (auto &fill : part.fills) {
    if (!transform(fill.points)) return false;
    for (auto &hole : fill.holes) if (!transform(hole)) return false;
    target.fills.push_back(std::move(fill));
  }
  for (auto &stroke : part.strokes) {
    if (!transform(stroke.points)) return false;
    if (stroke.strokeWidthMm) *stroke.strokeWidthMm *= std::sqrt(std::abs(area));
    target.strokes.push_back(std::move(stroke));
  }
  return true;
}
} // namespace legend_svg
} // namespace symbols
