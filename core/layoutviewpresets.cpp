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
#include "layoutviewpresets.h"

#include <algorithm>

namespace {
const std::vector<LayoutViewPreset> kLayoutViewPresets = {
    {
        "3d_layout_view",
        {
            "3DViewport",
            "DataNotebook",
            "Console",
            "LayerPanel",
            "SummaryPanel",
            "PositionTool",
            "RiggingPanel",
        },
        {
            "2DViewport",
            "2DRenderOptions",
            "LayoutPanel",
            "LayoutViewer",
            "LayoutProperties",
            "InspectorWorkspace",
        },
    },
    {
        "2d_layout_view",
        {
            "2DViewport",
            "2DRenderOptions",
            "DataNotebook",
            "Console",
            "LayerPanel",
            "SummaryPanel",
            "PositionTool",
            "RiggingPanel",
        },
        {
            "3DViewport",
            "LayoutPanel",
            "LayoutViewer",
            "LayoutProperties",
            "InspectorWorkspace",
        },
    },
    {
        "layout_mode_view",
        {
            "LayoutPanel",
            "LayoutViewer",
            "LayoutProperties",
        },
        {
            "3DViewport",
            "2DViewport",
            "2DRenderOptions",
            "DataNotebook",
            "Console",
            "LayerPanel",
            "SummaryPanel",
            "PositionTool",
            "RiggingPanel",
            "InspectorWorkspace",
        },
    },
    {
        "inspector_view",
        {
            "InspectorWorkspace",
            "Console",
        },
        {
            "3DViewport",
            "2DViewport",
            "2DRenderOptions",
            "DataNotebook",
            "LayerPanel",
            "SummaryPanel",
            "PositionTool",
            "RiggingPanel",
            "LayoutPanel",
            "LayoutViewer",
            "LayoutProperties",
        },
    },
};
} // namespace

const LayoutViewPreset *
LayoutViewPresetRegistry::GetPreset(const std::string &name) {
  auto it = std::find_if(
      kLayoutViewPresets.begin(), kLayoutViewPresets.end(),
      [&name](const LayoutViewPreset &preset) { return preset.name == name; });
  if (it == kLayoutViewPresets.end())
    return nullptr;
  return &(*it);
}

const std::vector<LayoutViewPreset> &LayoutViewPresetRegistry::GetPresets() {
  return kLayoutViewPresets;
}

namespace {
// wxAUI escapes only its two delimiters, not arbitrary characters.
std::size_t FindDelimiter(std::string_view value, std::size_t start, char delimiter) {
  for (auto i = start; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 1 < value.size() &&
        (value[i + 1] == '|' || value[i + 1] == ';'))
      ++i;
    else if (value[i] == delimiter)
      return i;
  }
  return value.size();
}

std::string NormalizePane(std::string_view pane) {
  // wxAUI_DOCK_CENTER is serialized as direction 5.
  bool center = false;
  std::vector<std::pair<std::size_t, std::size_t>> coordinates;
  for (std::size_t start = 0; start < pane.size();) {
    const auto end = FindDelimiter(pane, start, ';');
    const auto field = pane.substr(start, end - start);
    if (field.starts_with("dir="))
      center = field == "dir=5";
    if (field.starts_with("layer=") || field.starts_with("row=") ||
        field.starts_with("pos=")) {
      const auto value = start + field.find('=') + 1;
      if (pane.substr(value, end - value) != "0")
        coordinates.emplace_back(value, end - value);
    }
    start = end + 1;
  }
  std::string result(pane);
  if (center)
    for (auto it = coordinates.rbegin(); it != coordinates.rend(); ++it)
      result.replace(it->first, it->second, "0");
  return result;
}
} // namespace

std::string NormalizeAuiPerspective(std::string perspective) {
  if (!perspective.starts_with("layout2|") &&
      !perspective.starts_with("layout3|"))
    return perspective;
  std::string result = perspective.substr(0, 8);
  for (std::size_t start = 8; start < perspective.size();) {
    const auto end = FindDelimiter(perspective, start, '|');
    const auto pane = std::string_view(perspective).substr(start, end - start);
    result += NormalizePane(pane);
    if (end < perspective.size())
      result += '|';
    start = end + 1;
  }
  return result;
}
