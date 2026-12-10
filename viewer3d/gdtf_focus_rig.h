// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "gdtf/gdtf_mode_channel_browser.h"
#include "gdtf_geometry_types.h"

#include <algorithm>
#include <locale>
#include <sstream>
#include <cmath>

namespace viewer3d {
inline std::optional<float> ReadFocusDegrees(std::string_view text) {
  float value = 0;
  std::istringstream input{std::string(text)};
  input.imbue(std::locale::classic());
  if (!(input >> value) || (input >> std::ws).peek() != std::char_traits<char>::eof() ||
      !std::isfinite(value) || std::abs(value) > 36000.0f)
    return {};
  return value;
}

inline float FocusDefault(const gdtf::GdtfChannelFunctionNode &function, int resolution,
                          float from, float to) {
  if (function.effectiveDmxRange) {
    const auto value = gdtf::ParseGdtfDmxValue(function.rawDefault, std::max(1, resolution));
    const auto range = *function.effectiveDmxRange;
    if (value.normalized && range.end > range.start &&
        *value.normalized >= range.start && *value.normalized <= range.end)
      return std::lerp(from, to, static_cast<float>(*value.normalized - range.start) /
                                  static_cast<float>(range.end - range.start));
  }
  return std::clamp(0.0f, std::min(from, to), std::max(from, to));
}

inline std::shared_ptr<const perastage::focus::Rig> BuildFixtureRig(
    const GdtfGeometryTree &tree, const gdtf::GdtfDmxModeNode *mode) {
  namespace focus = perastage::focus;
  auto rig = std::make_shared<focus::Rig>();
  rig->invalidGeometry = tree.focusGeometryIncomplete;
  for (const auto &node : tree.nodes) {
    const auto index = rig->nodes.size();
    rig->nodes.push_back({node.parentIndex, node.localTransform});
    if (node.hasMesh) rig->meshNodes.push_back(index);
    if (node.directionalBeam) rig->emitters.push_back(index);
  }
  if (!mode || mode->geometry.empty() || tree.nodes.empty() ||
      (tree.nodes.front().geometryName != mode->geometry &&
       tree.nodes.front().definitionName != mode->geometry)) {
    rig->unsupportedMovement = true;
    return rig;
  }
  for (const auto &channel : mode->channels) {
    for (const auto &logical : channel.logicalChannels) {
      if (logical.channelFunctions.empty() &&
          (logical.attribute == "Pan" || logical.attribute == "Tilt")) {
        rig->physicalMovement |= !channel.virtualChannel;
        rig->unsupportedMovement = true;
      }
      for (const auto &function : logical.channelFunctions) {
        const auto &attribute = function.attribute.empty() ? logical.attribute : function.attribute;
        const bool pan = attribute == "Pan", tilt = attribute == "Tilt";
        if (!pan && !tilt && attribute != "PanRotate" && attribute != "TiltRotate")
          continue;

        rig->physicalMovement |= !channel.virtualChannel;
        const auto from = ReadFocusDegrees(function.rawPhysicalFrom);
        const auto to = ReadFocusDegrees(function.rawPhysicalTo);
        if ((!pan && !tilt) || !from || !to || *from == *to ||
            !function.modeMaster.empty() || !function.dmxProfile.empty()) {
          rig->unsupportedMovement = true;
          continue;
        }
        const auto axis = pan ? focus::Axis::Pan : focus::Axis::Tilt;
        bool found = false;
        for (std::size_t index = 0; index < tree.nodes.size(); ++index) {
          const auto &node = tree.nodes[index];
          if (node.type != GdtfNodeType::Axis ||
              (node.geometryName != channel.geometry && node.definitionName != channel.geometry))
            continue;
          found = true;
          const focus::Joint joint{index, axis, std::min(*from, *to), std::max(*from, *to),
                                   FocusDefault(function, channel.resolution, *from, *to)};
          const auto existing = std::ranges::find(rig->joints, index, &focus::Joint::node);
          if (existing == rig->joints.end())
            rig->joints.push_back(joint);
          else if (existing->axis != axis || existing->minDegrees != joint.minDegrees ||
                   existing->maxDegrees != joint.maxDegrees)
            rig->unsupportedMovement = true;
        }
        rig->unsupportedMovement |= !found;
      }
    }
  }
  if (rig->joints.size() > 2 || (rig->joints.size() == 2 && rig->joints[0].axis == rig->joints[1].axis))
    rig->unsupportedMovement = true;
  return rig;
}
} // namespace viewer3d
