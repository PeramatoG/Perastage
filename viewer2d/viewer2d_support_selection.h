#pragma once
#include "projected_selection.h"

#include "mvrscene.h"
#include "organization/scene_access_visibility.h"
#include <string>
#include <unordered_set>
#include <vector>
#include <wx/gdicmn.h>
#include <wx/string.h>

namespace Viewer2DSupportSelection {

bool FindSupportAtScreenPoint(int mouseX, int mouseY, int viewportHeight,
                            const MvrScene &scene,
                            const std::unordered_set<std::string> &hiddenLayers,
                            std::string &outUuid, wxPoint &outScreenPos,
                            wxString &outLabel,
                            const perastage::scene_access::VisibilitySnapshot &visibility = {});

std::vector<selection::ProjectedHit>
GetSupportsInScreenRect(int x1, int y1, int x2, int y2, int viewportWidth,
                      int viewportHeight, const MvrScene &scene,
                      const std::unordered_set<std::string> &hiddenLayers,
                      const perastage::scene_access::VisibilitySnapshot &visibility = {});

} // namespace Viewer2DSupportSelection
