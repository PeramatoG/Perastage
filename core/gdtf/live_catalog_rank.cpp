#include "gdtf/live_catalog.h"
#include "filesystem_path_utils.h"
#include "gdtfdictionary.h"
#include "../../mvr/fixture_share_requests.h"

namespace perastage::catalog {
void PrepareRank(Input &input, const Request &request, const MvrScene &scene,
                 matcher::MatchingPolicy policy) {
  mvr::SceneReadGdtfConflict row;
  if (!request.fixtureUuid.empty()) {
    if (!scene.fixtures.contains(request.fixtureUuid)) {
      input.error = "fixture_not_found";
      return;
    }
    row = mvr::BuildFixtureShareRequests(scene, {request.fixtureUuid}).rows.at(0);
  } else {
    row.fixtureName = request.model;
    row.type = row.fixtureName;
    row.modeName = request.mode;
    row.manufacturer = request.manufacturer;
    row.footprint = request.footprint;
  }
  const auto file = GdtfDictionary::GetActiveDictionaryFilePath();
  input.prepareRank = [file, row, policy, leases = scene.runtimeResourceLeases](
      Input &job, const Cancel &stop) mutable {
    // The resource leases pin imported files across project switches.
    (void)leases;
    auto entry = GdtfDictionary::LookupReadOnly(file, row.fixtureName);
    if (entry && !entry->path.empty()) job.dictionaryMode = entry->mode;
    if (!row.mvrPath.empty() && !stop()) {
      const auto profile = gdtf_resolution::ReadProfile(PathUtils::PathFromUtf8(row.mvrPath), stop);
      if (profile.usable) {
        row.manufacturer = profile.manufacturer;
        row.fixtureName = profile.model;
        row.fixtureTypeId = profile.fixtureTypeId;
        for (const auto &mode : profile.modes)
          if (mode.name == row.modeName && !mode.unsupportedBreaks) row.footprint = mode.footprint;
      }
    }
    job.evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
        {row.type, row.fixtureName, row.requestedFixtureName, row.manufacturer,
         row.fixtureTypeId, row.modeName, row.footprint});
    job.evidence.patchCapacity = row.patchCapacity;
    job.evidence.policy = policy;
  };
}
} // namespace perastage::catalog
