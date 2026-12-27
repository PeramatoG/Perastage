// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_properties_provider.h"

class ConfigManager;

namespace gui::sceneproperties {
bool EditScreenSize(ConfigManager &config, perastage::scene_identity::ObjectReference target,
    int axis, double display, DisplayUnits units, const std::function<bool()> &contextCurrent);

// No result indicates a field owned by another edit route.
std::optional<bool> EditObjectValue(wxWindow &parent, ConfigManager &config,
    perastage::scene_identity::ObjectReference target,
    const perastage::object_properties::Field &field, const properties::Value &value,
    DisplayUnits units, const std::function<bool()> &contextCurrent);
} // namespace gui::sceneproperties
