#pragma once

#include "command/catalog_operation_ids.h"
#include <cstddef>
#include <functional>
#include <string>

namespace perastage::catalog {
using Cancel = std::function<bool()>;
struct Request {
  std::string operation, rid, fixtureUuid, mode, jobId;
  std::string general, manufacturer, model;
  int footprint = 0;
  std::size_t offset = 0, limit = 10;
};

// Only the typed request and bounded result cross the live execution boundary.
// The host prepares an owned task before leaving the main thread.
struct JobResult {
  std::string error, payload;
};
struct Job {
  std::string error;
  std::function<JobResult(const Cancel &)> run;
};
} // namespace perastage::catalog
