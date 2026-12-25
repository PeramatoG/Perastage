// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutCollection.h"
#include "LayoutElementRef.h"
#include "properties_panel.h"
#include "units/units.h"

namespace layouts { class LayoutManager; }
namespace gui::layoutproperties {
inline constexpr properties::NumberFormat kMillimeterFormat{
    .decimals = 1, .characters = 8, .increment = 0.5,
    .minimum = -200000.0 * print::kMillimetersPerPoint,
    .maximum = 200000.0 * print::kMillimetersPerPoint};

inline constexpr double PaperUnitsPerPoint(Units::DistanceUnitSystem units) {
  return units == Units::DistanceUnitSystem::Imperial ? 1.0 / 72.0
                                                     : print::kMillimetersPerPoint;
}

inline constexpr properties::NumberFormat PaperNumberFormat(Units::DistanceUnitSystem units) {
  if (units == Units::DistanceUnitSystem::Imperial) {
    const double maximum = 200000.0 * PaperUnitsPerPoint(units);
    return {.decimals = 3, .characters = 9, .increment = 0.02,
            .minimum = -maximum, .maximum = maximum};
  }
  return kMillimeterFormat;
}

enum Property {
  Name, Paper, Orientation, X, Y, Width, Height, Frame, OutlineColor, OutlineWidth,
  Background, BackgroundColor, ChannelColumn,
  Font, Size, Bold, Italic, Alignment, Ink, Advanced, StackPosition, BringFront, SendBack, Info,
  ScaleSource, ScaleMode, ScaleUnit, ScaleDistance, ScaleDivisions, ScaleHeight,
  ScaleDark, ScaleLight, ScalePrefix, Content, Quantity, Manufacturer, ModeColumn, Total, Population, LegendSize, RowHeight, GridStep, ScaleTwoSided, ScaleVerticalLabels, ScaleLabelsAbove
};
struct Context {
  std::string page;
  std::vector<layouts::LayoutElementRef> selection;
  std::size_t revision = 0;
  Units::DistanceUnitSystem units = Units::DistanceUnitSystem::Metric;
  bool operator==(const Context &) const = default;
};
inline const layouts::LayoutDefinition *FindPage(const layouts::LayoutCollection &collection,
                                                 const std::string &name) {
  for (const auto &page : collection.Items())
    if (page.name == name) return &page;
  return nullptr;
}
properties::Sheet Build(const layouts::LayoutDefinition *page,
                        const Context &context);
bool Edit(layouts::LayoutManager &manager, const Context &context,
          Property property, const properties::Value &value);
} // namespace gui::layoutproperties
