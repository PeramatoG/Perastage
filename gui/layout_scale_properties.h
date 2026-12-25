// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutScaleComposition.h"
#include "LayoutManager.h"
#include "layout_properties_provider.h"
#include <wx/intl.h>

namespace gui::layoutproperties {
inline wxString ScaleStatusText(layouts::ScaleStatus status) {
  switch (status) {
  case layouts::ScaleStatus::Resolved: return _("Scale resolved");
  case layouts::ScaleStatus::MissingViewport: return _("Source viewport is missing");
  case layouts::ScaleStatus::AmbiguousViewport: return _("Source viewport reference is ambiguous");
  case layouts::ScaleStatus::InvalidScale: return _("Scale or bar length is invalid");
  }
  return {};
}
inline wxString ScaleViewportName(const layouts::Layout2DViewDefinition &view) {
  const wxString orientations[]{_("Top"), _("Front"), _("Side"), _("Bottom")};
  return wxString::Format(_("2D View #%d (%s, 1:%s)"), view.id, orientations[view.camera.view],
                          wxString::FromUTF8(layouts::FormatScaleDenominator(layouts::ResolveScaleViewport(view).denominator)));
}
struct ScaleSources {
  properties::Choice choice;
  std::vector<int> ids;
};
inline ScaleSources GetScaleSources(const layouts::LayoutDefinition &page, int current) {
  ScaleSources result{{{_("Choose a 2D viewport")}, 0}, {0}};
  for (const auto &view : page.view2dViews) {
    if (layouts::ResolveScaleViewport(view).status != layouts::ScaleStatus::Resolved) continue;
    if (view.id == current) result.choice.selected = static_cast<int>(result.ids.size());
    result.ids.push_back(view.id);
    result.choice.options.push_back(ScaleViewportName(view));
  }
  return result;
}
inline void AddScaleProperties(properties::Sheet &sheet, const layouts::LayoutDefinition &page,
                               const layouts::LayoutScaleAnnotation &item, const Context &context) {
  using namespace properties;
  const auto mapping = layouts::ResolveScaleAnnotation(page, item);
  auto sources = GetScaleSources(page, item.ambiguousSource ? 0 : item.source.id);
  auto &rows = sheet.sections.emplace_back(Section{_("Scale annotation"), {}}).rows;
  rows.push_back({ScaleSource, _("Associated viewport"), std::move(sources.choice), sources.ids.size() > 1});
  rows.push_back({ScaleMode, _("Presentation"), Choice{{_("Scale Label"), _("Scale Bar"),
      _("Scale Label and Scale Bar")}, int(item.presentation)}, true});
  if (mapping.status == layouts::ScaleStatus::Resolved)
    rows.push_back({Info, _("Drawing scale"), wxString::FromUTF8("1:" + layouts::FormatScaleDenominator(mapping.denominator))});
  else
    rows.push_back({Info, _("Status"), ScaleStatusText(mapping.status)});
  if (item.presentation != layouts::ScalePresentation::Bar)
    rows.push_back({ScalePrefix, _("Scale label prefix"), wxString::FromUTF8(item.prefix), true});
  const auto toColor = [](layouts::LayoutColor c) { return wxColour(c[0], c[1], c[2]); };
  const auto distanceUnits = layouts::ScaleDisplayUnits(item.units, context.units);
  const double factor = layouts::ScaleMetersPerUnit(distanceUnits);
  if (layouts::HasScaleBar(item)) {
    rows.push_back({ScaleTwoSided, _("Two-sided"), item.twoSided, true});
    rows.push_back({ScaleVerticalBar, _("Vertical bar"), item.verticalBar, true});
    rows.push_back({ScaleLabelsAbove, item.verticalBar ? _("Labels left of bar") : _("Labels above bar"), item.labelsAbove, true});
    const bool feet = distanceUnits == Units::DistanceUnitSystem::Imperial;
    rows.push_back({ScaleDistance, feet ? _("Represented distance (ft)") : _("Represented distance (m)"),
        (mapping.status == layouts::ScaleStatus::Resolved ? mapping.RepresentedMeters() : item.distanceMeters) / factor,
        mapping.status == layouts::ScaleStatus::Resolved, false, {.decimals = 6, .characters = 12, .increment = 1,
            .minimum = 0.0001 / factor, .maximum = 10000000 / factor}});
    rows.push_back({ScaleUnit, _("Distance units"), Choice{{_("Project units"), _("Metric"),
        _("Imperial")}, int(item.units)}, true});
    rows.push_back({ScaleDivisions, _("Subdivisions"), double(item.subdivisions), true, false,
                    {.decimals = 0, .characters = 3, .minimum = 1, .maximum = 20}});
    if (mapping.status == layouts::ScaleStatus::Resolved) {
      const bool inches = context.units == Units::DistanceUnitSystem::Imperial;
      rows.push_back({Info, inches ? _("Paper length (in)") : _("Paper length (mm)"),
          mapping.length * PaperUnitsPerPoint(context.units), false, false, PaperNumberFormat(context.units)});
    }
    rows.push_back({ScaleHeight, item.verticalBar ? _("Bar width (pt)") : _("Bar height (pt)"), item.barHeight, true, false,
                    {.decimals = 2, .characters = 5, .increment = 0.5, .minimum = 1, .maximum = 100}});
    rows.push_back({ScaleDark, _("Dark segments"), toColor(item.dark), true});
    rows.push_back({ScaleLight, _("Light segments"), toColor(item.light), true});
  }
  rows.push_back({Font, _("Font family"), properties::Font{item.font, false, false}, true});
  rows.push_back({Size, _("Size (pt)"), item.fontSize, true, false,
                  {.decimals = 1, .characters = 4, .minimum = 6, .maximum = 72}});
  rows.push_back({Ink, _("Color"), toColor(item.ink), true});
}

inline bool EditScaleProperties(layouts::LayoutManager &manager, const layouts::LayoutDefinition &page,
    layouts::LayoutElementRef ref, Property property, const properties::Value &value, const Context &context) {
  const auto found = std::ranges::find(page.scaleAnnotations, ref.id, &layouts::LayoutScaleAnnotation::id);
  if (found == page.scaleAnnotations.end()) return false;
  auto item = *found;
  const auto *choice = std::get_if<properties::Choice>(&value);
  const auto *number = std::get_if<double>(&value);
  const auto *text = std::get_if<wxString>(&value);
  const auto *color = std::get_if<wxColour>(&value);
  const auto *font = std::get_if<properties::Font>(&value);
  if (number && !std::isfinite(*number)) return false;
  switch (property) {
  case ScaleSource: {
    const auto sources = GetScaleSources(page, item.ambiguousSource ? 0 : item.source.id);
    if (!choice || choice->selected < 0 || size_t(choice->selected) >= sources.ids.size()) return false;
    if (choice->selected == 0) return sources.choice.selected == 0;
    item.source.id = sources.ids[choice->selected];
    item.ambiguousSource = false;
    break;
  }
  case ScaleMode:
    if (!choice || choice->selected < 0 || choice->selected > 2) return false;
    item.presentation = static_cast<layouts::ScalePresentation>(choice->selected);
    break;
  case ScaleUnit:
    if (!choice || choice->selected < 0 || choice->selected > 2) return false;
    item.units = static_cast<layouts::ScaleUnits>(choice->selected);
    break;
  case ScalePrefix:
    if (!text) return false;
    item.prefix = text->utf8_string();
    break;
  case ScaleDistance: {
    if (!number) return false;
    const auto units = layouts::ScaleDisplayUnits(item.units, context.units);
    const auto factor = layouts::ScaleMetersPerUnit(units);
    const auto scale = layouts::ResolveScaleAnnotation(page, item);
    if (scale.status != layouts::ScaleStatus::Resolved) return false;
    if (std::round(*number * 1e6) == std::round(scale.RepresentedMeters() / factor * 1e6)) return true;
    item.distanceMeters = *number * factor;
    item.paperLengthPt = item.distanceMeters * scale.pointsPerMeter;
    break;
  }
  case ScaleTwoSided: case ScaleVerticalBar: case ScaleLabelsAbove: {
    const auto *flag = std::get_if<bool>(&value);
    if (!flag) return false;
    auto &target = property == ScaleTwoSided ? item.twoSided :
        property == ScaleVerticalBar ? item.verticalBar : item.labelsAbove;
    target = *flag;
    break;
  }
  case ScaleDivisions:
    if (!number || *number < 1 || *number > 20 || std::trunc(*number) != *number) return false;
    item.subdivisions = static_cast<int>(*number);
    break;
  case ScaleHeight:
    if (!number) return false;
    if (std::round(*number * 100) == std::round(item.barHeight * 100)) return true;
    item.barHeight = *number;
    break;
  case Size:
    if (!number) return false;
    if (std::round(*number * 10) == std::round(item.fontSize * 10)) return true;
    item.fontSize = *number;
    break;
  case Font:
    if (!font) return false;
    item.font = font->reference;
    break;
  case Ink: case ScaleDark: case ScaleLight: {
    if (!color || !color->IsOk()) return false;
    auto &target = property == Ink ? item.ink : property == ScaleDark ? item.dark : item.light;
    target = {color->Red(), color->Green(), color->Blue()};
    break;
  }
  default: return false;
  }
  return manager.UpdateScaleAnnotation(page.name, item);
}
} // namespace gui::layoutproperties
