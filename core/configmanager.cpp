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
#include "dimensions/DimensionDocument.h"
#include "dimensions/LinearDimension.h"
#include "layer_identity.h"
#include "configmanager.h"
#include "selection_update.h"
#include "object_properties_preferences.h"
#include "organization/scene_access_persistence.h"
#include "rigging_extra_weight_settings.h"
#include "layoutviewpresets.h"
#include "preference_draft.h"
#include "model_detail_policy.h"
#include "symbols/project_fixture_symbol_migration.h"
#include "projectutils.h"
#include "tables/table_presentation_settings.h"
#include "json.hpp"
#include "LayoutManager.h"
#include "LayoutImageResourceRegistry.h"
#include "logger.h"
#include "magnet_snap.h"
#include "mvrexporter.h"
#include "mvrimporter.h"
#include "project_fixture_identity.h"
#include "project_recovery.h"
#include "apppaths.h"
#include "filesystem_path_utils.h"
#include "fixture_power_project_metadata.h"
#include "selection_movement_settings.h"
#include "focus/focus_preferences.h"
#include "uuidutils.h"
#include "user_navigation_preferences.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <charconv>
#include <sstream>
#include <string_view>
#include <cctype>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <utility>
#include <wx/stdpaths.h>


namespace {
constexpr const char *kHiddenLayersConfigKey = "view_hidden_layers";
constexpr const char *kCurrentLayerConfigKey = "view_current_layer_uuid";
constexpr const char *kSceneNavigatorTabKey = "ui_scene_navigator_tab";

struct RestoredUserPreference {
  const char *key = nullptr;
  std::optional<std::string> value;
};

// Captures user-level interaction preferences before project config loading.
std::vector<RestoredUserPreference> CaptureUserInteractionPreferences(
    const ConfigManager &config) {
  return {
      {"ui_dmx_patch_visible", config.GetValue("ui_dmx_patch_visible")},
      {"ui_dmx_patch_height", config.GetValue("ui_dmx_patch_height")},
      {"ui_position_tool_compact_height", config.GetValue("ui_position_tool_compact_height")},
      {"ui_position_tool_sidebar_initialized", config.GetValue("ui_position_tool_sidebar_initialized")},
      {"ui_layout_mode_perspective", config.GetValue("ui_layout_mode_perspective")},
      {"viewer2d_invert_pan_vertical", config.GetValue("viewer2d_invert_pan_vertical")},
      {"ui_mcp_client", config.GetValue("ui_mcp_client")},
      {"ui_recent_files", config.GetValue("ui_recent_files")},
      {"ui_layout_properties_visible", config.GetValue("ui_layout_properties_visible")},
      {object_properties_preferences::kVisible, config.GetValue(object_properties_preferences::kVisible)},
      {object_properties_preferences::kPaneLayout, config.GetValue(object_properties_preferences::kPaneLayout)},
      {object_properties_preferences::kCollapsed, config.GetValue(object_properties_preferences::kCollapsed)},
      {kSceneNavigatorTabKey, config.GetValue(kSceneNavigatorTabKey)},
      {"ui_alignment_inline_toolbar", config.GetValue("ui_alignment_inline_toolbar")},
      {magnet_snap::kMagnetEnabledConfigKey,
       config.GetValue(magnet_snap::kMagnetEnabledConfigKey)},
      {selection_movement_settings::kAxisConstrainedMovementConfigKey,
       config.GetValue(
           selection_movement_settings::kAxisConstrainedMovementConfigKey)},
      {selection_movement_settings::kLeftDragSelectionMovementConfigKey,
       config.GetValue(
           selection_movement_settings::kLeftDragSelectionMovementConfigKey)},
      {selection_movement_settings::kLocalTransformSpaceConfigKey,
       config.GetValue(
           selection_movement_settings::kLocalTransformSpaceConfigKey)},
      {user_navigation_preferences::kVerticalOrbitInversionConfigKey.data(),
       config.GetValue(std::string(
           user_navigation_preferences::kVerticalOrbitInversionConfigKey))},
      {user_navigation_preferences::kHorizontalOrbitInversionConfigKey.data(),
       config.GetValue(std::string(
           user_navigation_preferences::kHorizontalOrbitInversionConfigKey))},
      {model_detail::kDetailConfigKey, config.GetValue(model_detail::kDetailConfigKey)},
      {model_detail::kMovingProxyConfigKey, config.GetValue(model_detail::kMovingProxyConfigKey)},
      {"cache_limit_mib", config.GetValue("cache_limit_mib")},
      {"cache_limit_policy", config.GetValue("cache_limit_policy")},
      {"cache_limit_warnings", config.GetValue("cache_limit_warnings")},
      {"gdtf_match_revision", config.GetValue("gdtf_match_revision")},
      {"gdtf_match_acceptance", config.GetValue("gdtf_match_acceptance")},
      {"gdtf_match_review", config.GetValue("gdtf_match_review")},
      {"gdtf_match_detail", config.GetValue("gdtf_match_detail")},
      {"gdtf_match_infer", config.GetValue("gdtf_match_infer")},
      {"gdtf_match_preselect", config.GetValue("gdtf_match_preselect")},
      {"gdtf_match_refresh", config.GetValue("gdtf_match_refresh")},
      {"gdtf_match_remember", config.GetValue("gdtf_match_remember")},
      {"gdtf_mutation_policy", config.GetValue("gdtf_mutation_policy")}};
}

// Restores user-level interaction preferences after project config loading.
void RestoreUserInteractionPreferences(
    ConfigManager &config,
    const std::vector<RestoredUserPreference> &preferences) {
  for (const auto &preference : preferences) {
    if (!preference.key)
      continue;
    if (preference.value)
      config.SetValue(preference.key, *preference.value);
    else
      config.RemoveKey(preference.key);
  }
}
constexpr const char *kHiddenFixtureTypesConfigKey = "view_hidden_fixture_types";
constexpr const char *kLayoutsConfigKey = "layouts_collection";

std::string SerializeHiddenLayerChecks(
    const std::unordered_set<std::string> &hiddenLayers) {
  std::vector<std::string> sorted(hiddenLayers.begin(), hiddenLayers.end());
  std::sort(sorted.begin(), sorted.end());
  return nlohmann::json(sorted).dump();
}

// Logs fixture metadata normalization performed at a project persistence boundary.
void LogFixtureMetadataNormalization(
    const char *operation,
    const project_identity::FixtureMetadataNormalizationResult &result) {
  if (!result.changed)
    return;
  std::ostringstream message;
  message << operation << " fixture metadata normalization: migrated "
          << result.migratedCount << ", collisions " << result.collisionCount
          << ", stale entries removed " << result.staleCount;
  Logger::Instance().Log(result.collisionCount > 0 || result.staleCount > 0
                             ? Logger::Level::Warn
                             : Logger::Level::Info,
                         message.str());
}

std::unordered_set<std::string>
DeserializeHiddenLayerChecks(const std::optional<std::string> &serialized) {
  std::unordered_set<std::string> hiddenLayers;
  if (!serialized || serialized->empty())
    return hiddenLayers;

  nlohmann::json parsed = nlohmann::json::parse(*serialized, nullptr, false);
  if (!parsed.is_array())
    return hiddenLayers;

  for (const auto &entry : parsed) {
    if (entry.is_string())
      hiddenLayers.insert(entry.get<std::string>());
  }
  return hiddenLayers;
}

std::string SerializeStringSet(const std::unordered_set<std::string> &values) {
  std::vector<std::string> sorted(values.begin(), values.end());
  std::sort(sorted.begin(), sorted.end());
  return nlohmann::json(sorted).dump();
}

std::unordered_set<std::string>
DeserializeStringSet(const std::optional<std::string> &serialized) {
  std::unordered_set<std::string> values;
  if (!serialized || serialized->empty())
    return values;

  nlohmann::json parsed = nlohmann::json::parse(*serialized, nullptr, false);
  if (!parsed.is_array())
    return values;

  for (const auto &entry : parsed) {
    if (entry.is_string())
      values.insert(entry.get<std::string>());
  }
  return values;
}
} // namespace

ConfigManager::RevisionGuard::RevisionGuard(ConfigManager &cfg)
    : cfg(cfg), previous(cfg.suppressRevision) {
  cfg.suppressRevision = true;
}

ConfigManager::RevisionGuard::~RevisionGuard() {
  cfg.suppressRevision = previous;
}

ConfigManager::ConfigManager() {
  RevisionGuard guard(*this);
  RegisterVariable("camera_yaw", "float", 0.0f, -180.0f, 180.0f);
  RegisterVariable("camera_pitch", "float", 20.0f, -89.0f, 89.0f);
  RegisterVariable("camera_distance", "float", 30.0f, 0.5f, 500.0f);
  RegisterVariable("camera_target_x", "float", 0.0f, -1000.0f, 1000.0f);
  RegisterVariable("camera_target_y", "float", 0.0f, -1000.0f, 1000.0f);
  RegisterVariable("camera_target_z", "float", 0.0f, -1000.0f, 1000.0f);
  RegisterVariable("rider_lx1_height", "float", 10.0f, 0.0f, 100.0f);
  RegisterVariable("rider_lx2_height", "float", 9.5f, 0.0f, 100.0f);
  RegisterVariable("rider_lx3_height", "float", 9.0f, 0.0f, 100.0f);
  RegisterVariable("rider_lx4_height", "float", 8.5f, 0.0f, 100.0f);
  RegisterVariable("rider_lx5_height", "float", 9.0f, 0.0f, 100.0f);
  RegisterVariable("rider_lx6_height", "float", 8.5f, 0.0f, 100.0f);
  RegisterVariable("rider_lx1_pos", "float", -2.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx2_pos", "float", 2.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx3_pos", "float", 4.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx4_pos", "float", 6.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx5_pos", "float", 8.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx6_pos", "float", 10.0f, -100.0f, 100.0f);
  RegisterVariable("rider_lx1_margin", "float", 0.2f, 0.0f, 10.0f);
  RegisterVariable("rider_lx2_margin", "float", 0.2f, 0.0f, 10.0f);
  RegisterVariable("rider_lx3_margin", "float", 0.2f, 0.0f, 10.0f);
  RegisterVariable("rider_lx4_margin", "float", 0.2f, 0.0f, 10.0f);
  RegisterVariable("rider_lx5_margin", "float", 0.2f, 0.0f, 10.0f);
  RegisterVariable("rider_lx6_margin", "float", 0.2f, 0.0f, 10.0f);
  // Grid rendering options
  RegisterVariable("grid_show", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("grid_style", "float", 0.0f, 0.0f, 2.0f);
  RegisterVariable("grid_color_r", "float", 0.35f, 0.0f, 1.0f);
  RegisterVariable("grid_color_g", "float", 0.35f, 0.0f, 1.0f);
  RegisterVariable("grid_color_b", "float", 0.35f, 0.0f, 1.0f);
  RegisterVariable("grid_draw_above", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("grid_spacing_m", "float", 1.0f, 0.01f, 1000.0f,
                   {"grid_size_m"});
  RegisterVariable("ruler_show", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_tick_small_m", "float", 0.1f, 0.01f, 10.0f);
  RegisterVariable("ruler_tick_large_m", "float", 0.2f, 0.01f, 10.0f);
  RegisterVariable("ruler_axis_x_position", "float", 0.0f, -100.0f, 100.0f);
  RegisterVariable("ruler_axis_y_position", "float", 0.0f, -100.0f, 100.0f);
  RegisterVariable("ruler_axis_z_position", "float", 0.0f, -100.0f, 100.0f);
  RegisterVariable("ruler_axis_x_color_r", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_x_color_g", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_x_color_b", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_y_color_r", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_y_color_g", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_y_color_b", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_z_color_r", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_z_color_g", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("ruler_axis_z_color_b", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("print_include_grid", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("print_viewer2d_page_size", "float", 0.0f, 0.0f, 1.0f,
                   {"print_plan_page_size", "print_page_size"});
  RegisterVariable("print_viewer2d_landscape", "float", 0.0f, 0.0f, 1.0f,
                   {"print_plan_landscape", "print_landscape"});
  RegisterVariable("print_use_simplified_footprints", "float", 1.0f, 0.0f,
                   1.0f, {"use_simplified_footprints"});
  RegisterVariable("label_show_name", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_id", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_dmx", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_name_top", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_name_front", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_name_side", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_id_top", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_id_front", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_id_side", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_dmx_top", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_dmx_front", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_show_dmx_side", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("label_font_size_name", "float", 3.0f, 1.0f, 5.0f);
  RegisterVariable("label_font_size_id", "float", 2.0f, 1.0f, 5.0f);
  RegisterVariable("label_font_size_dmx", "float", 4.0f, 1.0f, 5.0f);
  RegisterVariable("label_offset_distance_top", "float", 0.5f, 0.0f, 1.0f);
  RegisterVariable("label_offset_angle_top", "float", 180.0f, 0.0f, 360.0f);
  RegisterVariable("label_offset_distance_front", "float", 0.5f, 0.0f, 1.0f);
  RegisterVariable("label_offset_angle_front", "float", 180.0f, 0.0f, 360.0f);
  RegisterVariable("label_offset_distance_side", "float", 0.5f, 0.0f, 1.0f);
  RegisterVariable("label_offset_angle_side", "float", 180.0f, 0.0f, 360.0f);
  RegisterVariable("view2d_offset_x", "float", 0.0f, -1000000.0f, 1000000.0f);
  RegisterVariable("view2d_offset_y", "float", 0.0f, -1000000.0f, 1000000.0f);
  RegisterVariable("view2d_zoom", "float", 1.0f, 0.1f, 100.0f);
  RegisterVariable("view2d_render_mode", "float", 2.0f, 0.0f, 4.0f);
  RegisterVariable("view2d_view", "float", 0.0f, 0.0f, 2.0f);
  RegisterVariable("view2d_dark_mode", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("view2d_top_fixtures_inverted", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("viewer3d_aa_quality", "float", 1.0f, 0.0f, 2.0f);
  RegisterVariable("viewer3d_adaptive_line_profile", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("viewer3d_skip_labels_when_moving", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("viewer3d_skip_outlines_when_moving", "float", 1.0f,
                   0.0f, 1.0f);
  RegisterVariable("viewer3d_skip_capture_when_moving", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("viewer3d_fast_interaction_mode", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("viewer3d_pick_use_id_buffer", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("viewer3d_pick_confirm_depth_ambiguous", "float", 0.0f,
                   0.0f, 1.0f);
  RegisterVariable("viewer3d_ambient_occlusion", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("viewer3d_ambient_occlusion_strength", "float", 1.0f,
                   0.0f, 1.0f);
  RegisterVariable("render_culling_enabled", "float", 1.0f, 0.0f, 1.0f);
  RegisterVariable("render_culling_min_pixels_3d", "float", 2.0f, 0.0f,
                   64.0f);
  RegisterVariable("render_culling_min_pixels_2d", "float", 1.0f, 0.0f,
                   64.0f);
  RegisterVariable("mvr_import_detailed_log", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("mvr_truss_geometry_authority", "float", 0.0f, 0.0f, 1.0f);
  RegisterVariable("label_optimizations_enabled", "float", 1.0f, 0.0f,
                   1.0f);
  RegisterVariable("label_max_fixtures", "float", 250.0f, 0.0f, 5000.0f);
  RegisterVariable("label_max_trusses", "float", 150.0f, 0.0f, 5000.0f);
  RegisterVariable("label_max_objects", "float", 150.0f, 0.0f, 5000.0f);
  LoadUserConfig();
  if (!HasKey("ui_distance_unit_system"))
    SetValue("ui_distance_unit_system", "metric");
  if (!HasKey("ui_weight_unit_system"))
    SetValue("ui_weight_unit_system", "metric");
  if (!HasKey("rider_autopatch"))
    SetValue("rider_autopatch", "1");
  if (!HasKey("rider_layer_mode"))
    SetValue("rider_layer_mode", "position");
  if (!HasKey("viewer3d_render_style"))
    SetValue("viewer3d_render_style", "standard");
  if (!HasKey("gdtf_mutation_policy"))
    SetValue("gdtf_mutation_policy", "complete_and_improve");
  if (!HasKey("fixture_print_columns"))
    SetFixturePrintColumns({"position", "id", "type"});
  if (!HasKey("truss_print_columns"))
    SetTrussPrintColumns({"position", "type", "length"});
  if (!HasKey("support_print_columns"))
    SetSupportPrintColumns({"position", "type", "height"});
  if (!HasKey("sceneobject_print_columns"))
    SetSceneObjectPrintColumns({"position", "name", "type"});
  ApplyDefaults();
  layouts::LayoutManager::Get().LoadFromConfig(*this);
  layerdomain::EnsureDefaultLayer(projectSession.GetScene());
  layerVisibilityState.SetCurrentLayer(layerdomain::DefaultLayerUuid());
}

ConfigManager &ConfigManager::Get() {
  static ConfigManager instance;
  return instance;
}

// -- Config key-value access --

void ConfigManager::SetValue(const std::string &key, const std::string &value) {
  auto prev = preferencesStore.GetValue(key);
  preferencesStore.SetValue(key, value);
  auto next = preferencesStore.GetValue(key);
  if (prev == next || key.starts_with("gdtf_match_") || key == perastage::tables::kPresentationPreferenceKey ||
      key == kSceneNavigatorTabKey || key == dimensions::kShowIn3DKey ||
      object_properties_preferences::IsPersonal(key))
    return;
  if (perastage::focus::IsPersonal(key)) {
    if (key != perastage::focus::kLines && !suppressRevision)
      projectSession.InvalidateRenderState();
    NotifyChange(Change::Preferences);
    return;
  }
  NotifyChange(Change::Preferences);
  if (!suppressRevision && !ScopedPreferenceDraft::Owns(this, key))
    projectSession.Touch();
}

std::optional<std::string>
ConfigManager::GetValue(const std::string &key) const {
  return preferencesStore.GetValue(key);
}

bool ConfigManager::HasKey(const std::string &key) const {
  return preferencesStore.HasKey(key);
}

void ConfigManager::RemoveKey(const std::string &key) {
  const bool had = preferencesStore.HasKey(key);
  preferencesStore.RemoveKey(key);
  if (had && perastage::focus::IsPersonal(key)) {
    if (key != perastage::focus::kLines && !suppressRevision)
      projectSession.InvalidateRenderState();
    NotifyChange(Change::Preferences);
    return;
  }
  if (had && key != perastage::tables::kPresentationPreferenceKey && key != kSceneNavigatorTabKey &&
      !object_properties_preferences::IsPersonal(key) &&
      !suppressRevision && !ScopedPreferenceDraft::Owns(this, key))
    projectSession.Touch();
}

void ConfigManager::ClearValues() {
  preferencesStore.ClearValues();
  if (!suppressRevision)
    projectSession.Touch();
}

void ConfigManager::RegisterVariable(const std::string &name,
                                     const std::string &type, float defVal,
                                     float minVal, float maxVal,
                                     std::vector<std::string> legacyNames) {
  preferencesStore.RegisterVariable(name, type, defVal, minVal, maxVal,
                                    std::move(legacyNames));
}

float ConfigManager::GetFloat(const std::string &name) const {
  return preferencesStore.GetFloat(name);
}

void ConfigManager::SetFloat(const std::string &name, float v) {
  auto prev = preferencesStore.GetValue(name);
  preferencesStore.SetFloat(name, v);
  if (suppressRevision || ScopedPreferenceDraft::Owns(this, name) ||
      prev == preferencesStore.GetValue(name))
    return;
  // Keep the serialized viewport preferences and project dirty tracking without
  // invalidating scene resources or bounds.
  if (name == "view2d_offset_x" || name == "view2d_offset_y" ||
      name == "view2d_zoom" || name == "view2d_view" ||
      name == "view2d_render_mode")
    projectSession.TouchPresentation();
  else
    projectSession.Touch();
}

void ConfigManager::ApplyDefaults() { preferencesStore.ApplyDefaults(); }

std::vector<std::string> ConfigManager::GetFixturePrintColumns() const {
  return preferencesStore.GetFixturePrintColumns();
}

void ConfigManager::SetFixturePrintColumns(
    const std::vector<std::string> &cols) {
  preferencesStore.SetFixturePrintColumns(cols);
  if (!suppressRevision)
    projectSession.Touch();
}

std::vector<std::string> ConfigManager::GetTrussPrintColumns() const {
  return preferencesStore.GetTrussPrintColumns();
}

void ConfigManager::SetTrussPrintColumns(const std::vector<std::string> &cols) {
  preferencesStore.SetTrussPrintColumns(cols);
  if (!suppressRevision)
    projectSession.Touch();
}

std::vector<std::string> ConfigManager::GetSupportPrintColumns() const {
  return preferencesStore.GetSupportPrintColumns();
}

void ConfigManager::SetSupportPrintColumns(
    const std::vector<std::string> &cols) {
  preferencesStore.SetSupportPrintColumns(cols);
  if (!suppressRevision)
    projectSession.Touch();
}

std::vector<std::string> ConfigManager::GetSceneObjectPrintColumns() const {
  return preferencesStore.GetSceneObjectPrintColumns();
}

void ConfigManager::SetSceneObjectPrintColumns(
    const std::vector<std::string> &cols) {
  preferencesStore.SetSceneObjectPrintColumns(cols);
  if (!suppressRevision)
    projectSession.Touch();
}

std::unordered_set<std::string> ConfigManager::GetHiddenLayers() const {
  return layerdomain::ResolveLayerStateReferences(
      GetScene(), layerVisibilityState.GetHiddenLayers());
}

void ConfigManager::SetHiddenLayers(
    const std::unordered_set<std::string> &layers) {
  auto resolved = layerdomain::ResolveLayerStateReferences(GetScene(), layers);
  if (resolved != layerVisibilityState.GetHiddenLayers()) {
    layerVisibilityState.SetHiddenLayers(resolved);
    ++accessRevision;
  }
}

bool ConfigManager::IsLayerVisible(const std::string &layer) const {
  const auto uuid = layerdomain::ResolveLayerReference(GetScene(), layer);
  return GetHiddenLayers().count(uuid.empty() ? layer : uuid) == 0;
}

std::unordered_set<std::string> ConfigManager::GetHiddenFixtureTypes() const {
  return DeserializeStringSet(GetValue(kHiddenFixtureTypesConfigKey));
}

void ConfigManager::SetHiddenFixtureTypes(
    const std::unordered_set<std::string> &types) {
  SetValue(kHiddenFixtureTypesConfigKey, SerializeStringSet(types));
}

bool ConfigManager::IsFixtureTypeVisible(
    const std::string &fixtureType) const {
  const auto hiddenFixtureTypes = GetHiddenFixtureTypes();
  return hiddenFixtureTypes.find(fixtureType) == hiddenFixtureTypes.end();
}

void ConfigManager::SetLayerColor(const std::string &layer,
                                  const std::string &color) {
  layerVisibilityState.SetLayerColor(projectSession.GetScene(), layer, color);
}

std::optional<std::string>
ConfigManager::GetLayerColor(const std::string &layer) const {
  return layerVisibilityState.GetLayerColor(projectSession.GetScene(), layer);
}

std::vector<std::string> ConfigManager::GetLayerNames() const {
  return layerVisibilityState.GetLayerNames(projectSession.GetScene());
}

const std::string &ConfigManager::GetCurrentLayer() const {
  static const auto fallback = layerdomain::DefaultLayerUuid();
  const auto &current = layerVisibilityState.GetCurrentLayer();
  return GetScene().layers.contains(current) ? current : fallback;
}

void ConfigManager::SetCurrentLayer(const std::string &name) {
  const auto uuid = layerdomain::ResolveLayerReference(GetScene(), name);
  layerVisibilityState.SetCurrentLayer(uuid.empty()
      ? layerdomain::EnsureDefaultLayer(GetScene()).uuid : uuid);
}

// -- Scene access --

// Returns the mutable scene owned by the active project session.
MvrScene &ConfigManager::GetScene() { return projectSession.GetScene(); }

// Returns the read-only scene owned by the active project session.
const MvrScene &ConfigManager::GetScene() const {
  return projectSession.GetScene();
}

const std::vector<std::string> &ConfigManager::GetSelectedFixtures() const {
  return selectionState.GetSelectedFixtures();
}

void ConfigManager::SetSelectedFixtures(const std::vector<std::string> &uuids) {
  if (selection_update::SetDirect(selectionState, dimensionSelection, GetSelectedFixtures(),
                                  uuids, &SelectionState::SetSelectedFixtures))
    NotifyChange(Change::Selection);
}

const std::vector<std::string> &ConfigManager::GetSelectedTrusses() const {
  return selectionState.GetSelectedTrusses();
}

void ConfigManager::SetSelectedTrusses(const std::vector<std::string> &uuids) {
  if (selection_update::SetDirect(selectionState, dimensionSelection, GetSelectedTrusses(),
                                  uuids, &SelectionState::SetSelectedTrusses))
    NotifyChange(Change::Selection);
}

const std::vector<std::string> &ConfigManager::GetSelectedSupports() const {
  return selectionState.GetSelectedSupports();
}

void ConfigManager::SetSelectedSupports(const std::vector<std::string> &uuids) {
  if (selection_update::SetDirect(selectionState, dimensionSelection, GetSelectedSupports(),
                                  uuids, &SelectionState::SetSelectedSupports))
    NotifyChange(Change::Selection);
}

const std::vector<std::string> &ConfigManager::GetSelectedSceneObjects() const {
  return selectionState.GetSelectedSceneObjects();
}

void ConfigManager::SetSelectedSceneObjects(
    const std::vector<std::string> &uuids) {
  if (selection_update::SetDirect(selectionState, dimensionSelection, GetSelectedSceneObjects(),
                                  uuids, &SelectionState::SetSelectedSceneObjects))
    NotifyChange(Change::Selection);
}

const std::vector<std::string> &ConfigManager::GetSelectedGroupObjects() const {
  return selectionState.GetSelectedGroupObjects();
}

void ConfigManager::SetSelectedGroupObjects(const std::vector<std::string> &uuids) {
  const bool hadDimensions = !dimensionSelection.empty();
  dimensionSelection.clear();
  if (!hadDimensions && selectionState.GetSelectedGroupObjects() == uuids) return;
  selectionState.SetSelectedGroupObjects(uuids);
  NotifyChange(Change::Selection);
}

void ConfigManager::SetCommandSelection(const scene_grouping::ObjectSelection &selection) {
  selection_update::RetainCommandPrefixes(selectionState, selection);
  SetSceneSelection(selection);
}

// Shared synchronization replaces membership atomically without clearing direct groups.
void ConfigManager::SetSceneSelection(const scene_grouping::ObjectSelection &selection,
    const std::vector<scene_grouping::SceneTransformTarget> &additions) {
  const bool hadDimensions = !dimensionSelection.empty();
  dimensionSelection.clear();
  const bool changed = GetSelectedFixtures() != selection.fixtures ||
      GetSelectedTrusses() != selection.trusses || GetSelectedSupports() != selection.supports ||
      GetSelectedSceneObjects() != selection.sceneObjects || GetSelectedGroupObjects() != selection.groupObjects;
  if (!changed && !hadDimensions) return;
  // Preserve interleaved gesture order before splitting into typed views.
  std::vector<scene_grouping::SceneTransformTarget> order;
  if (!additions.empty()) {
    order = selectionState.GetOrderedSelection();
    order.insert(order.end(), additions.begin(), additions.end());
  }
  selectionState.SetSelectedFixtures(selection.fixtures);
  selectionState.SetSelectedTrusses(selection.trusses);
  selectionState.SetSelectedSupports(selection.supports);
  selectionState.SetSelectedSceneObjects(selection.sceneObjects);
  selectionState.SetSelectedGroupObjects(selection.groupObjects);
  if (!order.empty()) selectionState.RestoreOrderedSelection(order);
  NotifyChange(Change::Selection);
}

// -- Persistence --

namespace {
void KeepPersonalPresentation(UserPreferencesStore &destination,
                                   const UserPreferencesStore &original) {
  auto preserve = [&](const char *key) {
    if (const auto value = original.GetValue(key))
      destination.SetValue(key, *value);
    else
      destination.RemoveKey(key);
  };
  preserve(perastage::tables::kPresentationPreferenceKey);
  preserve(kSceneNavigatorTabKey);
  preserve(dimensions::kShowIn3DKey);
  for (auto *key : perastage::focus::kPersonalKeys) preserve(key);
}
} // namespace

bool ConfigManager::LoadFromFile(const std::string &path) {
  RevisionGuard guard(*this);
  const auto previousPreferences = preferencesStore;
  bool ok = preferencesStore.LoadFromFile(path);
  if (!ok)
    return false;
  KeepPersonalPresentation(preferencesStore, previousPreferences);
  if (!layouts::LayoutManager::Get().LoadFromConfig(*this)) {
    preferencesStore = previousPreferences;
    return false;
  }
  return true;
}

// Loads project configuration directly from an owned in-memory payload.
bool ConfigManager::LoadFromBuffer(const std::vector<std::uint8_t> &bytes) {
  RevisionGuard guard(*this);
  const auto previousPreferences = preferencesStore;
  if (!preferencesStore.LoadFromBuffer(bytes))
    return false;
  KeepPersonalPresentation(preferencesStore, previousPreferences);
  if (!layouts::LayoutManager::Get().LoadFromConfig(*this)) {
    preferencesStore = previousPreferences;
    return false;
  }
  return true;
}

bool ConfigManager::SaveToFile(const std::string &path) const {
  auto projectPreferences = preferencesStore;
  projectPreferences.RemoveKey(perastage::tables::kPresentationPreferenceKey);
  projectPreferences.RemoveKey(kSceneNavigatorTabKey);
  for (auto *key : perastage::focus::kPersonalKeys) projectPreferences.RemoveKey(key);
  return projectPreferences.SaveToFile(path);
}

// Registers an optional provider for GUI-owned project archive resources.
void ConfigManager::SetProjectArchiveResourceProvider(
    ProjectArchiveResourceProvider provider) {
  projectArchiveResourceProvider = std::move(provider);
}

// Saves the current project state as a packaged archive with config, scene content, and used resources.
bool ConfigManager::SaveProject(const std::string &path) {
  CancelScenePreview();
  lastProjectSaveError.clear();
  lastProjectSaveFailure = {};
  lastProjectSaveOutcome = {};
  try {
    if (WriteProject(path, nullptr)) {
      if (lastProjectSaveOutcome.status == ProjectSaveStatus::Failed)
        lastProjectSaveOutcome.status = ProjectSaveStatus::Saved;
      openedRecoveryProject = false;
      return true;
    }
  } catch (const std::exception &error) {
    lastProjectSaveFailure = {ProjectSaveFailureKind::Unexpected, "SaveProject",
                              error.what(), {}};
  } catch (...) {
    lastProjectSaveFailure = {ProjectSaveFailureKind::Unexpected, "SaveProject",
                              "Unknown error during project save.", {}};
  }
  if (lastProjectSaveError.empty())
    lastProjectSaveError = lastProjectSaveFailure.stage + ": " +
                           lastProjectSaveFailure.detail;

  const auto canonicalFailure = lastProjectSaveFailure;
  const auto canonicalError = lastProjectSaveError;
  lastProjectSaveOutcome = {};
  const auto attemptRecovery = [&](const std::filesystem::path &directory,
                                   const std::filesystem::path &stem) {
    std::string recoveryPath;
    try {
      auto name = stem;
      name += "-" + GenerateUuid() + ".recovery.pstg";
      recoveryPath = PathUtils::PathToUtf8(std::filesystem::absolute(directory / name));
      lastProjectSaveFailure = {};
      lastProjectSaveError = canonicalError;
      if (WriteProject(recoveryPath, &path)) {
        lastProjectSaveOutcome = {ProjectSaveStatus::RecoverySaved, recoveryPath, {}};
        Logger::Instance().Log(Logger::Level::Warn, "Project recovery saved: " + recoveryPath);
        return true;
      }
      lastProjectSaveOutcome.recoveryError += recoveryPath + ": " +
          lastProjectSaveFailure.stage + " " + lastProjectSaveFailure.detail + "\n";
    } catch (const std::exception &error) {
      lastProjectSaveOutcome.recoveryError += recoveryPath + ": " + error.what() + "\n";
    } catch (...) {
      lastProjectSaveOutcome.recoveryError += "Unknown error during project recovery.\n";
    }
    return false;
  };
  try {
    const auto target = PathUtils::PathFromUtf8(path);
    if (!attemptRecovery(target.parent_path(), target.stem())) {
      const auto fallback = AppPaths::GetUserDataDir() / "recovery";
      const auto tempFallback = AppPaths::GetUserDataTempFallbackDir() / "recovery";
      if ((!AppPaths::EnsureDirectory(fallback) || !attemptRecovery(fallback, "project")) &&
          AppPaths::EnsureDirectory(tempFallback))
        attemptRecovery(tempFallback, "project");
    }
  } catch (const std::exception &error) {
    lastProjectSaveOutcome.recoveryError += error.what();
  }
  lastProjectSaveFailure = canonicalFailure;
  lastProjectSaveError = canonicalError;
  return false;
}

bool ConfigManager::WriteProject(const std::string &path,
                                 const std::string *recoveryIntendedPath) {
  auto beforePreferences = preferencesStore;
  auto beforeScene = GetScene();
  auto beforeSymbols = GetProjectFixtureSymbols();
  auto beforeResources = layouts::LayoutImageResourceRegistry::Get();
  auto beforeLayouts = layouts::LayoutManager::Get();
  const auto beforeDirty = CaptureDirtyState();
  struct Rollback {
    std::function<void()> restore;
    bool committed = false;
    ~Rollback() { if (!committed) restore(); }
  } rollback{[&] {
    preferencesStore = std::move(beforePreferences);
    GetScene() = std::move(beforeScene);
    GetProjectFixtureSymbols() = std::move(beforeSymbols);
    layouts::LayoutManager::Get() = std::move(beforeLayouts);
    layouts::LayoutImageResourceRegistry::Get() = std::move(beforeResources);
    RestoreDirtyState(beforeDirty);
  }};
  RevisionGuard preparationGuard(*this);
  if (!recoveryIntendedPath && !symbols::MaterializeLegacyFixtureSymbols(GetScene(),
          GetProjectFixtureSymbols(), ProjectUtils::GetDefaultLibraryPath("fixtures"),
          lastProjectSaveError)) {
    lastProjectSaveFailure = {ProjectSaveFailureKind::Resource, "MaterializeFixtureSymbols",
                              lastProjectSaveError, {}};
    return false;
  }
  layouts::LayoutManager::Get().PrepareImageResourcesForSave();
  layouts::LayoutManager::Get().SaveToConfig(*this);
  SetValue(kCurrentLayerConfigKey, GetCurrentLayer());
  SetValue(kHiddenLayersConfigKey,
           SerializeHiddenLayerChecks(GetHiddenLayers()));
  SetValue(kHiddenFixtureTypesConfigKey,
           SerializeStringSet(GetHiddenFixtureTypes()));
  std::vector<ProjectArchiveResource> recoveredAssets;
  bool ok = projectSession.SaveProject(
      path, [this, recoveryIntendedPath](std::vector<uint8_t> &configBytes) {
        UserPreferencesStore serializationSnapshot = preferencesStore;
        for (auto key : {"ui_layout_mode_perspective", "viewer2d_invert_pan_vertical",
                         "ui_mcp_client", "ui_recent_files", "ui_layout_properties_visible"})
          serializationSnapshot.RemoveKey(key);
        serializationSnapshot.RemoveKey(object_properties_preferences::kVisible);
        serializationSnapshot.RemoveKey(object_properties_preferences::kPaneLayout);
        serializationSnapshot.RemoveKey(object_properties_preferences::kCollapsed);
        serializationSnapshot.RemoveKey(kSceneNavigatorTabKey);
        serializationSnapshot.RemoveKey(dimensions::kShowIn3DKey);
        for (auto *key : perastage::focus::kPersonalKeys) serializationSnapshot.RemoveKey(key);
        serializationSnapshot.RemoveKey(perastage::tables::kPresentationPreferenceKey);
        if (auto perspective = serializationSnapshot.GetValue("layout_perspective"))
          serializationSnapshot.SetValue("layout_perspective",
                                         WithoutObjectPropertiesPane(WithoutLayoutPropertiesPane(std::move(*perspective))));
        serializationSnapshot.SetValue(fixture_power::kProjectKey, fixture_power::SerializeOverrides(GetScene()));
        if (!recoveryIntendedPath) {
          const auto normalization =
              project_identity::NormalizeFixtureLabelOverrides(
                  serializationSnapshot.GetValue(
                      project_identity::kFixtureLabelOverridesConfigKey),
                  project_identity::CollectRecoverableFixtureUuids(GetScene()));
          if (normalization.serializedOverrides) {
            serializationSnapshot.SetValue(
                project_identity::kFixtureLabelOverridesConfigKey,
                *normalization.serializedOverrides);
          } else {
            serializationSnapshot.RemoveKey(
                project_identity::kFixtureLabelOverridesConfigKey);
          }
          LogFixtureMetadataNormalization("Project save", normalization);
        }
        std::ostringstream configOut;
        if (!serializationSnapshot.SaveToStream(configOut))
          return false;
        const std::string serializedConfig = configOut.str();
        configBytes.assign(serializedConfig.begin(), serializedConfig.end());
        return true;
      },
      [this, recoveryIntendedPath, &recoveredAssets](std::vector<uint8_t> &sceneBytes) {
        if (recoveryIntendedPath) {
          project_recovery::Snapshot snapshot{*recoveryIntendedPath, CaptureDirtyState().revision,
                                              lastProjectSaveError, GetScene(), {}, {}};
          project_recovery::CollectAssets(snapshot, recoveredAssets);
          sceneBytes = project_recovery::Encode(snapshot);
          project_recovery::Snapshot decoded;
          std::string error;
          if (!project_recovery::Decode(sceneBytes, decoded, error)) {
            lastProjectSaveFailure = {ProjectSaveFailureKind::Serialization,
                                      "VerifyRecoveryScene", error, {}};
            return false;
          }
          return true;
        }
        const auto sceneExportStart = std::chrono::steady_clock::now();
        MvrExporter exporter;
        const bool exported =
            exporter.ExportToBuffer(sceneBytes, CanonicalMvrExportOptions());
        const auto sceneExportEnd = std::chrono::steady_clock::now();
        Logger::Instance().Log(
            Logger::Level::Info,
            "Project save scene serialization duration_ms=" +
                std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                   sceneExportEnd - sceneExportStart)
                                   .count()) +
                " scene_bytes=" + std::to_string(sceneBytes.size()));
        if (exported && std::ranges::any_of(exporter.GetExportDiagnostics(), [](const auto &finding) {
              return finding.code == MvrExportDiagnosticCode::TransformRepaired ||
                     finding.impact == MvrExportDiagnosticImpact::IdentityChanged ||
                     finding.impact == MvrExportDiagnosticImpact::DataSubstituted ||
                     finding.impact == MvrExportDiagnosticImpact::DataOmitted;
            }))
          lastProjectSaveOutcome.status = ProjectSaveStatus::SavedWithRepairs;
        if (!exported) {
          Logger::Instance().Log(Logger::Level::Error,
                                 "Project save scene MVR serialization failed.");
          lastProjectSaveFailure = {ProjectSaveFailureKind::Serialization, "SerializeScene",
                                    "Canonical MVR scene serialization failed.", {}};
          std::string findings;
          std::string firstAffectedEntry;
          auto failureKind = ProjectSaveFailureKind::MvrPreservation;
          for (const auto &diagnostic : exporter.GetExportDiagnostics()) {
            if (diagnostic.severity != MvrExportDiagnosticSeverity::Error) continue;
            if (firstAffectedEntry.empty())
              firstAffectedEntry = diagnostic.resourceName;
            auto kind = ProjectSaveFailureKind::Serialization;
            if (diagnostic.code == MvrExportDiagnosticCode::StandardDataPreservationBlocked)
              kind = ProjectSaveFailureKind::MvrPreservation;
            else if (diagnostic.code == MvrExportDiagnosticCode::ResourceMissing ||
                     diagnostic.code == MvrExportDiagnosticCode::TextureMissing ||
                     diagnostic.code == MvrExportDiagnosticCode::GdtfPatchFailed)
              kind = ProjectSaveFailureKind::Resource;
            else if (diagnostic.code == MvrExportDiagnosticCode::ArchiveIoFailed)
              kind = ProjectSaveFailureKind::ArchiveIo;
            if (kind != ProjectSaveFailureKind::MvrPreservation) failureKind = kind;
            findings += "Type: " + diagnostic.objectType + "\nUUID: " + diagnostic.objectIdentity +
                "\nField/resource: " + diagnostic.resourceName + "\n" + diagnostic.technicalDetail + "\n\n";
          }
          if (!findings.empty())
            lastProjectSaveFailure = {failureKind, "SerializeScene", findings,
                                      firstAffectedEntry};
        }
        return exported;
      },
      [this, recoveryIntendedPath, &recoveredAssets](
          const std::vector<std::uint8_t> &sceneBytes,
          std::vector<ProjectSession::ArchiveResource> &resources,
          std::string &errorMessage) {
        if (recoveryIntendedPath) {
          resources = std::move(recoveredAssets);
          for (const auto &entry : layouts::LayoutImageResourceRegistry::Get().UsedResources())
            resources.push_back({entry.archivePath, entry.bytes, true});
          return true;
        }
        project_cache::ValidationContext validationContext;
        validationContext.scenePackageFingerprint =
            project_cache::FingerprintBytes(sceneBytes.data(),
                                            sceneBytes.size());
        validationContext.scenePackageCovered = true;
        std::vector<project_cache::NamedPayloadFingerprint>
            renderingResourceFingerprints;
        for (const auto &entry :
             layouts::LayoutImageResourceRegistry::Get().UsedResources()) {
          resources.push_back({entry.archivePath, entry.bytes, true});
          renderingResourceFingerprints.push_back(
              {std::filesystem::path(entry.archivePath).generic_string(),
               project_cache::FingerprintBytes(entry.bytes.data(),
                                               entry.bytes.size())});
        }
        if (!GetProjectFixtureSymbols().AppendReferencedResourceFingerprints(
                GetScene(), renderingResourceFingerprints, errorMessage))
          return false;
        validationContext.packagedLayoutResourceFingerprint =
            project_cache::AggregateNamedPayloadFingerprints(
                std::move(renderingResourceFingerprints));
        validationContext.packagedLayoutResourcesCovered = true;
        if (projectArchiveResourceProvider) {
          try {
            auto providedResources =
                projectArchiveResourceProvider(validationContext);
            resources.insert(resources.end(),
                             std::make_move_iterator(providedResources.begin()),
                             std::make_move_iterator(providedResources.end()));
          } catch (const std::exception &exception) {
            Logger::Instance().Log(
                Logger::Level::Warn,
                std::string("Optional project resources skipped: ") +
                    exception.what());
          } catch (...) {
            Logger::Instance().Log(
                Logger::Level::Warn,
                "Optional project resources skipped: unknown error");
          }
        }
        return true;
      }, recoveryIntendedPath != nullptr);
  if (ok && !recoveryIntendedPath) {
    projectSession.GetFixtureSymbols().PruneUnreferenced(GetScene());
    projectSession.MarkSaved();
    rollback.committed = true;
  } else if (!ok) {
    if (lastProjectSaveFailure.kind == ProjectSaveFailureKind::None)
      lastProjectSaveFailure = projectSession.GetLastSaveFailure();
    lastProjectSaveError = lastProjectSaveFailure.stage + ": " + lastProjectSaveFailure.detail;
  }
  return ok;
}

// Returns the last user-facing project save failure summary.
const std::string &ConfigManager::GetLastProjectSaveError() const {
  return lastProjectSaveError;
}

// Loads a project package and restores project configuration and scene data.
bool ConfigManager::LoadProject(const std::string &path,
                                LoadProjectProgressCallback progressCallback) {
  CancelScenePreview();
  const MvrScene previousScene = GetScene();
  const UserPreferencesStore previousPreferences = preferencesStore;
  const auto previousSymbols = GetProjectFixtureSymbols();
  const auto previousDirtyState = CaptureDirtyState();
  const auto previousLayouts = layouts::LayoutManager::Get();
  const auto previousLayoutResources = layouts::LayoutImageResourceRegistry::Get();
  const bool hasUserView2dDarkMode = HasKey("view2d_dark_mode");
  const float userView2dDarkMode = GetFloat("view2d_dark_mode");
  const auto userInteractionPreferences =
      CaptureUserInteractionPreferences(*this);
  auto restoreUserPreferences = [this, hasUserView2dDarkMode,
                                 userView2dDarkMode,
                                 userInteractionPreferences]() {
    RevisionGuard guard(*this);
    if (hasUserView2dDarkMode)
      SetFloat("view2d_dark_mode", userView2dDarkMode);
    RestoreUserInteractionPreferences(*this, userInteractionPreferences);
  };

  bool recovered = false;
  bool ok = projectSession.LoadProject(
      path, [this](const ProjectSession::ProjectConfigPayload &config) {
        const bool loaded = LoadFromBuffer(config.bytes);
        if (!loaded) {
          std::cerr << "ConfigManager::LoadProject failed to load config.json from project package." << std::endl;
        }
        return loaded;
      },
      [this, progressCallback, &recovered](const ProjectSession::ProjectScenePayload &scene) {
        if (scene.logicalName == project_recovery::kSceneEntry) {
          std::vector<std::uint8_t> spill;
          if (!scene.IsMemoryBacked()) {
            std::ifstream input(PathUtils::PathFromUtf8(scene.spillPath), std::ios::binary);
            if (!input)
              return false;
            spill.assign(std::istreambuf_iterator<char>{input}, {});
          }
          project_recovery::Snapshot snapshot;
          std::string error;
          if (!project_recovery::Decode(scene.IsMemoryBacked() ? scene.bytes : spill,
                                        snapshot, error)) {
            Logger::Instance().Log(Logger::Level::Error, "Project recovery could not be opened: " + error);
            return false;
          }
          project_recovery::RebindAssets(snapshot, scene.resourceRoot);
          Logger::Instance().Log(Logger::Level::Warn,
              "Opened recovery for " + snapshot.intendedPath +
              ", revision " + std::to_string(snapshot.revision) + ": " + snapshot.saveFailure);
          GetScene() = std::move(snapshot.scene);
          recovered = true;
          return true;
        }
        MvrImportOptions options;
        options.promptConflicts = false;
        options.applyDictionary = false;
        options.preserveMvrGdtfReferences = true;
        options.allowDummyFallback = false;
        options.sourceKind = MvrImportSourceKind::ProjectRestore;
        const bool imported = scene.IsMemoryBacked()
            ? MvrImporter::ImportAndRegisterFromBuffer(
                  scene.bytes, options,
                  [progressCallback](const MvrImporter::ProgressState &state) {
                    if (!progressCallback)
                      return;
                    progressCallback("Scene import: " + state.stage,
                                     state.completed, state.total);
                  })
            : MvrImporter::ImportAndRegister(
                  scene.spillPath, options,
            [progressCallback](const MvrImporter::ProgressState &state) {
              if (!progressCallback)
                return;
              progressCallback("Scene import: " + state.stage, state.completed,
                               state.total);
            });
        if (!imported) {
          std::cerr << "ConfigManager::LoadProject failed to import scene.mvr (check previous MVR extraction/import log lines)." << std::endl;
        }
        return imported;
      },
      [progressCallback](const std::string &stage, int completed, int total) {
        if (!progressCallback)
          return;
        progressCallback(stage, completed, total);
      });

  if (ok) {
    openedRecoveryProject = recovered;
    ++sceneEpoch;
    dimensionSelection.clear();
    const auto annotationMetadata = GetValue(dimensions::kProjectKey);
    auto annotations = dimensions::Read(annotationMetadata);
    bool migrated = false;
    for (auto &annotation : annotations.records) {
      if (layerdomain::FindLayer(GetScene(), annotation.layerUuid)) continue;
      if (!annotation.layerUuid.empty())
        Logger::Instance().Log(Logger::Level::Warn, "A technical dimension referenced a missing layer. It was moved to No Layer.");
      annotation.layerUuid = layerdomain::DefaultLayerUuid();
      migrated = true;
    }
    if (migrated) preferencesStore.SetValue(dimensions::kProjectKey, dimensions::Write(annotations));
    if (!recovered) {
      fixture_power::RestoreOverrides(GetScene(), GetValue(fixture_power::kProjectKey).value_or("{}"));
      const auto normalization =
          project_identity::NormalizeFixtureLabelOverrides(
              GetValue(project_identity::kFixtureLabelOverridesConfigKey),
              project_identity::CollectRecoverableFixtureUuids(GetScene()));
      if (normalization.changed) {
        RevisionGuard guard(*this);
        if (normalization.serializedOverrides) {
          SetValue(project_identity::kFixtureLabelOverridesConfigKey,
                   *normalization.serializedOverrides);
        } else {
          RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
        }
      }
      LogFixtureMetadataNormalization("Project load", normalization);
    }
    SetHiddenLayers(
        DeserializeHiddenLayerChecks(GetValue(kHiddenLayersConfigKey)));
    SetCurrentLayer(GetValue(kCurrentLayerConfigKey).value_or(
        layerdomain::DefaultLayerUuid()));
    SetHiddenFixtureTypes(
        DeserializeStringSet(GetValue(kHiddenFixtureTypesConfigKey)));
    restoreUserPreferences();
    ClearHistory();
    selectionState.Clear();
    projectSession.ResetDirty();
    if (recovered)
      projectSession.Touch();
  }
  if (!ok) {
    projectSession.GetScene() = previousScene;
    preferencesStore = previousPreferences;
    GetProjectFixtureSymbols() = previousSymbols;
    layouts::LayoutManager::Get() = previousLayouts;
    layouts::LayoutImageResourceRegistry::Get() = previousLayoutResources;
    RestoreDirtyState(previousDirtyState);
  }
  NotifyChange(Change::Scene);
  NotifyChange(Change::Selection);
  return ok;
}

symbols::ProjectFixtureSymbolStore &ConfigManager::GetProjectFixtureSymbols() {
  return projectSession.GetFixtureSymbols();
}

const symbols::ProjectFixtureSymbolStore &ConfigManager::GetProjectFixtureSymbols() const {
  return projectSession.GetFixtureSymbols();
}

// Returns optional resources transferred by the most recent primary project archive load.
const std::vector<ProjectSession::ArchiveResource> &
ConfigManager::GetLoadedProjectArchiveResources() const {
  return projectSession.GetLoadedArchiveResources();
}

// Returns package validation fingerprints captured with the loaded resources.
const project_cache::ValidationContext &
ConfigManager::GetLoadedProjectCacheValidationContext() const {
  return projectSession.GetLoadedCacheValidationContext();
}

// Attaches startup instrumentation to the owned project session.
void ConfigManager::SetStartupMetrics(
    std::shared_ptr<startup::Metrics> metrics) {
  projectSession.SetStartupMetrics(std::move(metrics));
}

// Resets configuration and scene state for a fresh project.
void ConfigManager::Reset() {
  CancelScenePreview();
  ++sceneEpoch;
  dimensionSelection.clear();
  openedRecoveryProject = false;
  lastProjectSaveOutcome = {};
  RevisionGuard guard(*this);
  const auto layoutWorkspace = GetValue("ui_layout_mode_perspective");
  const auto invertPan = GetValue("viewer2d_invert_pan_vertical");
  const auto mcpClient = GetValue("ui_mcp_client");
  const auto recentFiles = GetValue("ui_recent_files");
  const auto layoutProperties = GetValue("ui_layout_properties_visible");
  const auto objectPropertiesVisible = GetValue(object_properties_preferences::kVisible);
  const auto objectPropertiesPaneLayout = GetValue(object_properties_preferences::kPaneLayout);
  const auto objectPropertiesCollapsed = GetValue(object_properties_preferences::kCollapsed);
  const auto navigatorTab = GetValue(kSceneNavigatorTabKey);
  const auto showDimensions3D = GetValue(dimensions::kShowIn3DKey);
  constexpr auto tableKey = perastage::tables::kPresentationPreferenceKey;
  const auto tablePresentation = GetValue(tableKey);
  std::array<std::optional<std::string>, perastage::focus::kPersonalKeys.size()> focusPreferences;
  for (std::size_t i = 0; i < focusPreferences.size(); ++i)
    focusPreferences[i] = GetValue(perastage::focus::kPersonalKeys[i]);
  preferencesStore.ClearValues();
  for (std::size_t i = 0; i < focusPreferences.size(); ++i)
    if (focusPreferences[i]) preferencesStore.SetValue(perastage::focus::kPersonalKeys[i], *focusPreferences[i]);
  if (tablePresentation) preferencesStore.SetValue(tableKey, *tablePresentation);
  if (navigatorTab) preferencesStore.SetValue(kSceneNavigatorTabKey, *navigatorTab);
  if (showDimensions3D) preferencesStore.SetValue(dimensions::kShowIn3DKey, *showDimensions3D);
  if (layoutWorkspace) preferencesStore.SetValue("ui_layout_mode_perspective", *layoutWorkspace);
  if (invertPan) preferencesStore.SetValue("viewer2d_invert_pan_vertical", *invertPan);
  if (mcpClient) preferencesStore.SetValue("ui_mcp_client", *mcpClient);
  if (recentFiles) preferencesStore.SetValue("ui_recent_files", *recentFiles);
  if (layoutProperties) preferencesStore.SetValue("ui_layout_properties_visible", *layoutProperties);
  if (objectPropertiesVisible) preferencesStore.SetValue(object_properties_preferences::kVisible, *objectPropertiesVisible);
  if (objectPropertiesPaneLayout) preferencesStore.SetValue(object_properties_preferences::kPaneLayout, *objectPropertiesPaneLayout);
  if (objectPropertiesCollapsed) preferencesStore.SetValue(object_properties_preferences::kCollapsed, *objectPropertiesCollapsed);
  projectSession.GetScene().Clear();
  projectSession.GetFixtureSymbols().Clear();
  if (!HasKey("ui_distance_unit_system"))
    SetValue("ui_distance_unit_system", "metric");
  if (!HasKey("ui_weight_unit_system"))
    SetValue("ui_weight_unit_system", "metric");
  if (!HasKey("rider_autopatch"))
    SetValue("rider_autopatch", "1");
  if (!HasKey("viewer3d_render_style"))
    SetValue("viewer3d_render_style", "standard");
  if (!HasKey("gdtf_mutation_policy"))
    SetValue("gdtf_mutation_policy", "complete_and_improve");
  ApplyDefaults();
  layouts::LayoutManager::Get().ResetToDefault(*this);
  selectionState.Clear();
  layerdomain::EnsureDefaultLayer(projectSession.GetScene());
  layerVisibilityState.SetCurrentLayer(layerdomain::DefaultLayerUuid());
  layerVisibilityState.SetHiddenLayers({});
  ClearHistory();
  projectSession.ResetDirty();
  NotifyChange(Change::Scene);
  NotifyChange(Change::Selection);
}

std::string ConfigManager::GetUserConfigFile() {
  return UserPreferencesStore::GetUserConfigFile();
}

bool ConfigManager::LoadUserConfig() {
  const bool loaded = preferencesStore.LoadUserConfig();
  preferencesStore.RemoveKey(dimensions::kProjectKey);
  return loaded;
}

bool ConfigManager::SaveUserConfig() const {
  auto userPreferences = preferencesStore;
  userPreferences.RemoveKey(dimensions::kProjectKey);
  return userPreferences.SaveUserConfig();
}

void ConfigManager::PushUndoState(const std::string &description) {
  PushUndoHistory(description, CaptureSceneAccessPreferences());
  projectSession.Touch();
}

void ConfigManager::PushUndoHistory(const std::string &description,
                                   const SceneAccessPreferences &access) {
  CancelScenePreview();
  historyManager.PushUndoState(projectSession.GetScene(), selectionState,
                               description, GetValue(kLayoutsConfigKey),
                               &layerVisibilityState,
                               GetValue(project_identity::kFixtureLabelOverridesConfigKey),
                               &GetProjectFixtureSymbols(),
                               &layouts::LayoutImageResourceRegistry::Get(),
                               GetValue(RiggingExtraWeightSettings::ConfigKey()), access,
                               GetValue(dimensions::kProjectKey));
}

// Commits an explicitly captured pre-mutation state to project history.
void ConfigManager::PushUndoSnapshot(
    const MvrScene &scene, const SelectionState &selection,
    const std::optional<std::string> &fixtureLabelOverrides,
    const std::string &description) {
  historyManager.PushUndoState(scene, selection, description,
                               GetValue(kLayoutsConfigKey),
                               &layerVisibilityState, fixtureLabelOverrides,
                               &GetProjectFixtureSymbols(),
                               &layouts::LayoutImageResourceRegistry::Get(),
                               GetValue(RiggingExtraWeightSettings::ConfigKey()), CaptureSceneAccessPreferences(),
      GetValue(dimensions::kProjectKey));
  projectSession.Touch();
}

// Prepares configuration before history publication; the remaining moves cannot fail.
void ConfigManager::CommitLayoutMutation(
    const std::string &metadata,
    const layouts::LayoutImageResourceRegistry &departingResources,
    const std::string &description, bool recordHistory, bool presentationOnly) {
  CancelScenePreview();
  auto preparedPreferences = preferencesStore;
  preparedPreferences.SetValue(kLayoutsConfigKey, metadata);
  if (recordHistory) {
    historyManager.PushUndoState(
        GetScene(), selectionState, description, GetValue(kLayoutsConfigKey),
        &layerVisibilityState,
        GetValue(project_identity::kFixtureLabelOverridesConfigKey),
        &GetProjectFixtureSymbols(), &departingResources,
        GetValue(RiggingExtraWeightSettings::ConfigKey()), CaptureSceneAccessPreferences(),
      GetValue(dimensions::kProjectKey));
  }
  preferencesStore = std::move(preparedPreferences);
  if (!suppressRevision) {
    if (presentationOnly) projectSession.TouchPresentation(); else projectSession.Touch();
  }
}

bool ConfigManager::CommitFixtureLabelMutation(
    const std::optional<std::string> &metadata, const std::string &description) {
  CancelScenePreview();
  const auto previous = GetValue(project_identity::kFixtureLabelOverridesConfigKey);
  if (previous == metadata) return false;
  auto preparedPreferences = preferencesStore;
  if (metadata) preparedPreferences.SetValue(project_identity::kFixtureLabelOverridesConfigKey, *metadata);
  else preparedPreferences.RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
  historyManager.PushUndoState(
      GetScene(), selectionState, description, GetValue(kLayoutsConfigKey),
      &layerVisibilityState, previous, &GetProjectFixtureSymbols(),
      &layouts::LayoutImageResourceRegistry::Get(),
      GetValue(RiggingExtraWeightSettings::ConfigKey()), CaptureSceneAccessPreferences(),
      GetValue(dimensions::kProjectKey));
  preferencesStore = std::move(preparedPreferences);
  if (!suppressRevision) projectSession.TouchPresentation();
  return true;
}

std::vector<std::string> ConfigManager::GetSelectedDimensions() const {
  if (dimensionSelection.empty() || dimensionSelectionEpoch != GetSceneEpoch()) return {};
  struct Cache {
    const ConfigManager *owner = nullptr;
    std::size_t epoch = 0, projectRevision = 0, selectionRevision = 0;
    std::vector<std::string> valid;
  };
  static thread_local Cache cache;
  const auto revision = CaptureDirtyState().revision;
  if (cache.owner != this || cache.epoch != GetSceneEpoch() || cache.projectRevision != revision ||
      cache.selectionRevision != GetSelectionRevision()) {
    cache = {this, GetSceneEpoch(), revision, GetSelectionRevision(), dimensionSelection};
    const auto document = dimensions::Read(GetValue(dimensions::kProjectKey));
    std::erase_if(cache.valid, [&](const auto &id) {
      return std::ranges::find(document.records, id, &dimensions::LinearDimension::id) == document.records.end();
    });
  }
  return cache.valid;
}

void ConfigManager::SetSelectedDimensions(std::vector<std::string> ids, bool additiveAcrossTables) {
  const bool clearScene = !ids.empty() && !additiveAcrossTables && !GetOrderedSelection().empty();
  if (clearScene) selectionState.Clear();
  if (!clearScene && dimensionSelectionEpoch == GetSceneEpoch() && dimensionSelection == ids) return;
  dimensionSelectionEpoch = GetSceneEpoch();
  dimensionSelection = std::move(ids);
  NotifyChange(Change::Selection);
}

bool ConfigManager::CommitDimensionMutation(
    const std::optional<std::string> &expected,
    const std::optional<std::string> &replacement, const std::string &description) {
  if (expected == replacement || GetValue(dimensions::kProjectKey) != expected)
    return false;
  auto prepared = preferencesStore;
  if (replacement) prepared.SetValue(dimensions::kProjectKey, *replacement);
  else prepared.RemoveKey(dimensions::kProjectKey);
  PushUndoHistory(description, CaptureSceneAccessPreferences());
  preferencesStore = std::move(prepared);
  projectSession.TouchPresentation();
  NotifyChange(Change::Dimensions);
  return true;
}

bool ConfigManager::CanUndo() const { return historyManager.CanUndo(); }

bool ConfigManager::CanRedo() const { return historyManager.CanRedo(); }

std::string ConfigManager::Undo() {
  CancelScenePreview();
  if (!historyManager.CanUndo())
    return {};
  if (historyManager.UndoIsSelectionOnly()) {
    auto action = historyManager.Undo(GetScene(), selectionState);
    selectionState.Prune(GetScene());
    NotifyChange(Change::Selection);
    return action;
  }
  projectSession.InvalidateRenderState();
  projectSession.Touch();
  std::optional<std::string> layoutsCollection = GetValue(kLayoutsConfigKey);
  std::optional<std::string> fixtureLabelOverrides =
      GetValue(project_identity::kFixtureLabelOverridesConfigKey);
  auto riggingExtraWeights = GetValue(RiggingExtraWeightSettings::ConfigKey());
  auto sceneAccess = CaptureSceneAccessPreferences();
  auto annotationMetadata = GetValue(dimensions::kProjectKey);
  std::string action =
      historyManager.Undo(projectSession.GetScene(), selectionState,
                          &layoutsCollection, &layerVisibilityState,
                          &fixtureLabelOverrides, &GetProjectFixtureSymbols(),
                          &layouts::LayoutImageResourceRegistry::Get(), &riggingExtraWeights, &sceneAccess,
                          &annotationMetadata);
  if (annotationMetadata) preferencesStore.SetValue(dimensions::kProjectKey, *annotationMetadata);
  else preferencesStore.RemoveKey(dimensions::kProjectKey);
  RestoreSceneAccessPreferences(sceneAccess);
  if (fixtureLabelOverrides)
    SetValue(project_identity::kFixtureLabelOverridesConfigKey,
             *fixtureLabelOverrides);
  else
    RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
  if (layoutsCollection.has_value())
    SetValue(kLayoutsConfigKey, *layoutsCollection);
  else
    RemoveKey(kLayoutsConfigKey);
  if (riggingExtraWeights)
    SetValue(RiggingExtraWeightSettings::ConfigKey(), *riggingExtraWeights);
  else
    RemoveKey(RiggingExtraWeightSettings::ConfigKey());
  layouts::LayoutManager::Get().RestoreFromHistory(layoutsCollection);
  NotifyChange(Change::Scene);
  NotifyChange(Change::Selection);
  return action;
}

std::string ConfigManager::Redo() {
  CancelScenePreview();
  if (!historyManager.CanRedo())
    return {};
  if (historyManager.RedoIsSelectionOnly()) {
    auto action = historyManager.Redo(GetScene(), selectionState);
    selectionState.Prune(GetScene());
    NotifyChange(Change::Selection);
    return action;
  }
  projectSession.InvalidateRenderState();
  projectSession.Touch();
  std::optional<std::string> layoutsCollection = GetValue(kLayoutsConfigKey);
  std::optional<std::string> fixtureLabelOverrides =
      GetValue(project_identity::kFixtureLabelOverridesConfigKey);
  auto riggingExtraWeights = GetValue(RiggingExtraWeightSettings::ConfigKey());
  auto sceneAccess = CaptureSceneAccessPreferences();
  auto annotationMetadata = GetValue(dimensions::kProjectKey);
  std::string action =
      historyManager.Redo(projectSession.GetScene(), selectionState,
                          &layoutsCollection, &layerVisibilityState,
                          &fixtureLabelOverrides, &GetProjectFixtureSymbols(),
                          &layouts::LayoutImageResourceRegistry::Get(), &riggingExtraWeights, &sceneAccess,
                          &annotationMetadata);
  if (annotationMetadata) preferencesStore.SetValue(dimensions::kProjectKey, *annotationMetadata);
  else preferencesStore.RemoveKey(dimensions::kProjectKey);
  RestoreSceneAccessPreferences(sceneAccess);
  if (fixtureLabelOverrides)
    SetValue(project_identity::kFixtureLabelOverridesConfigKey,
             *fixtureLabelOverrides);
  else
    RemoveKey(project_identity::kFixtureLabelOverridesConfigKey);
  if (layoutsCollection.has_value())
    SetValue(kLayoutsConfigKey, *layoutsCollection);
  else
    RemoveKey(kLayoutsConfigKey);
  if (riggingExtraWeights)
    SetValue(RiggingExtraWeightSettings::ConfigKey(), *riggingExtraWeights);
  else
    RemoveKey(RiggingExtraWeightSettings::ConfigKey());
  layouts::LayoutManager::Get().RestoreFromHistory(layoutsCollection);
  NotifyChange(Change::Scene);
  NotifyChange(Change::Selection);
  return action;
}

SceneAccessPreferences ConfigManager::CaptureSceneAccessPreferences() const {
  return {GetValue(perastage::scene_access::kProjectAccessKey),
          GetValue(kHiddenFixtureTypesConfigKey)};
}

void ConfigManager::PublishSceneAccess(const std::optional<std::string> &metadata,
                                      const std::unordered_set<std::string> &layers,
                                      const std::unordered_set<std::string> &fixtureTypes,
                                      bool changeFixtureTypes) {
  auto preparedPreferences = preferencesStore;
  auto preparedLayers = layerVisibilityState;
  if (metadata)
    preparedPreferences.SetValue(perastage::scene_access::kProjectAccessKey, *metadata);
  if (changeFixtureTypes)
    preparedPreferences.SetValue(kHiddenFixtureTypesConfigKey, SerializeStringSet(fixtureTypes));
  preparedLayers.SetHiddenLayers(layers);
  auto before = CaptureSceneAccessPreferences();
  before.restoreFixtureTypeVisibility = changeFixtureTypes;
  PushUndoHistory("change scene access", before);
  preferencesStore = std::move(preparedPreferences);
  layerVisibilityState = std::move(preparedLayers);
  ++accessRevision;
  projectSession.TouchPresentation();
}

void ConfigManager::RestoreSceneAccessPreferences(const SceneAccessPreferences &state) {
  const auto restore = [this](const char *key, const std::optional<std::string> &value) {
    if (value) preferencesStore.SetValue(key, *value);
    else preferencesStore.RemoveKey(key);
  };
  restore(perastage::scene_access::kProjectAccessKey, state.flags);
  if (state.restoreFixtureTypeVisibility)
    restore(kHiddenFixtureTypesConfigKey, state.hiddenFixtureTypes);
}

void ConfigManager::ClearHistory() { historyManager.ClearHistory(); }

// Reports whether the active project has unsaved changes.
bool ConfigManager::IsDirty() const { return projectSession.IsDirty(); }

// Captures the active project dirty revision counters for rollback.
ConfigManager::DirtyState ConfigManager::CaptureDirtyState() const {
  return projectSession.CaptureDirtyState();
}

// Restores the active project dirty revision counters after rollback.
void ConfigManager::RestoreDirtyState(const DirtyState& state) {
  projectSession.RestoreDirtyState(state);
}

// Marks the current project as modified when derived project metadata changes.
void ConfigManager::MarkDirty() {
  projectSession.Touch();
  NotifyChange(Change::Scene);
}

// Marks the active project as saved after successful persistence.
void ConfigManager::MarkSaved() { projectSession.MarkSaved(); }
