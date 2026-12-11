// This file is part of Perastage. License: GPL-3.0-or-later.
#include "fixture_focus_lines.h"

#include "configmanager.h"
#include "fixture_focus_pose.h"
#include "scenedatamanager.h"
#include "viewer3dcontroller.h"
#include <GL/glew.h>

#include <cmath>

void DrawFixtureFocusLines(Viewer3DController &controller, const RenderFrameContext &context,
                           const Viewer3DVisibleSet &visible) {
  namespace focus = perastage::focus;
  if (context.idOnlyPass || controller.GetCaptureCanvas()) return;
  const auto &config = ConfigManager::Get();
  const auto lines = focus::ParseLines(config.GetValue(focus::kLines).value_or(""));
  if (lines == focus::Lines::Never ||
      (lines == focus::Lines::Selected && config.GetSelectedFixtures().empty() &&
       config.GetSelectedSceneObjects().empty() && config.GetSelectedGroupObjects().empty()))
    return;
  const auto policy = viewer3d::ReadFocusPolicy(config);
  const auto &fixtures = SceneDataManager::Instance().GetFixtures();
  const auto &objects = SceneDataManager::Instance().GetSceneObjects();
  auto &resources = controller.GetResourceSyncState();
  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glDisable(GL_LIGHTING);
  glDisable(GL_TEXTURE_2D);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  glEnable(GL_LINE_STIPPLE);
  glLineStipple(1, 0x3333);
  glLineWidth(1.0f);
  glBegin(GL_LINES);
  for (const auto &uuid : visible.fixtureUuids) {
    const auto node = fixtures.find(uuid);
    if (node == fixtures.end() || node->second.focus.empty()) continue;
    const auto &fixture = node->second;
    if (lines == focus::Lines::Selected && !controller.IsUuidSelected(uuid) &&
        !controller.IsUuidSelected(fixture.focus)) continue;
    const auto *target = viewer3d::FindFocusTarget(objects, fixture);
    if (!target || context.hiddenLayers.contains(target->layerUuid) ||
        (context.sceneVisibility &&
         context.sceneVisibility->Contains(MvrNodeType::SceneObject, target->uuid)))
      continue;
    const auto key = viewer3d::FindFocusResourceKey(resources, fixture);
    const auto *pose = viewer3d::ResolveFixturePose(resources, fixture, target, key, policy);
    const auto end = viewer3d::RenderPoint(target->transform.o);
    const auto start = pose && pose->emissionOrigin ? *pose->emissionOrigin : viewer3d::RenderPoint(fixture.transform.o);
    if (!std::isfinite(start[0]) || !std::isfinite(start[1]) || !std::isfinite(start[2]) ||
        !std::isfinite(end[0]) || !std::isfinite(end[1]) || !std::isfinite(end[2])) continue;
    const bool aligned = pose && (pose->status == focus::Status::Aimed ||
        pose->status == focus::Status::Partial || pose->status == focus::Status::WholeModel);
    if (aligned)
      glColor4f(0.20f, 0.62f, 0.94f, 0.75f);
    else
      glColor4f(0.90f, 0.52f, 0.16f, 0.75f);
    glVertex3fv(start.data());
    glVertex3fv(end.data());
  }
  glEnd();
  glPopAttrib();
}

const perastage::focus::Pose *Viewer3DController::InspectFixturePose(const Fixture &fixture) const {
  const auto &config = ConfigManager::Get();
  const auto &state = m_resourceSyncState;
  const auto &objects = SceneDataManager::Instance().GetSceneObjects();
  viewer3d::SceneFocusPoses().SetEpoch(config.GetSceneEpoch());
  const auto key = viewer3d::FindFocusResourceKey(state, fixture);
  return viewer3d::ResolveFixturePose(state, fixture, viewer3d::FindFocusTarget(objects, fixture),
                                    key, viewer3d::ReadFocusPolicy(config));
}
