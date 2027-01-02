/* This file is part of Perastage. */
#include "patch/automatic_footprint.h"
#include "patch/fixture_breaks.h"
#include "filesystem_path_utils.h"
#include "gdtf_archive_reader.h"

namespace dmx_patch {
int AutomaticWidth(const std::string &path, const std::string &mode) {
  if (path.empty() || mode.empty()) return -1;
  const auto archive = gdtf::ReadGdtfArchive(PathUtils::PathFromUtf8(path));
  if (!archive.Success()) return -1;
  const auto document = gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml);
  Allocation allocation;
  if (!ResolveAllocation(document, mode, allocation) || allocation.unresolved ||
      allocation.offsets.size() != 1 || !allocation.offsets.contains("0")) return -1;
  return *allocation.offsets.at("0").rbegin();
}
}
