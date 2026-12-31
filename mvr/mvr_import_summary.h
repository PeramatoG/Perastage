/* This file is part of Perastage. */
#pragma once
#include "mvr_import_types.h"
#include <map>
#include <string_view>

namespace mvr {
enum class Finding { Completed, Conflict, Invalid, Empty, Symbol, Retained,
                     Applied, Missing, Rejected, Warning, Error };
inline Finding Classify(std::string_view code) {
  if (code == "fixture_id_completed") return Finding::Completed;
  if (code == "fixture_id_conflict") return Finding::Conflict;
  if (code == "fixture_id_invalid") return Finding::Invalid;
  if (code == "empty_network" || code == "empty_protocol") return Finding::Empty;
  if (code == "symbol_identity_recovery") return Finding::Symbol;
  if (code == "gdtf_applied") return Finding::Applied;
  if (code == "gdtf_retained") return Finding::Retained;
  if (code == "gdtf_unresolved") return Finding::Missing;
  if (code == "gdtf_binding_rejected") return Finding::Rejected;
  if (code == "native_reader" || code == "gdtf_retention_failed") return Finding::Error;
  return Finding::Warning;
}

struct ImportSummary {
  std::map<Finding, int> counts;
  int assignments = 0;
  explicit ImportSummary(const std::vector<MvrImportDiagnostic> &issues, const MvrScene *scene) {
    for (const auto &issue : issues) ++counts[Classify(issue.code)];
    if (scene)
      for (const auto &[id, f] : scene->fixtures)
        if (f.dmxAddresses) assignments += static_cast<int>(f.dmxAddresses->entries.size());
  }
};
} // namespace mvr
