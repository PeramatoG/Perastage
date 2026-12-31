/* This file is part of Perastage. */
#pragma once
#include "mvr_import_types.h"
#include "mvr_import_resource_resolver.h"
#include "fixture_network_reference.h"
#include "filesystem_path_utils.h"
#include <algorithm>
#include <unordered_set>

namespace mvr {
// A resolution choice is tentative until the instance accepts the profile
// and its resource is owned by the scene. Roll back only binding fields.
struct ImportedBinding {
  std::string spec, mode, type, hash, confirmedMode, confirmedType;
  gdtf_package::Provenance package;
  bool available;

  explicit ImportedBinding(const Fixture &f, MvrImportResourceResolver &resources)
      : spec(f.gdtfSpec), mode(f.gdtfMode), type(f.typeName),
        hash(f.confirmedProfileHash), confirmedMode(f.confirmedProfileMode),
        confirmedType(f.confirmedProfileType), package(f.package),
        available(!spec.empty() && resources.FixtureMetadata(
            resources.ResolveGdtfPath(spec)).hasProperties) {}

  void Restore(Fixture &f) const {
    f.gdtfSpec = spec;
    f.gdtfMode = mode;
    f.typeName = type;
    f.package = package;
    f.confirmedProfileHash = hash;
    f.confirmedProfileMode = confirmedMode;
    f.confirmedProfileType = confirmedType;
  }
};

template <class Select>
bool ResolveBindings(MvrImportResult &result, MvrImportResourceResolver &resources,
                     Select select, size_t &availableCount, std::string &error) {
  std::unordered_map<std::string, ImportedBinding> originals;
  std::unordered_set<std::string> available, applied;
  auto &fixtures = result.scene.fixtures;
  for (const auto &[id, f] : fixtures)
    if (originals.try_emplace(id, f, resources).first->second.available)
      available.insert(f.gdtfSpec);
  availableCount = available.size();
  select();
  for (auto &[id, f] : fixtures) {
    const auto &original = originals.at(id);
    if (f.gdtfSpec != original.spec || f.gdtfMode != original.mode) {
      // Validate the same archive the ownership service will retain.
      const auto path = resources.ResolveScenePath(f.gdtfSpec);
      const auto &metadata = resources.FixtureMetadata(PathUtils::PathToUtf8(path));
      const auto &modes = metadata.modeNames;
      std::string reason;
      if (!metadata.hasProperties)
        reason = "Missing or unreadable profile";
      else if (!f.gdtfMode.empty() && std::count(modes.begin(), modes.end(), f.gdtfMode) != 1)
        reason = "Missing or ambiguous mode";
      else if (auto check = fixture_network::InspectReferences(f, path); !check)
        reason = check.detail;
      const auto detail = id + " " + f.gdtfSpec + " / " + f.gdtfMode +
          " revision=" + f.package.revisionId;
      if (reason.empty()) {
        result.diagnostics.push_back({"gdtf_applied", "Validated and applied " + detail});
        applied.insert(id);
        continue;
      }
      result.diagnostics.push_back({"gdtf_binding_rejected", detail + " " + reason});
      original.Restore(f);
    }
    if (!original.available) {
      if (f.originalMvrGdtfSpec.empty()) f.originalMvrGdtfSpec = f.gdtfSpec;
      f.gdtfSpec.clear();
      if (!f.originalMvrGdtfSpec.empty())
        result.diagnostics.push_back({"gdtf_unresolved", id + " " + f.originalMvrGdtfSpec + " / " + f.gdtfMode});
    }
  }
  if (!resources.RetainSceneGdtfs(result.scene, error)) return false;
  for (const auto &id : applied) {
    auto &f = fixtures.at(id);
    if (!f.gdtfSpec.empty()) {
      result.diagnostics.push_back({"gdtf_retained", id + " " + f.gdtfSpec + " / " + f.gdtfMode});
      continue;
    }
    const auto &original = originals.at(id);
    original.Restore(f);
    if (!original.available) f.gdtfSpec.clear();
    error += "Restored source for " + id + "\n";
  }
  if (!error.empty()) result.diagnostics.push_back({"gdtf_retention_failed", error});
  return true;
}
} // namespace mvr
