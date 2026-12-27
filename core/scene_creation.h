#pragma once
#include "fixture.h"
#include "primitive_transform.h"
#include "sceneobject.h"

namespace perastage::creation {
inline SceneObject Screen(std::string uuid, std::string name, Matrix center, float widthMm,
                          float heightMm, float depthMm) {
  SceneObject screen;
  screen.uuid = std::move(uuid);
  screen.name = std::move(name);
  screen.kind = SceneObjectKind::VideoScreen;
  screen.video.emplace().fixtureIdNumeric = 0;
  screen.transform = center;
  screen.geometries.emplace_back(
      "primitive:cube",
      PrimitiveTransform::BuildCubeScale(widthMm / 1000, depthMm / 1000, heightMm / 1000));
  return screen;
}

inline void BindFixture(Fixture &f, const std::string &model, const std::string &mode,
                        const gdtf_package::Provenance &package, float weight,
                        std::optional<float> power, const std::string &color) {
  f.typeName = model;
  f.gdtfMode = mode;
  f.package = package;
  f.gdtfSpec = package.binding;
  f.weightKg = weight;
  f.SetSourcePlanningPower(power);
  f.physicalPropertiesSource = FixturePhysicalPropertiesSource::Gdtf;
  f.physicalPropertiesDirty = false;
  f.automaticVisualColorHex = color;
}
} // namespace perastage::creation
