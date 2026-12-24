// This file is part of Perastage. License: GPL-3.0-or-later.
#include "tables/table_presentation_settings.h"

#include "utf8_utils.h"

#include <algorithm>
#include <unordered_set>
#include <unicode/normalizer2.h>
#include <unicode/uchar.h>
#include <unicode/unistr.h>

namespace perastage::tables {
namespace {
bool IsRequired(const Schema &schema, std::string_view id) {
  const auto *column = FindColumn(schema, id);
  return column && column->required;
}

icu::UnicodeString CleanName(std::string_view raw) {
  if (raw.size() > 320 || !IsValidUtf8(raw))
    return {};
  auto name = icu::UnicodeString::fromUTF8(raw);
  int32_t first = 0;
  int32_t last = name.length();
  while (first < last && u_isUWhiteSpace(name.char32At(first)))
    first = name.moveIndex32(first, 1);
  while (last > first) {
    const auto previous = name.moveIndex32(last, -1);
    if (!u_isUWhiteSpace(name.char32At(previous)))
      break;
    last = previous;
  }
  name.truncate(last);
  name.remove(0, first);
  if (name.countChar32() > 64)
    return {};
  for (int32_t index = 0; index < name.length(); index = name.moveIndex32(index, 1))
    if (u_iscntrl(name.char32At(index)))
      return {};
  return name;
}

std::string NameKey(std::string_view name) {
  UErrorCode status = U_ZERO_ERROR;
  const auto *normalizer = icu::Normalizer2::getNFKCCasefoldInstance(status);
  auto clean = CleanName(name);
  if (U_SUCCESS(status)) {
    icu::UnicodeString normalized;
    normalizer->normalize(clean, normalized, status);
    if (U_SUCCESS(status))
      clean = std::move(normalized);
  }
  std::string key;
  clean.toUTF8String(key);
  return key;
}

bool SameKnownLayout(const Schema &schema, const ColumnLayout &lhs,
                     const ColumnLayout &rhs) {
  auto known = [&](const ColumnLayout &source) {
    ColumnLayout result;
    for (const auto &column : source)
      if (FindColumn(schema, column.id))
        result.push_back(column);
    return result;
  };
  return known(lhs) == known(rhs);
}
} // namespace

ColumnLayout NormalizeLayout(const Schema &schema, std::span<const ColumnSetting> columns) {
  std::vector<ColumnPreference> preferences;
  preferences.reserve(columns.size());
  for (const auto &column : columns)
    preferences.push_back({column.id, column.visible, column.width});
  const auto resolved = ResolvePresentation(schema, preferences);

  // The PR3 resolver restores defaults when every recognized column is hidden.
  const bool allHidden = !columns.empty() &&
      std::ranges::all_of(resolved, [&](const PresentedColumn &entry) {
        const auto first = std::ranges::find(columns, entry.column->id, &ColumnSetting::id);
        return first != columns.end() && !first->visible;
      });
  ColumnLayout layout;
  layout.reserve(resolved.size());
  for (const auto &entry : resolved) {
    const auto first = std::ranges::find(columns, entry.column->id, &ColumnSetting::id);
    const auto width = !allHidden && first != columns.end() && first->width &&
                               *first->width > 0
                           ? std::optional(entry.width) : std::nullopt;
    layout.push_back({entry.column->id,
                      entry.visible || IsRequired(schema, entry.column->id), width});
  }
  // Insert the new creation-layer control before legacy layer columns.
  if (schema.row == Row::Layer &&
      std::ranges::find(columns, "layer.active", &ColumnSetting::id) == columns.end()) {
    const auto active = std::ranges::find(layout, "layer.active", &ColumnSetting::id);
    if (active != layout.end())
      std::rotate(layout.begin(), active, active + 1);
  }
  std::unordered_set<std::string_view> unknown;
  for (const auto &column : columns)
    if (!FindColumn(schema, column.id) && unknown.insert(column.id).second)
      layout.push_back(column);
  return layout;
}

TablePresentation &PresentationSettings::For(const Schema &schema) {
  auto [it, inserted] = tables.try_emplace(schema.key);
  if (inserted)
    it->second.working = NormalizeLayout(schema, {});
  return it->second;
}

const CustomPreset *FindCustomPreset(const TablePresentation &table, std::string_view id) {
  const auto it = std::ranges::find(table.customPresets, id, &CustomPreset::id);
  return it == table.customPresets.end() ? nullptr : &*it;
}

bool ApplyPreset(const Schema &schema, TablePresentation &table, std::string_view id) {
  ColumnLayout layout;
  if (const auto *custom = FindCustomPreset(table, id)) {
    layout = custom->columns;
  } else {
    const auto factory = FactoryPresets(schema);
    const auto it = std::ranges::find(factory, id, &FactoryPreset::id);
    if (it == factory.end())
      return false;
    layout = FactoryLayout(schema, *it);
  }
  table.activePreset = std::string(id);
  for (const auto &column : table.working)
    if (!FindColumn(schema, column.id))
      layout.push_back(column);
  table.working = NormalizeLayout(schema, layout);
  return true;
}

bool HasWorkingChanges(const Schema &schema, const TablePresentation &table) {
  if (const auto *snapshot = FindCustomPreset(table, table.activePreset))
    return !SameKnownLayout(schema, table.working, snapshot->columns);
  const auto factory = FactoryPresets(schema);
  const auto found = std::ranges::find(factory, table.activePreset, &FactoryPreset::id);
  return found == factory.end() ||
         !SameKnownLayout(schema, table.working, FactoryLayout(schema, *found));
}

bool SetColumnVisible(const Schema &schema, TablePresentation &table,
                      std::string_view id, bool visible) {
  auto entry = std::ranges::find(table.working, id, &ColumnSetting::id);
  if (entry == table.working.end() || !FindColumn(schema, id))
    return false;
  if (!visible && (IsRequired(schema, id) ||
      std::ranges::none_of(table.working, [&](const ColumnSetting &column) {
        return column.id != id && column.visible && FindColumn(schema, column.id);
      })))
    return false;
  entry->visible = visible;
  return true;
}

bool DeleteCustomPreset(TablePresentation &table, std::string_view id) {
  const auto it = std::ranges::find(table.customPresets, id, &CustomPreset::id);
  if (it == table.customPresets.end())
    return false;
  if (table.activePreset == id)
    table.activePreset = kCustomWorking;
  table.customPresets.erase(it);
  return true;
}

bool UpdateCustomPreset(TablePresentation &table, std::string_view id) {
  const auto it = std::ranges::find(table.customPresets, id, &CustomPreset::id);
  if (it == table.customPresets.end())
    return false;
  it->columns = table.working;
  table.activePreset = it->id;
  return true;
}

PresetNameResult SaveNamedPreset(const Schema &schema, TablePresentation &table,
                                 std::string_view name, std::string_view renameId,
                                 std::span<const std::string> reservedNames) {
  const auto text = CleanName(name);
  std::string trimmed;
  text.toUTF8String(trimmed);
  const auto key = NameKey(trimmed);
  if (key.empty())
    return PresetNameResult::Invalid;
  const auto presets = FactoryPresets(schema);
  if (key == "custom" ||
      std::ranges::any_of(presets, [&](const auto &preset) { return NameKey(preset.label) == key; }) ||
      std::ranges::any_of(reservedNames, [&](const auto &reserved) { return NameKey(reserved) == key; }))
    return PresetNameResult::Reserved;
  if (std::ranges::any_of(table.customPresets, [&](const auto &preset) {
        return preset.id != renameId && NameKey(preset.name) == key;
      }))
    return PresetNameResult::Duplicate;
  if (!renameId.empty()) {
    const auto preset = std::ranges::find(table.customPresets, renameId, &CustomPreset::id);
    if (preset == table.customPresets.end())
      return PresetNameResult::Invalid;
    preset->name = std::move(trimmed);
  } else {
    if (table.customPresets.size() >= kCustomPresetLimit)
      return PresetNameResult::Limit;
    std::size_t next = 1;
    std::string id;
    do {
      id = "user:" + std::to_string(next++);
    } while (FindCustomPreset(table, id));
    table.customPresets.push_back({id, std::move(trimmed), table.working});
    table.activePreset = std::move(id);
  }
  return PresetNameResult::Accepted;
}
} // namespace perastage::tables
