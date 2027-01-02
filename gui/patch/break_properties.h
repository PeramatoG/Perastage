/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/break_editor.h"
#include "scene_properties_provider.h"

namespace gui::patching {
inline constexpr int kBreakSelector = -20;
class BreakProperties {
public:
  void Update(const MvrScene &, const sceneproperties::Projection &, properties::Sheet &);
  bool Select(const properties::Value &);
  bool Apply(ConfigManager &, const sceneproperties::Projection &, bool universe, const properties::Value &);
  bool Visible() const { return choices.visible; }
private:
  std::string preferred;
  dmx_patch::BreakSelection choices;
  std::unique_ptr<dmx_patch::Snapshot> source;
};
} // namespace gui::patching
