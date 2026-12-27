// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "properties/object_properties.h"
#include "properties_panel.h"
#include "units/units.h"

namespace gui::sceneproperties {
inline constexpr int kScreenWidth = -10, kScreenHeight = -11, kScreenThickness = -12;
inline constexpr int kEditVideoSources = -4;
using perastage::object_properties::Projection;
struct DisplayUnits {
  Units::DistanceUnitSystem distance;
  Units::WeightUnitSystem weight;
  bool operator==(const DisplayUnits &) const = default;
};
properties::ReferenceChoice LayerChoices(const MvrScene &scene, const perastage::scene_access::Flags &flags);
properties::Sheet Build(const MvrScene &scene, const Projection &projection,
                        const perastage::scene_access::Flags &flags, DisplayUnits units);
std::optional<perastage::query::PropertyValue> ParseEdit(
    const perastage::object_properties::Field &field, const wxString &text, DisplayUnits units);
perastage::object_properties::Footprint CachedFootprints(const MvrScene &scene);
} // namespace gui::sceneproperties
