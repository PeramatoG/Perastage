#include "configmanager.h"
#include "layer_service.h"
#include "layer_identity.h"
#include "utf8_utils.h"

#include <cassert>
#include <string>

namespace {

// Builds a minimal scene with one layer and one support assigned to it.
MvrScene MakeSceneWithSupportLayer(const std::string &uuid,
                                   const std::string &name) {
  MvrScene scene;
  Layer layer;
  layer.uuid = uuid;
  layer.name = name;
  scene.layers[uuid] = layer;
  Support support;
  support.uuid = "support-1";
  support.layer = name;
  scene.supports[support.uuid] = support;
  return scene;
}

} // namespace

// Verifies UTF-8 validation and controlled Windows-1252 repair.
int main() {
  assert(IsValidUtf8("Iluminación"));
  assert(IsValidUtf8("Vídeo"));
  assert(IsValidUtf8("Música"));
  assert(IsValidUtf8("照明"));

  const std::string invalid = std::string("rig Iluminaci") + char(0xF3) + "n";
  assert(!IsValidUtf8(invalid));
  const auto repaired = RepairWindows1252AsUtf8(invalid);
  assert(repaired.has_value());
  assert(*repaired == "rig Iluminación");
  assert(RepairWindows1252AsUtf8("rig Iluminación").value() ==
         "rig Iluminación");

  MvrScene scene = MakeSceneWithSupportLayer(
      "f806f881-7e6d-538f-bc17-e2a08ec678f1", invalid);
  Layer valid;
  valid.uuid = "1e4e210c-6fe9-579c-a6f5-e4ba379b368e";
  valid.name = "rig Iluminación";
  scene.layers[valid.uuid] = valid;

  const auto reconcile = layerdomain::ReconcileLegacyLayers(scene);
  assert(reconcile.status == layerdomain::LayerStatus::Success);
  assert(layerdomain::ValidateSceneLayers(scene).status ==
         layerdomain::LayerStatus::Success);
  assert(scene.layers.at("f806f881-7e6d-538f-bc17-e2a08ec678f1").name ==
         "rig Iluminación (Recovered 2)");
  assert(scene.layers.at("1e4e210c-6fe9-579c-a6f5-e4ba379b368e").name ==
         "rig Iluminación");

  const auto earlyUuid = "d1f4d932-8023-4a90-b2ab-c34f0c1cbb62";
  scene.layers.emplace(earlyUuid, Layer{earlyUuid, "A Layer", {}, {}});
  const auto entries = layerdomain::EnumerateLayers(scene);
  assert(entries.front().uuid == layerdomain::DefaultLayerUuid());
  assert(entries.at(1).uuid == earlyUuid);
  bool foundSupportLayer = false;
  for (const auto &entry : entries) {
    if (entry.name == "rig Iluminación (Recovered 2)")
      foundSupportLayer = true;
  }
  assert(foundSupportLayer);

  const auto second = layerdomain::ReconcileLegacyLayers(scene);
  assert(second.status == layerdomain::LayerStatus::NoChange);
  assert(IsValidUtf8("Vídeo"));
  assert(IsValidUtf8("照明"));
  auto &config = ConfigManager::Get();
  auto &project = config.GetScene();
  const auto first = layerdomain::CreateLayer(config, "Front").layerUuid;
  const auto last = layerdomain::CreateLayer(config, "Back").layerUuid;
  const auto empty = layerdomain::DefaultLayerUuid();
  assert(layerdomain::SetCurrentLayer(config, empty).status == layerdomain::LayerStatus::Success);
  auto &survivor = project.fixtures["survivor"];
  layerdomain::AssignLayer(project, survivor, config.GetCurrentLayer());
  assert(survivor.layerUuid == empty);
  config.SetCurrentLayer(last);
  assert(config.GetCurrentLayer() == last);
  layerdomain::AssignLayer(project, project.fixtures["front"], first);
  layerdomain::AssignLayer(project, project.supports["back"], last);
  assert(layerdomain::DeleteLayers(config, {first, empty}).status == layerdomain::LayerStatus::ValidationFailure);
  assert(layerdomain::DeleteLayers(config, {last, "missing"}).status == layerdomain::LayerStatus::NotFound);
  assert(project.fixtures.size() == 2 && project.supports.size() == 1);
  assert(layerdomain::DeleteLayers(config, {first, last}).status == layerdomain::LayerStatus::Success);
  assert(project.fixtures.size() == 1 && project.fixtures.contains("survivor"));
  assert(project.supports.empty() && config.GetCurrentLayer() == empty);
  return 0;
}
