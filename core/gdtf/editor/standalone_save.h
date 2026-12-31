#pragma once

#include "standalone_gdtf_context.h"

namespace gdtf {

using ProtectedRoots = std::vector<std::filesystem::path>;

// Empty means inaccessible. A missing destination has its own comparable token.
std::string FileVersion(const std::filesystem::path &path);
bool ExternalDestination(const std::filesystem::path &path, const ProtectedRoots &roots);

struct StandaloneSave {
  std::filesystem::path destination;
  std::string openedVersion;
  std::string confirmedVersion;
  ProtectedRoots protectedRoots;
  bool backup = false;
};

// Exercises the same staging and validation without publishing or modifying the draft.
std::string ValidateStandalone(const GdtfEditSession &session, const std::string &openedVersion);

// Returns an empty diagnostic on success. Never accepts or resets a draft.
std::string PublishStandalone(const GdtfEditSession &session, const StandaloneSave &save);

} // namespace gdtf
