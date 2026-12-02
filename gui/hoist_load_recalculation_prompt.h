#pragma once

#include "organization/position_identity.h"

#include <string>
#include <unordered_set>

class ConfigManager;
class wxWindow;

namespace HoistLoadRecalculationPrompt {

using perastage::organization::PositionKeys;
bool PromptAndApply(ConfigManager &cfg, wxWindow *parent, const PositionKeys &positions,
                    bool reloadSupportTable = true);

} // namespace HoistLoadRecalculationPrompt
