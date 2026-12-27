// This file is part of Perastage. License: GPL-3.0-or-later.
#include "dimension_properties.h"

#include "dimension_project.h"
#include "table_cell_input.h"
#include "units/units.h"
#include "../viewer_common/dimension_snapshot.h"

#include <wx/intl.h>
#include <wx/numformatter.h>

namespace gui::dimension_properties {
namespace {
using namespace properties;

::Units::DistanceUnitSystem UnitSystem(const ConfigManager &config) {
  // Editing uses project coordinates. The annotation's unit override only
  // controls the text drawn on the sheet.
  return ::Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
}

double Number(const dimensions::LinearDimension &d, int field) {
  if (field >= AX && field <= AZ) return d.first[field - AX];
  if (field >= BX && field <= BZ) return d.second[field - BX];
  switch (field) {
  case Distance: return dimensions::Measure(d)->metres;
  case Offset: return d.offset;
  case Precision: return d.precision;
  case TextSize: return d.textSize;
  case LineWidth: return d.lineWidth;
  default: return 0;
  }
}

bool IsLength(int field) { return field >= Distance && field <= Offset; }

double Display(const ConfigManager &config, const dimensions::LinearDimension &d, int field) {
  const auto number = Number(d, field);
  if (!IsLength(field)) return number;
  return ::Units::DistanceMillimetersToDisplay(number * 1000.0,
                                                UnitSystem(config));
}

wxString LengthSuffix(const ConfigManager &config) {
  return wxString::FromUTF8(::Units::DistanceUnitSuffix(UnitSystem(config)));
}

Row Scalar(const ConfigManager &config, const dimensions::LinearDimension &d, int field, wxString label) {
  if (IsLength(field))
    label += " (" + LengthSuffix(config) + ")";
  Row row{field, label, Display(config, d, field), true};
  row.number.decimals = field == Precision ? 0 : IsLength(field) ? ::Units::GeometryDecimals(UnitSystem(config)) : 2;
  if (IsLength(field)) row.number.geometryUnits = UnitSystem(config);
  row.number.increment = field == Precision ? 1 : IsLength(field) ? 0.01 : 0.1;
  row.number.minimum = field == Precision ? 0 : field == TextSize ? 3 : field == LineWidth ? 0.1
                          : field == Distance ? 0.0001 : -dimensions::kCoordinateLimit;
  row.number.maximum = field == Precision ? 6 : field == TextSize ? 72 : field == LineWidth ? 10
                          : dimensions::kCoordinateLimit;
  return row;
}

wxColour ToColour(dimensions::Color c) { return {c[0], c[1], c[2]}; }

Sheet Single(const ConfigManager &config, const dimensions::LinearDimension &d) {
  ReferenceChoice layer{{}, dimensions::EffectiveLayer(config.GetScene(), d), {}};
  const auto noLayer = layerdomain::DefaultLayerUuid();
  layer.options.push_back({_("No Layer"), noLayer});
  for (const auto &[id, entry] : config.GetScene().layers)
    if (id != noLayer)
      layer.options.push_back({wxString::FromUTF8(layerdomain::PresentationName(config.GetScene(), id)), id});
  std::sort(layer.options.begin() + 1, layer.options.end(),
            [](const auto &a, const auto &b) { return a.label < b.label; });
  const auto name = d.name.empty() ? _("Dimension") : wxString::FromUTF8(d.name);
  return {0, name, {
      {_("General"), {{Name, _("Name"), wxString::FromUTF8(d.name), true},
                      {dimensions::fields::Layer, _("Layer"), std::move(layer), true, false, {}, "dimension.layer"},
                      {Kind, _("Type"), Choice{{_("Horizontal"), _("Vertical"), _("Aligned")}, static_cast<int>(d.kind)}, true},
                      {Plane, _("Plane"), Choice{{"XY", "XZ", "YZ"}, static_cast<int>(d.plane)}, true}}},
      {_("Geometry"), {Scalar(config, d, Distance, _("Measured distance")),
                       Scalar(config, d, AX, _("First point X")), Scalar(config, d, AY, _("First point Y")),
                       Scalar(config, d, AZ, _("First point Z")), Scalar(config, d, BX, _("Second point X")),
                       Scalar(config, d, BY, _("Second point Y")), Scalar(config, d, BZ, _("Second point Z")),
                       Scalar(config, d, Offset, _("Line offset"))}},
      {_("Units"), {{dimensions::fields::Units, _("Units"), Choice{{_("Project units"), _("Metric"), _("Imperial")}, static_cast<int>(d.units)}, true},
                    Scalar(config, d, Precision, _("Decimal places"))}},
      {_("Appearance"), {{Visible, _("Visible"), d.visible, true},
                         {dimensions::fields::Font, _("Font family"), properties::Font{d.font, false, false}, true},
                         Scalar(config, d, TextSize, _("Text size (pt)")),
                         {TextColor, _("Text color"), ToColour(d.textColor), true},
                         Scalar(config, d, LineWidth, _("Line width (pt)")),
                         {LineColor, _("Line color"), ToColour(d.lineColor), true},
                         {Alignment, _("Text alignment"), Choice{{_("Center"), _("Start"), _("End")},
                                                               static_cast<int>(d.textAlignment)}, true}}}
  }};
}
} // namespace

double SortNumber(const dimensions::LinearDimension &d, int field) { return Number(d, field); }

wxString CellText(const ConfigManager &config, const dimensions::LinearDimension &d, int field) {
  switch (field) {
  case Name: return d.name.empty() ? _("Dimension") : wxString::FromUTF8(d.name);
  case dimensions::fields::Layer: return wxString::FromUTF8(layerdomain::PresentationName(
      config.GetScene(), dimensions::EffectiveLayer(config.GetScene(), d)));
  case Kind: {
    const std::array names{_("Horizontal"), _("Vertical"), _("Aligned")};
    return names[static_cast<int>(d.kind)];
  }
  case Plane: return wxString::FromUTF8(std::array{"XY", "XZ", "YZ"}[static_cast<int>(d.plane)]);
  case dimensions::fields::Units: {
    const std::array names{_("Project units"), _("Metric"), _("Imperial")};
    return names[static_cast<int>(d.units)];
  }
  case Alignment: {
    const std::array names{_("Center"), _("Start"), _("End")};
    return names[static_cast<int>(d.textAlignment)];
  }
  case Visible: return d.visible ? _("Yes") : _("No");
  case dimensions::fields::Font: return wxString::FromUTF8(d.font);
  case TextColor: return ToColour(d.textColor).GetAsString(wxC2S_HTML_SYNTAX);
  case LineColor: return ToColour(d.lineColor).GetAsString(wxC2S_HTML_SYNTAX);
  case Uuid: return wxString::FromUTF8(d.id);
  default: {
    const auto row = Scalar(config, d, field, {});
    auto text = wxNumberFormatter::ToString(row.number.Presented(std::get<double>(row.value)), row.number.decimals,
                                            wxNumberFormatter::Style_None);
    if (IsLength(field) && field != Distance) text += " " + LengthSuffix(config);
    return text;
  }
  }
}

properties::Sheet Read(const ConfigManager &config, std::span<const std::string> ids) {
  const auto &document = viewer_common::DimensionSnapshot(config);
  std::optional<Sheet> result;
  bool editable = true;
  for (const auto &id : ids) {
    const auto entry = std::ranges::find(document.records, id, &dimensions::LinearDimension::id);
    if (entry == document.records.end()) return {};
    editable &= dimensions::Editable(config, *entry);
    auto next = Single(config, *entry);
    if (!result) {
      result = std::move(next);
      continue;
    }
    for (std::size_t section = 0; section < next.sections.size(); ++section) {
      for (std::size_t row = 0; row < next.sections[section].rows.size(); ++row) {
        auto &target = result->sections[section].rows[row];
        const auto &other = next.sections[section].rows[row];
        if (target.value != other.value || target.label != other.label) {
          const bool sharedNumeric = target.editable && target.label == other.label &&
              (std::holds_alternative<double>(target.value) || std::holds_alternative<double>(other.value));
          target.value = _("Mixed");
          target.editable = sharedNumeric;
        }
      }
    }
  }
  if (!result) return {};
  if (ids.size() > 1) result->title = wxString::Format(_("Dimensions (%zu)"), ids.size());
  for (auto &section : result->sections)
    for (auto &row : section.rows) row.editable &= editable;
  return std::move(*result);
}

bool Apply(ConfigManager &config, std::span<const std::string> ids, int field, const Value &value) {
  std::size_t index = 0;
  return dimensions::EditProject(config, ids, [&](dimensions::LinearDimension &d) {
    if (field == Name) {
      if (const auto *name = std::get_if<wxString>(&value)) { d.name = name->ToStdString(wxConvUTF8); return true; }
      return false;
    }
    if (field == dimensions::fields::Layer) {
      const auto *selected = std::get_if<ReferenceSelection>(&value);
      if (!selected || (selected->id != layerdomain::DefaultLayerUuid() &&
                        !layerdomain::FindLayer(config.GetScene(), selected->id))) return false;
      d.layerUuid = selected->id;
      return true;
    }
    if (field == dimensions::fields::Font) {
      const auto *font = std::get_if<properties::Font>(&value);
      if (!font || font->reference.empty()) return false;
      d.font = font->reference;
      return true;
    }
    if (field == Visible) {
      if (const auto *visible = std::get_if<bool>(&value)) { d.visible = *visible; return true; }
      return false;
    }
    if (field == TextColor || field == LineColor) {
      const auto *color = std::get_if<wxColour>(&value);
      if (!color || !color->IsOk()) return false;
      (field == TextColor ? d.textColor : d.lineColor) = dimensions::Color{color->Red(), color->Green(), color->Blue()};
      return true;
    }
    if (field == Kind || field == Plane || field == dimensions::fields::Units || field == Alignment) {
      const auto *choice = std::get_if<Choice>(&value);
      if (!choice || choice->selected < 0 || choice->selected > 2) return false;
      switch (field) {
      case Kind: d.kind = static_cast<dimensions::Kind>(choice->selected); break;
      case Plane: d.plane = static_cast<dimensions::Plane>(choice->selected); break;
      case dimensions::fields::Units: d.units = static_cast<dimensions::Units>(choice->selected); break;
      case Alignment: d.textAlignment = static_cast<dimensions::TextAlignment>(choice->selected); break;
      }
      return true;
    }
    const auto spec = Scalar(config, d, field, {});
    const auto current = std::get<double>(spec.value);
    double number = 0;
    if (const auto *text = std::get_if<wxString>(&value)) {
      wxString numeric = *text;
      if (IsLength(field))
        numeric.EndsWith(" " + LengthSuffix(config), &numeric);
      numeric.Trim().Trim(false);
      const auto presented = wxNumberFormatter::ToString(
          spec.number.Presented(current), spec.number.decimals, wxNumberFormatter::Style_None);
      double shown;
      if (numeric == presented ||
          (IsLength(field) && wxNumberFormatter::FromString(presented, &shown) &&
           wxNumberFormatter::FromString(numeric, &number) && number == shown)) {
        ++index;
        return true;
      }
      if (!wxNumberFormatter::FromString(numeric, &number)) {
        const auto parsed = scene_tables::ParseNumericInput(numeric);
        if (!parsed) return false;
        number = scene_tables::RangeValue(*parsed, index, ids.size());
        if (parsed->relative) number += current;
      }
      ++index;
    } else if (const auto *numberValue = std::get_if<double>(&value)) {
      number = *numberValue;
    } else if (const auto *step = std::get_if<NumberStep>(&value)) {
      number = current + step->direction * spec.number.increment;
    } else return false;
    if (!std::isfinite(number) || number < spec.number.minimum || number > spec.number.maximum ||
        (field == Precision && std::trunc(number) != number)) return false;
    if (IsLength(field))
      number = ::Units::DistanceDisplayToMillimeters(number, UnitSystem(config))
               / 1000.0;
    if (field >= AX && field <= AZ) d.first[field - AX] = number;
    else if (field >= BX && field <= BZ) d.second[field - BX] = number;
    else if (field == Distance) return dimensions::SetDistance(d, number);
    else if (field == Offset) d.offset = number;
    else if (field == Precision) d.precision = static_cast<int>(number);
    else if (field == TextSize) d.textSize = number;
    else if (field == LineWidth) d.lineWidth = number;
    else return false;
    return true;
  });
}
} // namespace gui::dimension_properties
