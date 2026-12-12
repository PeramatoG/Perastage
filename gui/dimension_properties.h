// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "properties_panel.h"
#include "dimensions/DimensionFields.h"
#include "dimensions/LinearDimension.h"
#include <span>

class ConfigManager;

namespace gui::dimension_properties {
using namespace dimensions::fields;
properties::Sheet Read(const ConfigManager &config, std::span<const std::string> ids);
wxString CellText(const ConfigManager &config, const dimensions::LinearDimension &d, int field);
double SortNumber(const dimensions::LinearDimension &d, int field);
bool Apply(ConfigManager &config, std::span<const std::string> ids, int field,
           const properties::Value &value);
} // namespace gui::dimension_properties
