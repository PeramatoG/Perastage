// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "filesystem_path_utils.h"
#include "project_archive_publication.h"

#include <filesystem>
#include <fstream>
#include <wx/filename.h>

namespace user_preferences {
inline bool SaveAtomically(const std::filesystem::path &target, const auto &serialize) {
  if (target.empty())
    return false;
  const auto prefix = PathUtils::PathToUtf8(target.parent_path() / "user_config.");
  const auto file = wxFileName::CreateTempFileName(wxString::FromUTF8(prefix));
  if (file.empty())
    return false;
  const auto temporary = PathUtils::PathFromUtf8(file.ToUTF8().data());
  struct Cleanup {
    const std::filesystem::path &path;
    ~Cleanup() {
      std::error_code ignored;
      std::filesystem::remove(path, ignored);
    }
  } cleanup{temporary};
  std::ofstream out(temporary, std::ios::binary);
  if (!out || !serialize(out))
    return false;
  out.close();
  std::string error;
  return out.good() && project_archive::Publish(temporary, target, error);
}
} // namespace user_preferences
