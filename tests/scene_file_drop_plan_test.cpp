// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_file_drop_plan.h"

#include <cassert>
#include <initializer_list>

int main() {
  using gui::file_drop::Plan;
  using gui::file_drop::Route;
  const auto plan = [](std::initializer_list<std::filesystem::path> paths) {
    return Plan({paths.begin(), paths.size()});
  };
  assert(plan({u8"Luces 演出.3Ds", "model.GlB", "mesh.oBJ"}) == Route::Models);
  assert(plan({"mesh.gltf"}) == Route::Unsupported);
  assert(plan({"mesh.obj", "file.gdtf"}) == Route::Mixed);
  assert(plan({"a.TxT"}) == Route::Rider);
  assert(plan({"a.pDF"}) == Route::Rider);
  assert(plan({"a.txt", "a.pdf"}) == Route::MultipleRiders);
  assert(plan({"a.pdf", "show.mvr"}) == Route::Mixed);
  assert(plan({}) == Route::Empty);
  assert(plan({"fixture.gdtf"}) == Route::Fixtures);
  assert(plan({"model.MVR"}) == Route::Mvr);
  assert(plan({"lighting.PsTg"}) == Route::Project);
  assert(plan({std::filesystem::path(u8"Straße 演出") / u8"éclairage 01.GdTf", "b.gdtf"}) ==
         Route::Fixtures);
  assert(plan({"fixture.gdtf", "image.png"}) == Route::Unsupported);
  assert(plan({"directory", "fixture.gdtf"}) == Route::Unsupported);
  assert(plan({"one.mvr", "two.MVR"}) == Route::MultipleProjects);
  assert(plan({"one.pstg", "two.PSTG"}) == Route::MultipleProjects);
  assert(plan({"one.mvr", "two.pstg"}) == Route::Mixed);
  assert(plan({"fixture.gdtf", "show.pstg"}) == Route::Mixed);
  assert(plan({"show.mvr", "fixture.gdtf"}) == Route::Mixed);
}
