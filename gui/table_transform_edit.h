// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "matrixutils.h"
#include "units/units.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <wx/dataview.h>

namespace gui {
inline wxString FormatTableAngle(double degrees) {
  return wxString::Format("%.1f", std::abs(degrees) < 0.05 ? 0.0 : degrees);
}

template <class Column>
Matrix ReadTableTransform(const wxDataViewListCtrl &table, unsigned row,
                          const Matrix &original, Units::DistanceUnitSystem units,
                          int editedColumn) {
  constexpr Column positions[] = {Column::PositionX, Column::PositionY, Column::PositionZ};
  constexpr Column rotations[] = {Column::Yaw, Column::Pitch, Column::Roll};
  const auto reads = [editedColumn](Column column) {
    return editedColumn == wxNOT_FOUND || editedColumn == static_cast<int>(column);
  };
  const auto read = [&](Column column) {
    wxVariant cell;
    table.GetStore()->GetValueByRow(cell, row, static_cast<int>(column));
    return cell.GetString();
  };
  const auto valid = [](double number) {
    return std::isfinite(number) && std::abs(number) <= std::numeric_limits<float>::max();
  };
  Matrix result = original;
  const bool readsRotation = std::any_of(std::begin(rotations), std::end(rotations), reads);
  if (!readsRotation && std::none_of(std::begin(positions), std::end(positions), reads))
    return result;
  auto euler = readsRotation ? MatrixUtils::MatrixToEuler(original)
                             : decltype(MatrixUtils::MatrixToEuler(original)){};
  bool rotationChanged = false;
  constexpr auto context = Units::ValueFormatContext::Table;
  const auto degree = wxString::FromUTF8("\xC2\xB0");
  for (unsigned axis = 0; axis < 3; ++axis) {
    if (reads(positions[axis])) {
      const auto text = read(positions[axis]);
      const auto formatted = Units::FormatDistanceFromMillimeters(original.o[axis], units, context);
      const auto parsed = Units::ParseDistanceToMillimeters(std::string(text.ToUTF8()), units);
      if (parsed && valid(*parsed) &&
          Units::FormatDistanceFromMillimeters(*parsed, units, context) != formatted)
        result.o[axis] = static_cast<float>(*parsed);
    }
    if (reads(rotations[axis])) {
      auto text = read(rotations[axis]).Trim();
      if (text.EndsWith(degree)) text.RemoveLast();
      double parsed;
      if (text.ToDouble(&parsed) && valid(parsed) &&
          FormatTableAngle(parsed) != FormatTableAngle(euler[axis])) {
        euler[axis] = parsed;
        rotationChanged = true;
      }
    }
  }
  if (rotationChanged)
    result = MatrixUtils::ReplaceOrientation(
        result, MatrixUtils::EulerToMatrix(euler[0], euler[1], euler[2]));
  return result;
}

inline bool TableTransformChanged(const Matrix &a, const Matrix &b) {
  for (unsigned axis = 0; axis < 3; ++axis)
    if (a.u[axis] != b.u[axis] || a.v[axis] != b.v[axis] ||
        a.w[axis] != b.w[axis] || a.o[axis] != b.o[axis])
      return true;
  return false;
}
} // namespace gui
