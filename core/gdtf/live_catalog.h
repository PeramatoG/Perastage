#pragma once

#include "command/catalog_operation_ids.h"
#include "gdtf_catalog_browser_model.h"
#include "gdtf_catalog_service.h"
#include "gdtf_resolution_resources.h"
#include "../../mvr/gdtf_catalog_index.h"

#include <memory>

namespace perastage::catalog {
namespace matcher = mvr::gdtf_catalog_matcher;
using Cancel = std::function<bool()>;
struct Request {
  std::string operation, rid, fixtureUuid, mode, jobId;
  gdtf_catalog_browser::SearchQuery filter;
  int footprint = 0;
  std::size_t offset = 0, limit = 10;
};
struct Asset {
  std::string id, filename, folder;
  gdtf_resolution::Profile profile;
};
struct Snapshot {
  std::optional<GdtfParsedCatalogSnapshot> data;
  std::string state, source, error;
  long long age = -1;
};
struct Input {
  matcher::GdtfDownloadRequest evidence;
  std::optional<std::string> dictionaryMode;
  std::function<void(Input &, const Cancel &)> prepareRank;
  std::string error;
  std::function<Snapshot(bool refresh, const Cancel &)> load;
  std::function<std::string(const std::string &, Asset &, const Cancel &)> download;
};
struct Result {
  std::string state, source, updatedAt, timestamp, fingerprint, error;
  long long age = -1;
  std::size_t records = 0, missingRid = 0, total = 0;
  std::optional<std::size_t> next;
  std::vector<matcher::GdtfCatalogEntry> entries;
  std::optional<matcher::CandidateRanking> ranking;
  std::optional<Asset> asset;
};

// The indices borrow their generation. Replace the entire generation together.
class Catalog {
  struct Generation {
    mvr::gdtf_catalog_parser::GdtfCatalogParseResult parsed;
    gdtf_catalog_browser::SearchIndex browser;
    matcher::CatalogIndex index;
    std::size_t missing = 0;
    explicit Generation(mvr::gdtf_catalog_parser::GdtfCatalogParseResult, const Cancel &);
  };
  std::unique_ptr<Generation> generation;
public:
  Result Run(const Request &, const Input &, const Cancel &);
};
} // namespace perastage::catalog
