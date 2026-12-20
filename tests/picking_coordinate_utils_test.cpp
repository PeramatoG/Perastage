#include "picking_coordinate_utils.h"

#include "pick_ray.h"
#include "pick_scope.h"

#include <cassert>
#include <cstdlib>
#include <iostream>

namespace {

// Verifies a valid mouse coordinate conversion result.
void ExpectConvert(int mouseX, int mouseY, int width, int height, int expectedX,
                   int expectedY) {
  int framebufferX = -1;
  int framebufferY = -1;
  if (!TryConvertMouseToFramebufferPoint(mouseX, mouseY, width, height,
                                         framebufferX, framebufferY)) {
    std::cerr << "Expected conversion to succeed for mouse=(" << mouseX << ','
              << mouseY << ") size=(" << width << ',' << height << ")\n";
    std::exit(1);
  }
  if (framebufferX != expectedX || framebufferY != expectedY) {
    std::cerr << "Unexpected framebuffer point: got=(" << framebufferX << ','
              << framebufferY << ") expected=(" << expectedX << ','
              << expectedY << ")\n";
    std::exit(1);
  }
}

// Verifies that an invalid mouse coordinate conversion is rejected.
void ExpectReject(int mouseX, int mouseY, int width, int height) {
  int framebufferX = 123;
  int framebufferY = 456;
  if (TryConvertMouseToFramebufferPoint(mouseX, mouseY, width, height,
                                        framebufferX, framebufferY)) {
    std::cerr << "Expected conversion to fail for mouse=(" << mouseX << ','
              << mouseY << ") size=(" << width << ',' << height << ")\n";
    std::exit(1);
  }
}

// A 3 m truss rotated 45 degrees spans empty space in its world AABB.
// These are metre coordinates. The first fixture lies outside its 290 mm width.
void CheckScopedPicking() {
  using namespace viewer3d::picking;
  using Objects = PickScope::Objects;
  const auto fixtures = PickScope::For(Target::Fixture, Objects::All, false);
  const auto trusses = PickScope::For(Target::Truss, Objects::All, false);
  const auto all = PickScope::For(Target::Fixture, Objects::All, true);
  assert(fixtures != trusses && fixtures != all);
  assert(!fixtures.Includes(Target::SceneObject) && !trusses.Includes(Target::Fixture));
  assert(all.Includes(Target::Truss) && all.Includes(Target::Fixture));
  assert(all == PickScope::For(Target::SceneObject, Objects::Video, true));
  assert(all.UseSceneDepth(true) && !all.UseSceneDepth(false));

  constexpr double x = -9.912619;
  constexpr double positions[] = {3.950600, 4.319333, 4.692400, 5.056733, 5.425467};
  const double transverse = -((x + 8.965258) + (positions[0] - 3.681013)) / std::sqrt(2.);
  assert(transverse > .145);
  for (const double z : {1.0, 15.264825, 35.0}) {
    const Viewer3DBoundingBox truss{{-11.189109f, 3.578483f, float(z - .025)},
                                     {-8.863424f, 5.904168f, float(z + .265)}};
    for (double y : positions) {
      const Viewer3DBoundingBox fixture{{float(x - .05), float(y - .05), float(z - .05)},
                                         {float(x + .05), float(y + .05), float(z + .05)}};
      for (const double slope : {0., -.466, .466}) {
        const Ray ray{{x, y + 5 * slope, z + 5}, {0, -slope, -1}};
        // A depth test keeps the nearest submitted proxy, independent of draw order.
        auto nearest = [&](const PickScope &scope) {
          std::optional<Target> result;
          double distance = DBL_MAX;
          auto submit = [&](Target target, const Viewer3DBoundingBox &box) {
            double hit = 0;
            if (scope.Includes(target) && IntersectRayWithAabb(ray, box, hit) && hit < distance) {
              distance = hit;
              result = target;
            }
          };
          submit(Target::Truss, truss);
          submit(Target::Fixture, fixture);
          return result;
        };
        assert(nearest(all) == Target::Truss);
        assert(nearest(fixtures) == Target::Fixture);
        assert(nearest(trusses) == Target::Truss);
        for (bool click : {false, true}) {
          assert(!fixtures.UseSceneDepth(click));
          assert(!trusses.UseSceneDepth(click));
        }
      }
    }
  }

  const auto objects = PickScope::For(Target::SceneObject, Objects::Objects, false);
  const auto focus = PickScope::For(Target::SceneObject, Objects::FocusPoints, false);
  const auto video = PickScope::For(Target::SceneObject, Objects::Video, false);
  assert(objects != focus && focus != video && video != objects);
  assert(!objects.Includes(Target::Truss) && !focus.Includes(Target::Fixture));
  using viewport_interaction_scope::AcceptsSceneObject;
  assert(AcceptsSceneObject(objects.objects, SceneObjectKind::SceneObject));
  assert(!AcceptsSceneObject(objects.objects, SceneObjectKind::FocusPoint));
  assert(AcceptsSceneObject(focus.objects, SceneObjectKind::FocusPoint));
  assert(!AcceptsSceneObject(focus.objects, SceneObjectKind::Projector));
  assert(AcceptsSceneObject(video.objects, SceneObjectKind::VideoScreen));
  assert(AcceptsSceneObject(video.objects, SceneObjectKind::Projector));
  assert(!AcceptsSceneObject(video.objects, SceneObjectKind::SceneObject));
}

} // namespace

// Exercises edge and invalid coordinate conversion cases.
int main() {
  CheckScopedPicking();
  ExpectConvert(0, 0, 640, 480, 0, 479);
  ExpectConvert(0, 479, 640, 480, 0, 0);
  ExpectConvert(639, 0, 640, 480, 639, 479);
  ExpectConvert(639, 479, 640, 480, 639, 0);

  ExpectReject(-1, 0, 640, 480);
  ExpectReject(0, -1, 640, 480);
  ExpectReject(640, 0, 640, 480);
  ExpectReject(0, 480, 640, 480);
  ExpectReject(0, 0, 0, 480);
  ExpectReject(0, 0, 640, 0);

  return 0;
}
