// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <sstream>
#include <string>
#include <vector>

namespace mvr {
inline std::string FixtureExportSummary(
    int real, int dummy, std::size_t provisional,
    const std::vector<std::string> &examples) {
  std::ostringstream summary;
  summary << "MVR export fixture GDTF diagnostics: real=" << real
          << ", dummyFallback=" << dummy
          << ", provisionalBindings=" << provisional;
  for (std::size_t i = 0; i < examples.size(); ++i)
    summary << (i == 0 ? ", dummyExamples=" : "; ") << examples[i];
  return summary.str();
}
} // namespace mvr
