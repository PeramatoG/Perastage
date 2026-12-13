#pragma once

class Viewer3DCamera;
class ISelectionContext;
struct Viewer3DBoundingBox;

namespace viewer3d {

bool FrameSceneInCamera(const ISelectionContext &selectionContext, int viewportWidth,
                        int viewportHeight, Viewer3DCamera &camera,
                    const Viewer3DBoundingBox *dimensionBounds = nullptr, bool dimensionsOnly = false);

} // namespace viewer3d
