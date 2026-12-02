/* This file is part of Perastage. */
#pragma once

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
  wxZipInputStream zip(input);
  std::unique_ptr<wxZipEntry> entry;
  std::array<std::uint8_t, 64 * 1024> buffer{};
  while ((entry.reset(zip.GetNextEntry()), entry)) {
    const auto name = entry->GetName(wxPATH_UNIX).ToStdString(wxConvUTF8);
    const auto found = expected.find(name);
    if (found == expected.end())
      continue;
    const auto &bytes = *found->second;
    std::size_t offset = 0;
    while (offset < bytes.size()) {
      const auto count = std::min(buffer.size(), bytes.size() - offset);
      zip.Read(buffer.data(), count);
      if (zip.LastRead() != count ||
          !std::equal(buffer.data(), buffer.data() + count, bytes.data() + offset))
        return false;
      offset += count;
    }
    zip.Read(buffer.data(), 1);
    if (zip.LastRead() != 0 || zip.GetLastError() == wxSTREAM_READ_ERROR)
      return false;
    expected.erase(found);
  }
  return expected.empty() && zip.Eof();
}
} // namespace project_archive
