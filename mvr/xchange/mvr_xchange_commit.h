#pragma once

#include "mvr_xchange_payload.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

struct MvrXchangeCommit {
  std::string fileUuid;
  std::string stationUuid;
  std::string fileName;
  std::string comment;
  std::string timestampUtc;
  mvr::xchange::Payload payload;
  std::uint64_t declaredFileSize = 0;
  bool declaredFileSizeSpecified = false;
  int verMajor = 0;
  int verMinor = 0;
  std::vector<std::string> forStationsUuid;
  bool metadataValid = true;

  std::size_t FileSize() const;
};

class MvrXchangeCommitStore {
public:
  explicit MvrXchangeCommitStore(std::size_t maxCommits = 5,
                                 std::size_t maxBytes = 1024ULL * 1024 * 1024);
  bool Add(MvrXchangeCommit commit);
  void Clear() { commits_.clear(); retainedBytes_ = 0; }
  std::optional<MvrXchangeCommit> FindByFileUuid(const std::string &fileUuid) const;
  std::optional<MvrXchangeCommit> Latest() const;
  std::vector<MvrXchangeCommit> List() const;

private:
  std::size_t maxCommits_;
  std::size_t maxBytes_;
  std::size_t retainedBytes_ = 0;
  std::deque<MvrXchangeCommit> commits_;
};
