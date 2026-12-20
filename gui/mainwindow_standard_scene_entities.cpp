// This file is part of Perastage. License: GPL-3.0-or-later.
#include "creation_layer.h"
#include "mainwindow.h"

#include "configmanager.h"
#include "command/command_mutation_transaction.h"
#include "project_mutation_host.h"
#include "scene_node_operations.h"
#include <algorithm>
#include "guiconfigservices.h"
#include "layer_identity.h"
#include "organization/allocate_scene_uuid.h"
#include "scene_navigator_actions.h"
#include "scene_object_primitive_dialogs.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

void MainWindow::AddStandardSceneObject(SceneObjectKind kind) {
  if (kind == SceneObjectKind::SceneObject) return;
  auto &config = guiConfigServices->LegacyConfigManager();
  config.CancelScenePreview();
  auto &scene = config.GetScene();
  auto layer = layerdomain::CreationLayer(config);
  if (layer.empty()) return;
  if (!gui::organization::CheckScopeEditable(*this, config,
        {perastage::query::OrganizationKind::Layer, layer})) return;

  SceneObject object;
  object.kind = kind;
  object.uuid = perastage::organization::AllocateSceneUuid(scene);
  if (object.uuid.empty()) return;
  if (kind == SceneObjectKind::FocusPoint) {
    object.name = _("Focus Point").utf8_string();
    object.geometries.emplace_back("primitive:sphere",
        scene_object_primitives::BuildSphereScaleTransform(0.10));
  } else {
    const bool screen = kind == SceneObjectKind::VideoScreen;
    object.name = (screen ? _("Video Screen") : _("Projector")).utf8_string();
    object.video.emplace().fixtureIdNumeric = 0;
    object.geometries.emplace_back("primitive:cube",
        scene_object_primitives::BuildCubeScaleTransform(screen ? 2.0 : 0.4,
                                                         screen ? 1.125 : 0.15,
                                                         screen ? 0.05 : 0.3));
  }
  const bool in2D = viewport2DPanel && viewport2DPanel->IsShownOnScreen();
  const bool in3D = viewportPanel && viewportPanel->IsShownOnScreen();
  if (!scene.layers.contains(layer) && layer != layerdomain::DefaultLayerUuid()) return;
  if (!in2D && !in3D) config.PushUndoState("add standard scene object");
  if (layer == layerdomain::DefaultLayerUuid() && !scene.layers.contains(layer))
    layerdomain::EnsureDefaultLayer(scene);
  if (!scene.layers.contains(layer)) return;
  layerdomain::AssignLayer(scene, object, layer);
  const auto id = object.uuid;
  scene.sceneObjects.emplace(id, std::move(object));
  if (in2D) viewport2DPanel->BeginContinuousPlacement(ContinuousPlacementType::SceneObject, id);
  else if (in3D) viewportPanel->BeginContinuousPlacement(ContinuousPlacementType::SceneObject, id);
  else config.NotifyChange(ConfigManager::Change::Scene);
  if (in2D || in3D) {
    if (viewport2DPanel) viewport2DPanel->UpdateScene();
    if (viewportPanel) viewportPanel->UpdateScene();
  } else {
    RefreshAfterPublishedSceneUpdate(true);
  }
}


// Keeps keyboard deletion tied to the authoritative scene selection.
bool MainWindow::DeleteStandardSceneSelection(
    const std::vector<scene_grouping::SceneTransformTarget> &targets) {
  auto &config = guiConfigServices->LegacyConfigManager();
  auto &scene = config.GetScene();
  if (!std::ranges::any_of(targets, [&](const auto &target) {
        const auto node = scene.sceneObjects.find(target.uuid);
        return target.type == MvrNodeType::SceneObject && node != scene.sceneObjects.end() &&
               node->second.kind != SceneObjectKind::SceneObject;
      })) return false;

  if (!gui::organization::CheckRemovalEditable(*this, config, targets)) return true;
  scene_grouping::ObjectSelection selection{config.GetSelectedFixtures(), config.GetSelectedTrusses(),
      config.GetSelectedSupports(), config.GetSelectedSceneObjects(), config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config);
  perastage::command::ExecutionContext context{scene, selection, host};
  perastage::command::MutationTransaction mutation(context);
  if (scene_node_operations::RemoveNodes(scene, targets).changed) {
    config.SetSceneSelection({});
    mutation.Commit({true, false}, "delete selected elements");
    RefreshAfterPublishedSceneUpdate(true);
  }
  return true;
}
