// This file is part of Perastage. License: GPL-3.0-or-later.
#include "projectutils.h"

std::filesystem::path ProjectUtils::ResolveResourcePath(const std::filesystem::path &relative) {
  return std::filesystem::path(PERASTAGE_TEST_OUTLINE_RESOURCE_ROOT) / relative;
}
