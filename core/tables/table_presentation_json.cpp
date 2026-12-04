// This file is part of Perastage. License: GPL-3.0-or-later.
#include "tables/table_presentation_settings.h"

#include "json.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>

namespace perastage::tables {
namespace {
using Json = nlohmann::json;
constexpr std::size_t kMaxSettingsBytes = 512 * 1024;

Json Parse(std::string_view raw) {
  return Json::parse(raw, [](int depth, auto, auto &) {
    if (depth > 16)
      throw std::invalid_argument("Table presentation JSON nesting");
    return true;
  }, false);
}

const Json *Member(const Json &object, const char *key) {
  const auto it = object.find(key);
  return it == object.end() ? nullptr : &*it;
}

std::string ReadString(const Json &object, const char *key, std::size_t max) {
  const auto *value = Member(object, key);
  if (value && value->is_string()) {
    const auto &text = value->get_ref<const std::string &>();
    if (text.size() <= max && text.find('\0') == std::string::npos)
      return text;
  }
  return {};
}

ColumnLayout ReadColumns(const Schema &schema, const Json *array, bool customSnapshot) {
  ColumnLayout columns;
  if (array && array->is_array()) {
    std::unordered_set<std::string> seen;
    bool compact = false;
    for (const auto &item : *array) {
      auto id = ReadString(item, "id", 128);
      if (id.empty() || !seen.insert(id).second)
        continue;
      const auto *column = FindColumn(schema, id);
      auto &entry = columns.emplace_back(ColumnSetting{std::move(id), column ? column->visible : true, {}});
      if (const auto *visible = Member(item, "visible"); visible && visible->is_boolean()) {
        entry.visible = visible->get<bool>();
        compact |= !entry.visible;
      }
      if (const auto *width = Member(item, "width"); width && width->is_number_integer()) {
        if (width->is_number_unsigned()) {
          const auto number = width->get<std::uint64_t>();
          if (number > 0)
            entry.width = static_cast<int>(std::min<std::uint64_t>(number, kMaxWidth));
        } else {
          const auto number = width->get<std::int64_t>();
          if (number > 0)
            entry.width = static_cast<int>(std::min<std::int64_t>(number, kMaxWidth));
        }
      }
    }
    const bool someVisible = std::ranges::any_of(columns, [&](const ColumnSetting &column) {
      return column.visible && FindColumn(schema, column.id);
    });
    if (customSnapshot && compact && someVisible)
      for (const auto &column : schema.columns)
        if (!seen.contains(column.id))
          columns.push_back({column.id, false, {}});
  }
  return NormalizeLayout(schema, columns);
}

bool IsEarlierDefinitionDefault(const Schema &schema, const ColumnLayout &layout) {
  if ((schema.row != Row::Class && schema.row != Row::Position) ||
      layout.size() != schema.columns.size())
    return false;
  // Earlier factory layouts placed the access columns after the authored fields.
  for (std::size_t modelIndex = 0; modelIndex < layout.size(); ++modelIndex) {
    const auto *column = FindModelColumn(schema, static_cast<int>(modelIndex));
    const auto &setting = layout[modelIndex];
    if (!column || setting.id != column->id || setting.visible != column->visible || setting.width)
      return false;
  }
  return true;
}

Json WriteColumns(const ColumnLayout &columns) {
  auto result = Json::array();
  for (const auto &column : columns) {
    Json value{{"id", column.id}, {"visible", column.visible}};
    if (column.width)
      value["width"] = *column.width;
    result.push_back(std::move(value));
  }
  return result;
}
} // namespace

PresentationSettings ReadPresentationSettings(std::string_view raw) {
  PresentationSettings result;
  if (raw.empty())
    return result;
  if (raw.size() > kMaxSettingsBytes) {
    result.readOnly = true;
    return result;
  }
  try {
    const auto document = Parse(raw);
    if (!document.is_object())
      return result;
    const auto *version = Member(document, "version");
    if (version && (!version->is_number_integer() || *version != 1)) {
      result.readOnly = true;
      return result;
    }
    const auto *tables = Member(document, "tables");
    if (!version || !tables || !tables->is_object())
      return result;
    result.original = raw;
    for (const auto &schema : Registry()) {
      const auto *entry = Member(*tables, schema.key);
      if (!entry || !entry->is_object())
        continue;
      auto &table = result.For(schema);
      if (const auto *custom = Member(*entry, "customPresets"); custom && custom->is_array()) {
        std::unordered_set<std::string> seen;
        for (const auto &preset : *custom) {
          auto id = ReadString(preset, "id", 128);
          auto name = ReadString(preset, "name", 320);
          if (!id.starts_with("user:") || id.size() == 5 || name.empty() || !seen.insert(id).second)
            continue;
          table.customPresets.push_back({
              std::move(id), std::move(name), ReadColumns(schema, Member(preset, "columns"), true)});
        }
      }
      const auto active = ReadString(*entry, "activePreset", 128);
      const bool activateKnown = ApplyPreset(schema, table, active);
      if (const auto *working = Member(*entry, "working"); working && working->is_array()) {
        if (!activateKnown)
          table.activePreset = kCustomWorking;
        auto layout = ReadColumns(schema, working, table.activePreset != kDefaultPreset &&
                                                    table.activePreset != kAllPreset);
        if (table.activePreset != kDefaultPreset || !IsEarlierDefinitionDefault(schema, layout))
          table.working = std::move(layout);
      }
    }
  } catch (const std::invalid_argument &) {
    result.readOnly = true;
  } catch (const Json::exception &) {
    return {};
  }
  return result;
}

std::optional<std::string> WritePresentationSettings(const PresentationSettings &settings) {
  if (settings.readOnly)
    return std::nullopt;
  try {
    auto document = settings.original.empty() ? Json::object() : Parse(settings.original);
    document["version"] = 1;
    if (!document.contains("tables"))
      document["tables"] = Json::object();
    for (const auto &[key, table] : settings.tables) {
      auto &entry = document["tables"][key];
      if (!entry.is_object())
        entry = Json::object();
      auto custom = Json::array();
      for (const auto &preset : table.customPresets)
        custom.push_back({{"id", preset.id}, {"name", preset.name}, {"columns", WriteColumns(preset.columns)}});
      entry["activePreset"] = table.activePreset;
      entry["working"] = WriteColumns(table.working);
      entry["customPresets"] = std::move(custom);
    }
    auto output = document.dump();
    if (output.size() <= kMaxSettingsBytes)
      return output;
  } catch (const std::exception &) {
  }
  return std::nullopt;
}
} // namespace perastage::tables
