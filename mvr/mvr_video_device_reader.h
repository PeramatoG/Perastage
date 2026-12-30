// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvr_video_device.h"

#include <functional>

struct MvrImportResult;
namespace tinyxml2 { class XMLElement; }

namespace mvr {
// Recover screen fields independently before projecting the editable device.
std::optional<MvrVideoDevice> ReadEditableVideoDevice(
    tinyxml2::XMLElement &node, const std::string &uuid, MvrImportResult &result,
    const std::function<std::string(const std::string &)> &remap);
} // namespace mvr
