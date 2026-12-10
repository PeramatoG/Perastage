// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <string>

class ConfigManager;
class wxWindow;

namespace gui {
void InspectOrEditVideoDevice(wxWindow &owner, ConfigManager &config, const std::string &uuid);
} // namespace gui
