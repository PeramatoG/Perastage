#pragma once
#include "LayoutContent.h"
#include "organization/scene_access_visibility.h"

class MvrScene;
namespace layouts {
std::unordered_set<std::string> ResolveContentLayers(
    const MvrScene &scene, const LayoutContentFilter &filter);
perastage::scene_access::VisibilitySnapshot ResolveContent(
    const MvrScene &scene, const LayoutContentFilter &filter);
}
