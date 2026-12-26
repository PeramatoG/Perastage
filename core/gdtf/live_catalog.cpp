#include "gdtf/live_catalog.h"

#include <algorithm>

namespace perastage::catalog {
Catalog::Generation::Generation(mvr::gdtf_catalog_parser::GdtfCatalogParseResult data,
                                const Cancel &stop)
    : parsed(std::move(data)), browser(parsed.entries), index(parsed.entries, stop) {
  missing = std::count_if(parsed.entries.begin(), parsed.entries.end(),
                          [](const auto &entry) { return entry.rid.empty(); });
}

Result Catalog::Run(const Request &request, const Input &input, const Cancel &stop) {
  Result result;
  result.error = input.error;
  if (!result.error.empty()) return result;
  auto loaded = input.load(request.operation == kRefresh, stop);
  result.error = loaded.error;
  result.source = loaded.source;
  result.state = loaded.state;
  result.age = loaded.age;
  if (stop() && request.operation != kRefresh) result.error = "cancelled";
  if (!result.error.empty()) return result;
  if (!loaded.data || !loaded.data->parsed.IsUsable()) {
    generation.reset();
    if (result.state != "no_cache") result.state = "unavailable";
    if (request.operation != kStatus) result.error = result.state;
    return result;
  }

  auto &snapshot = *loaded.data;
  result.updatedAt = snapshot.snapshot.updatedAt;
  result.timestamp = snapshot.snapshot.catalogTimestamp;
  result.fingerprint = snapshot.parsed.payloadFingerprint;
  if (!generation || result.fingerprint.empty() ||
      generation->parsed.payloadFingerprint != result.fingerprint) {
    auto next = std::make_unique<Generation>(std::move(snapshot.parsed), stop);
    if (stop()) {
      result.error = "cancelled";
      return result;
    }
    generation = std::move(next);
  }
  const auto &entries = generation->parsed.entries;
  result.records = entries.size();
  result.missingRid = generation->missing;
  if (request.operation == kSearch) {
    const auto matches = generation->browser.Search({request.general, request.manufacturer, request.model});
    result.total = matches.size();
    for (auto i = request.offset; i < matches.size() && result.entries.size() < request.limit; ++i)
      result.entries.push_back(entries[matches[i]]);
    if (request.offset + result.entries.size() < matches.size())
      result.next = request.offset + result.entries.size();
  } else if (request.operation == kRank) {
    auto evidence = input.evidence;
    evidence.catalogSnapshotSource = result.source;
    evidence.catalogUpdatedAt = result.updatedAt;
    evidence.catalogPayloadFingerprint = result.fingerprint;
    evidence.catalogParsedEntryCount = entries.size();
    evidence.catalogPayloadBytes = generation->parsed.payloadBytes;
    matcher::CatalogSearch search(generation->index);
    result.ranking = search.Rank(evidence, stop);
    auto &candidates = result.ranking->candidates;
    if (candidates.size() > request.limit) candidates.resize(request.limit);
  } else if (request.operation == kRevision || request.operation == kDownload) {
    const auto *entry = generation->index.Revision(request.rid);
    if (!entry || request.rid.empty()) result.error = "revision_not_found";
    else if (std::count_if(entries.begin(), entries.end(), [&](const auto &e) {
               return e.rid == request.rid;
             }) != 1) result.error = "duplicate_revision";
    else if (request.operation == kRevision) result.entries.push_back(*entry);
    else if (!entry->downloadable) result.error = "not_downloadable";
    else if (stop()) result.error = "cancelled";
    else {
      Asset asset;
      result.error = input.download(request.rid, asset, stop);
      if (result.error.empty()) {
        if (!asset.profile.usable || asset.id.empty()) result.error = "invalid_package";
        else result.asset = std::move(asset);
      }
    }
  }
  return result;
}
} // namespace perastage::catalog
