// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "gdtf_package.h"

namespace gdtf_package {
// Some Share filenames still contain encoded manufacturer/model/revision
// separators after HTTP decoding. Never URL-decode arbitrary path content.
inline std::string ShareName(std::string_view input) {
  auto name = SafeName(input);
  const auto first = name.find("%40");
  if (first == name.npos || first == 0 || name.find('@') != name.npos)
    return name;
  const auto second = name.find("%40", first + 3);
  if (second == name.npos || second == first + 3 || second + 3 >= name.size() - 5 ||
      name.find("%40", second + 3) != name.npos)
    return name;
  name.replace(second, 3, "@");
  name.replace(first, 3, "@");
  return name;
}
} // namespace gdtf_package
