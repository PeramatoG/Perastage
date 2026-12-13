// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

namespace layouts {

struct OrthographicBasis {
  int horizontal = 0;
  int vertical = 1;
  int normal = 2;
  double horizontalSign = 1;
};

// Numeric orientations match the serialized Top, Front, Side and Bottom order.
constexpr OrthographicBasis GetOrthographicBasis(int orientation) {
  switch (orientation) {
  case 1: return {0, 2, 1, 1};
  case 2: return {1, 2, 0, -1};
  case 3: return {0, 1, 2, -1};
  default: return {};
  }
}

} // namespace layouts
