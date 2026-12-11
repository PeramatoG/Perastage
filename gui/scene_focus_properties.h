// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <string>

namespace perastage::focus { struct Pose; }
namespace gui::properties { struct Sheet; }

namespace gui::sceneproperties {
void AppendFocusPose(properties::Sheet &sheet, const perastage::focus::Pose &pose,
                     const std::string &targetUuid);
}
