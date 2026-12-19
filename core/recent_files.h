// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "filesystem_path_utils.h"
#include "json.hpp"
#include <algorithm>
#include <vector>

namespace recent_files {
using List = std::vector<std::string>;
inline constexpr size_t limit = 10;
inline List Read(const std::string &text) {
  List files;
  const auto entries = nlohmann::json::parse(text, nullptr, false);
  if (entries.is_array())
    for (const auto &entry : entries) {
      if (!entry.is_string()) continue;
      const auto path = entry.get<std::string>();
      if (!path.empty() && path.find('\0') == std::string::npos) files.push_back(path);
      if (files.size() == limit) break;
    }
  return files;
}
inline std::string Write(const List &files) { return nlohmann::json(files).dump(); }

inline void Record(List &files, const std::string &path) {
  if (path.empty()) return;
  std::error_code ec;
  const auto absolute = std::filesystem::absolute(PathUtils::PathFromUtf8(path), ec);
  if (ec) return;
  const auto key = PathUtils::BuildFilesystemIdentityKey(absolute);
  std::erase_if(files, [&](const auto &previous) {
    const auto other = PathUtils::PathFromUtf8(previous);
    return PathUtils::BuildFilesystemIdentityKey(other) == key ||
           PathUtils::AreFilesystemPathsEquivalent(absolute, other, ec);
  });
  files.insert(files.begin(), PathUtils::PathToUtf8(absolute));
  if (files.size() > limit) files.resize(limit);
}
} // namespace recent_files
