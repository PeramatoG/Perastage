#pragma once

#include "viewer3d_types.h"

class ISelectionContext;

namespace viewer2d {

struct ViewFitResult {
  float offsetXPixels = 0.0f;
  float offsetYPixels = 0.0f;
  float zoom = 1.0f;
};

bool ComputeViewFit(const ISelectionContext &selectionContext, Viewer2DView view,
                    int viewportWidth, int viewportHeight,
                    ViewFitResult &result,
                    const Viewer3DBoundingBox *dimensionBounds = nullptr, bool dimensionsOnly = false);

bool ComputeViewFitForBounds(const Viewer3DBoundingBox &bounds,
                             Viewer2DView view, int viewportWidth,
                             int viewportHeight, ViewFitResult &result);

} // namespace viewer2d
