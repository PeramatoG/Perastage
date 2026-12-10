// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvr_video_device.h"

#include <functional>

class MvrScene;
namespace tinyxml2 { class XMLElement; }

namespace mvr {
// Rejects payloads whose authoritative fields cannot be safely projected.
std::optional<MvrVideoDevice> ReadEditableVideoDevice(
    tinyxml2::XMLElement &node, const std::string &uuid, MvrScene &scene,
    const std::function<std::string(const std::string &)> &remap);
} // namespace mvr
