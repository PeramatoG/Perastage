// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "fixturetable/fixture_table_parser.h"
#include "properties/scene_properties.h"
#include "units/units.h"
#include <cmath>

namespace gui::scene_tables {
struct NumericInput {
  double first = 0;
  std::optional<double> last;
  bool relative = false;
  bool sequential = false;
};

inline std::optional<NumericInput> ParseNumericInput(const wxString &input) {
  NumericInput result;
  const auto parse = [](const wxString &text, double &number) {
    return text.ToDouble(&number) && std::isfinite(number);
  };
  if (input.StartsWith("++") || input.StartsWith("--")) {
    if (!parse(input.Mid(2), result.first))
      return std::nullopt;
    if (input.StartsWith("--"))
      result.first = -result.first;
    result.relative = true;
    return result;
  }

  const auto range = FixtureTableParser::SplitRangeParts(input);
  if (range.parts.empty() || range.parts.size() > 2 ||
      (range.usedSeparator && range.parts.size() == 1 && !range.trailingSeparator) ||
      !parse(range.parts[0], result.first))
    return std::nullopt;
  if (range.parts.size() == 2) {
    double last = 0;
    if (!parse(range.parts[1], last))
      return std::nullopt;
    result.last = last;
  } else {
    result.sequential = range.usedSeparator && range.trailingSeparator;
  }
  return result;
}

inline double RangeValue(const NumericInput &input, std::size_t index, std::size_t count) {
  double display = input.first;
  if (count > 1 && input.last)
    display = std::lerp(display, *input.last, static_cast<double>(index) / (count - 1));
  else if (input.sequential)
    display += index;
  return display;
}

inline double WorldCoordinate(const NumericInput &input, std::size_t index,
                       std::size_t count, double before,
                       Units::DistanceUnitSystem units) {
  const double display = RangeValue(input, index, count);
  const double mm = Units::DistanceDisplayToMillimeters(display, units);
  if (input.relative)
    return before + mm;

  // The table displays rounded units. Accepting its displayed value preserves
  // the full stored coordinate.
  const auto authoredText = Units::FormatDistanceFromMillimeters(
      before, units, Units::ValueFormatContext::Table);
  if (const auto authored = Units::ParseDistanceToMillimeters(authoredText, units);
      authored && *authored == mm)
    return before;
  return mm;
}

inline std::optional<perastage::query::PropertyValue> ParseCell(
    const perastage::query::PropertyDescriptor &field, const wxString &input,
    const perastage::query::PropertyValue &before, std::size_t index,
    std::size_t count, Units::DistanceUnitSystem units) {
  using namespace perastage::query;
  if (field.type == ValueType::Text && field.access == Access::Direct)
    return input.utf8_string();
  const auto *number = std::get_if<double>(&before);
  if (!number || field.type != ValueType::Number) return {};
  const auto parsed = ParseNumericInput(wxString(input).Trim().Trim(false));
  if (!parsed) return {};
  if (field.dimension == Dimension::Distance && field.access == Access::Direct)
    return WorldCoordinate(*parsed, index, count, *number, units);
  if (field.dimension != Dimension::Angle || !RotationComponent(field.id)) return {};
  const double angle = RangeValue(*parsed, index, count);
  if (parsed->relative) return *number + angle;
  double displayed = 0;
  if (wxString::Format("%.2f", *number).ToDouble(&displayed) && displayed == angle)
    return *number;
  return angle;
}

inline std::optional<wxString> FormatCell(const perastage::query::PropertyDescriptor &field,
    const perastage::query::PropertyValue &value, Units::DistanceUnitSystem units) {
  using namespace perastage::query;
  if (const auto *text = std::get_if<std::string>(&value); text && field.type == ValueType::Text)
    return wxString::FromUTF8(*text);
  const auto *number = std::get_if<double>(&value);
  if (!number || field.type != ValueType::Number) return {};
  if (field.dimension == Dimension::Distance)
    return wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
        *number, units, Units::ValueFormatContext::Table));
  if (field.dimension == Dimension::Angle) return wxString::Format("%.2f", *number);
  return {};
}
} // namespace gui::scene_tables
