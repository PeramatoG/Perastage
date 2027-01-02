/* This file is part of Perastage. */
#pragma once
#include <string>

namespace dmx_patch {
// Width for the primary-only automatic planner. Negative means unsafe.
int AutomaticWidth(const std::string &path, const std::string &mode);
}
