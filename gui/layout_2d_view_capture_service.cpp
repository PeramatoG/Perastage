#include "layouts/OrthographicViewportMapping.h"
/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "layout_2d_view_capture_service.h"

#include <memory>
#include <optional>
#include <utility>

#include <wx/log.h>

#include "configmanager.h"
#include "ui_render_size.h"
#include "layout_viewport_adapter.h"
#include "guiconfigservices.h"
#include "viewer2doffscreenrenderer.h"
#include "viewer2dpanel.h"

namespace gui::layoutcapture {
namespace {

// Returns whether the cached command buffer must be refreshed for this view.
bool NeedsCapture(const Layout2DViewCaptureRequest &request) {
  return !request.cacheHasCapture || !request.cacheHasRenderState ||
         request.cacheCaptureVersion != request.viewRenderVersion ||
         !request.cacheHasCaptureContentHash ||
         request.cacheCaptureContentHash != request.contentHash;
}

} // namespace

// Schedules a capture for one embedded Layout 2D view when required.
Layout2DViewCaptureScheduleResult ScheduleLayout2DViewCaptureIfNeeded(
    const Layout2DViewCaptureRequest &request,
    const Layout2DViewCaptureCallbacks &callbacks) {
  Layout2DViewCaptureScheduleResult result;
  result.captureNeeded = NeedsCapture(request);
  if (!result.captureNeeded)
    return result;

  if (!request.view || request.panelIsDestroying) {
    wxLogTrace("layout2d.capture",
               "Skipping Layout 2D capture because the view is unavailable.");
    return result;
  }
  if (!request.capturePanel) {
    wxLogTrace("layout2d.capture",
               "Skipping Layout 2D capture for view %d because capture panel "
               "is unavailable.",
               request.view->id);
    return result;
  }
  if (request.panelCaptureInProgress || request.cacheCaptureInProgress)
    return result;
  if (!callbacks.setPanelCaptureInProgress ||
      !callbacks.setCacheCaptureInProgress || !callbacks.storeRenderState ||
      !callbacks.completeCapture) {
    wxLogTrace("layout2d.capture",
               "Skipping Layout 2D capture for view %d because callbacks are "
               "incomplete.",
               request.view->id);
    return result;
  }

  const auto frame = layouts::ResolveViewportFrame(*request.view);
  const bool fixed = request.view->scaleMode == layouts::ViewportScaleMode::Fixed;
  const int fallbackViewportWidth = fixed ? 1600 :
      layouts::ResolveFreeCameraDimension(request.view->camera.viewportWidth, frame.width);
  const int fallbackViewportHeight = fixed ? 1200 :
      layouts::ResolveFreeCameraDimension(request.view->camera.viewportHeight, frame.height);
  if (fallbackViewportWidth <= 0 || fallbackViewportHeight <= 0) {
    wxLogTrace("layout2d.capture",
               "Skipping Layout 2D capture for view %d because the viewport is "
               "invalid.",
               request.view->id);
    return result;
  }

  callbacks.setPanelCaptureInProgress(true);
  callbacks.setCacheCaptureInProgress(true);

  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  viewer2d::Viewer2DState layoutState =
      viewer2d::FromLayoutDefinition(*request.view);
  layoutState.renderOptions.darkMode = false;

  if (request.offscreenRenderer) {
    request.offscreenRenderer->SetViewportSize(
        wxSize(fallbackViewportWidth, fallbackViewportHeight));
    request.offscreenRenderer->PrepareForCapture();
  } else {
    wxLogTrace("layout2d.capture",
               "Scheduling Layout 2D capture for view %d without offscreen "
               "renderer preparation.",
               request.view->id);
  }

  const auto framebuffer = ResolveRenderSize(request.capturePanel);
  viewer2d::PreparePhysicalCapture(*request.view, layoutState.camera,
      framebuffer.IsValid() ? framebuffer.width : fallbackViewportWidth,
      framebuffer.IsValid() ? framebuffer.height : fallbackViewportHeight);
  viewer2d::ScopedViewer2DState stateGuard(
      request.capturePanel, nullptr, cfg, layoutState, nullptr, nullptr, false);
  // A failed immediate capture can leave its callback registered. Never
  // retain Layout callbacks, panel pointers or state guards in that slot.
  using Frame = std::pair<CommandBuffer, Viewer2DViewState>;
  auto received = std::make_shared<std::optional<Frame>>();
  request.capturePanel->CaptureFrameNow(
      [received](CommandBuffer buffer, Viewer2DViewState state) {
        received->emplace(std::move(buffer), state);
      }, true, true);
  if (!*received) {
    callbacks.setPanelCaptureInProgress(false);
    callbacks.setCacheCaptureInProgress(false);
    return result;
  }
  callbacks.storeRenderState(layoutState);
  auto &[buffer, state] = **received;
  viewer2d::AttachPhysicalMapping(*request.view, state);
  callbacks.completeCapture(std::move(buffer), state,
      request.capturePanel->GetBottomSymbolCacheSnapshot(),
      fallbackViewportWidth, fallbackViewportHeight, request.contentHash,
      request.viewRenderVersion);
  result.captureScheduled = true;
  return result;
}

} // namespace gui::layoutcapture
