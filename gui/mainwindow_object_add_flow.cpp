// This file is part of Perastage. License: GPL-3.0-or-later.
#include "addsceneobjectdialog.h"
#include "configmanager.h"
#include "creation_layer.h"
#include "fixture_insertion_context.h"
#include "guiconfigservices.h"
#include "layer_identity.h"
#include "loose_model.h"
#include "mainwindow.h"
#include "organization/allocate_scene_uuid.h"
#include "scene_navigator_actions.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <wx/msgdlg.h>

// Returns true only when the receiving viewport owns the queue continuation.
bool MainWindow::InsertSceneObject(std::string path, const std::string &name,
                                   const std::string &templateUuid,
                                   const FixtureInsertionContext *context) {
  auto &cfg = guiConfigServices->LegacyConfigManager();
  const auto epoch = cfg.GetSceneEpoch();
  AddSceneObjectDialog dialog(this, context != nullptr);
  if (dialog.ShowModal() != wxID_OK || cfg.GetSceneEpoch() != epoch ||
      cfg.HasScenePreview())
    return false;
  const auto options = dialog.GetRequest();
  const auto eligible = [context](wxWindow *view) {
    return view && view->IsShownOnScreen() &&
           (!context || context->viewport.get() == view);
  };
  auto *two = eligible(viewport2DPanel) ? viewport2DPanel : nullptr;
  auto *three = eligible(viewportPanel) ? viewportPanel : nullptr;
  if (context && !two && !three)
    return false;
  const bool preview = options.continuousPlacement && (two || three);
  const int count = options.continuousPlacement ? 1 : options.quantity;
  if (count < 1 || layerdomain::CreationLayer(cfg).empty() ||
      !gui::organization::CheckScopeEditable(
          *this, cfg,
          {perastage::scene_access::OrganizationKind::Layer,
           cfg.GetCurrentLayer()}))
    return false;

  auto &scene = cfg.GetScene();
  SceneObject prototype;
  runtime_storage::SceneResourceLeasePtr lease;
  if (!templateUuid.empty()) {
    auto it = scene.sceneObjects.find(templateUuid);
    if (it == scene.sceneObjects.end())
      return false;
    prototype.modelFile = it->second.modelFile;
    prototype.geometries = it->second.geometries;
  } else {
    lease = gui::file_drop::StageModel(path);
    if (!lease) {
      wxMessageBox(_("Cannot import the model. Check the geometry, local files "
                     "and size limits."),
                   _("Error"), wxICON_ERROR, this);
      return false;
    }
    prototype.modelFile = path;
  }

  std::string first;
  for (int i = 0; i < count; ++i) {
    SceneObject object = prototype;
    object.uuid = perastage::organization::AllocateSceneUuid(scene);
    if (object.uuid.empty())
      break;
    if (i == 0) {
      first = object.uuid;
      if (!preview)
        cfg.PushUndoState("add scene object");
      if (lease)
        scene.runtimeResourceLeases.push_back(lease);
    }
    object.name = count > 1 ? name + " " + std::to_string(i + 1) : name;
    layerdomain::AssignLayer(scene, object, cfg.GetCurrentLayer());
    scene.sceneObjects[object.uuid] = object;
  }
  if (first.empty())
    return false;
  if (preview) {
    if (two)
      two->BeginContinuousPlacement(ContinuousPlacementType::SceneObject, first,
                                    lease);
    else
      three->BeginContinuousPlacement(ContinuousPlacementType::SceneObject,
                                      first, lease);
  }
  RefreshAfterSceneChange(true, true, !preview);
  if (preview && context) {
    if (two)
      two->InitializeDroppedPlacement(context->dropPosition,
                                      context->placementEnded);
    else
      three->InitializeDroppedPlacement(context->dropPosition,
                                        context->placementEnded);
  }
  RefreshSummary();
  return preview;
}
