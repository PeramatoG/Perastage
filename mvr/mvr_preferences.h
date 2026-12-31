/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include "configmanager.h"
#include "mvr_export_options.h"
#include "mvr_import_types.h"

#include <optional>
#include <string>

namespace mvr::preferences {
inline constexpr auto kCompleteIds = "mvr_complete_fixture_ids";
inline constexpr auto kNormalizeIds = "mvr_normalize_fixture_ids";

template <class Store>
inline MvrImportOptions LoadImportOptions(const Store &store) {
  MvrImportOptions options;
  options.completeFixtureIds = store.GetValue(kCompleteIds) != "0";
  options.normalizeFixtureIdConflicts = store.GetValue(kNormalizeIds) == "1";
  return options;
}


// GUI window policy only; headless resolution does not consume this setting.
constexpr const char *kAutoCloseGdtfDownloadWindowKey =
    "mvr_auto_close_gdtf_download_window";

template <typename Store>
inline bool AutoCloseGdtfDownloadWindow(const Store &config) {
  return config.GetValue(kAutoCloseGdtfDownloadWindowKey) == "1";
}

template <typename Store>
inline void SaveAutoCloseGdtfDownloadWindow(Store &config, bool enabled) {
  config.SetValue(kAutoCloseGdtfDownloadWindowKey, enabled ? "1" : "0");
}

constexpr const char *kTrussGeometryExportModeKey = "mvr_truss_geometry_export_mode";
constexpr const char *kTrussGeometryExportModeStandardValue = "standard";
constexpr const char *kTrussGeometryExportModeDirectGeometry3DValue = "direct_geometry3d_for_truss_symbols";

// Converts a persisted config value into a truss geometry export mode.
inline MvrTrussGeometryExportMode ParseTrussGeometryExportMode(const std::optional<std::string> &value) {
  if (value && *value == kTrussGeometryExportModeDirectGeometry3DValue)
    return MvrTrussGeometryExportMode::DirectGeometry3DForTrussSymbols;
  return MvrTrussGeometryExportMode::Standard;
}

// Converts a truss geometry export mode into a stable persisted config value.
inline const char *SerializeTrussGeometryExportMode(MvrTrussGeometryExportMode mode) {
  switch (mode) {
  case MvrTrussGeometryExportMode::DirectGeometry3DForTrussSymbols:
    return kTrussGeometryExportModeDirectGeometry3DValue;
  case MvrTrussGeometryExportMode::Standard:
  default:
    return kTrussGeometryExportModeStandardValue;
  }
}

// Loads the preferred representation for an explicitly requested alternate export.
// Normal output uses CanonicalMvrExportOptions(), independent of these preferences.
template <typename Store>
inline MvrExportOptions LoadExportOptions(const Store &config) {
  MvrExportOptions options;
  options.trussGeometryExportMode = ParseTrussGeometryExportMode(config.GetValue(kTrussGeometryExportModeKey));
  return options;
}

// Saves MVR export options to the existing user preference store.
template <typename Store>
inline void SaveExportOptions(Store &config, const MvrExportOptions &options) {
  config.SetValue(kTrussGeometryExportModeKey, SerializeTrussGeometryExportMode(options.trussGeometryExportMode));
}

} // namespace mvr::preferences
