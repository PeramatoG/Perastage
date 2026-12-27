// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "runtime_storage.h"
#include <string>

namespace gui::file_drop {
// Replace the source path only after successful snapshot validation.
runtime_storage::SceneResourceLeasePtr StageModel(std::string &path);
} // namespace gui::file_drop
