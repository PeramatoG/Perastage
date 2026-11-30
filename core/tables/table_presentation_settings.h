// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_schema.h"

#include <map>
#include <string>

namespace perastage::tables {

inline constexpr char kPresentationPreferenceKey[] = "ui_table_presentation_v1";
inline constexpr std::string_view kDefaultPreset = "default";
inline constexpr std::string_view kAllPreset = "all";
inline constexpr std::string_view kCustomWorking = "custom";
inline constexpr std::size_t kCustomPresetLimit = 5;

struct ColumnSetting {
  std::string id;
  bool visible = true;
  std::optional<int> width;
  bool operator==(const ColumnSetting &) const = default;
};
using ColumnLayout = std::vector<ColumnSetting>;

// An empty width uses the schema's default in the current display context.
ColumnLayout NormalizeLayout(const Schema &schema, std::span<const ColumnSetting> columns);

struct FactoryPreset {
  std::string_view id;
  const char *label;
  std::span<const std::string_view> visible;
};
std::vector<FactoryPreset> FactoryPresets(const Schema &schema);
ColumnLayout FactoryLayout(const Schema &schema, const FactoryPreset &preset);

struct CustomPreset {
  std::string id;
  std::string name;
  ColumnLayout columns;
  bool operator==(const CustomPreset &) const = default;
};

struct TablePresentation {
  std::string activePreset{kDefaultPreset};
  ColumnLayout working;
  std::vector<CustomPreset> customPresets;
  bool operator==(const TablePresentation &) const = default;
};

struct PresentationSettings {
  std::map<std::string, TablePresentation, std::less<>> tables;
  std::string original;
  bool readOnly = false;
  TablePresentation &For(const Schema &schema);
};

PresentationSettings ReadPresentationSettings(std::string_view json);
std::optional<std::string> WritePresentationSettings(const PresentationSettings &settings);
const CustomPreset *FindCustomPreset(const TablePresentation &table, std::string_view id);
bool ApplyPreset(const Schema &schema, TablePresentation &table, std::string_view id);
bool HasWorkingChanges(const Schema &schema, const TablePresentation &table);
bool SetColumnVisible(const Schema &schema, TablePresentation &table,
                      std::string_view id, bool visible);
bool DeleteCustomPreset(TablePresentation &table, std::string_view id);
bool UpdateCustomPreset(TablePresentation &table, std::string_view id);

enum class PresetNameResult { Accepted, Invalid, Duplicate, Reserved, Limit };
PresetNameResult SaveNamedPreset(const Schema &schema, TablePresentation &table,
                                 std::string_view name, std::string_view renameId = {},
                                 std::span<const std::string> reservedNames = {});

} // namespace perastage::tables
