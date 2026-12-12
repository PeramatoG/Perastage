/* This file is part of Perastage. */
#pragma once

#include "archive_zip_transfer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace project_archive {
using RequiredEntries = std::map<std::string, const std::vector<std::uint8_t> *>;

// Reopens the finalized ZIP and reads each required payload through the same
// ZIP reader used by project loading. Keep verification memory bounded.
inline bool Verify(const std::filesystem::path &path, RequiredEntries expected) {
#ifdef _WIN32
  wxFileInputStream input(wxString(path.wstring()));
#else
  wxFileInputStream input(wxString::FromUTF8(path.string()));
#endif
  if (!input.IsOk())
    return false;
  using namespace perastage::archive;
  zip::BoundedZip zip(input, ProjectLimits);
  while (auto entry = zip.Next()) {
    const auto name = entry->GetName(wxPATH_UNIX).ToStdString(wxConvUTF8);
    const auto found = expected.find(name);
    if (found == expected.end()) continue;
    const auto &bytes = *found->second;
    std::size_t offset = 0;
    const bool match = zip.Read([&](const char *data, std::size_t count) {
      const auto *begin = reinterpret_cast<const std::uint8_t *>(data);
      if (count > bytes.size() - offset ||
          !std::equal(begin, begin + count, bytes.data() + offset))
        return false;
      offset += count;
      return true;
    }, bytes.size());
    if (!match || offset != bytes.size()) return false;
    expected.erase(found);
  }
  return expected.empty() && zip.Good();
}
} // namespace project_archive
