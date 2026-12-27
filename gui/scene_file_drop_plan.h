// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <filesystem>
#include <span>

namespace gui::file_drop {
enum class Route { Empty, Unsupported, Mixed, MultipleProjects, MultipleRiders, Models, Rider, Fixtures, Mvr, Project };

inline Route Classify(const std::filesystem::path &file) {
  auto extension = file.extension().u8string();
  for (auto &character : extension)
    if (character >= u8'A' && character <= u8'Z')
      character += u8'a' - u8'A';
  if (extension == u8".3ds" || extension == u8".glb" || extension == u8".obj")
    return Route::Models;
  if (extension == u8".txt" || extension == u8".pdf") return Route::Rider;
  if (extension == u8".gdtf") return Route::Fixtures;
  if (extension == u8".mvr") return Route::Mvr;
  if (extension == u8".pstg") return Route::Project;
  return Route::Unsupported;
}

inline Route Plan(std::span<const std::filesystem::path> paths) {
  if (paths.empty()) return Route::Empty;
  const auto route = Classify(paths.front());
  bool mixed = false;
  for (const auto &path : paths) {
    const auto type = Classify(path);
    if (type == Route::Unsupported) return type;
    mixed |= type != route;
  }
  if (mixed) return Route::Mixed;
  if (paths.size() > 1 && route == Route::Rider) return Route::MultipleRiders;
  if (paths.size() > 1 && route != Route::Fixtures && route != Route::Models) return Route::MultipleProjects;
  return route;
}
} // namespace gui::file_drop
