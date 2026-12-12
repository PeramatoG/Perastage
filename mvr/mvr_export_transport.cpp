/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "mvr_export_transport.h"

#include "runtime_storage.h"
#include "filesystem_path_utils.h"

#include <filesystem>
#include <fstream>

namespace mvr_export_transport {
namespace fs = std::filesystem;

// Writes an archive to temporary storage and returns its bytes.
Result WriteToBuffer(const FileWriter &writer, std::vector<uint8_t> &outBytes,
                     std::uintmax_t maxBytes) {
  outBytes.clear();
  runtime_storage::TemporaryWorkspace workspace("mvr-export-buffer");
  if (!workspace.IsValid())
    return {false, false, "CreateWorkspace", "export-buffer.mvr", {},
            "MVR export could not create its temporary archive workspace."};

  const fs::path archivePath = workspace.Path() / "export-buffer.mvr";
  const auto utf8Path = PathUtils::PathToUtf8(archivePath);
  if (!writer(utf8Path))
    return {false, true};

  std::error_code error;
  const auto size = fs::exists(archivePath, error) && !error
                        ? fs::file_size(archivePath, error)
                        : 0;
  if (error || size == 0)
    return {false, false, "ReadBufferArchive", "export-buffer.mvr",
            utf8Path,
            "MVR export-to-buffer produced an empty or unreadable file '" +
                utf8Path + "' size=" + std::to_string(size)};

  if (size > maxBytes || size > outBytes.max_size() ||
      size > static_cast<std::uintmax_t>(std::numeric_limits<std::streamsize>::max()))
    return {false, false, "ReadBufferArchive", "export-buffer.mvr", utf8Path,
            "The exported MVR exceeds the memory publishing limit."};

  std::ifstream input(archivePath, std::ios::binary);
  if (!input.is_open())
    return {false, false, "ReadBufferArchive", "export-buffer.mvr",
            utf8Path, "MVR export-to-buffer could not open " + utf8Path};
  outBytes.resize(static_cast<std::size_t>(size));
  if (!input.read(reinterpret_cast<char *>(outBytes.data()), static_cast<std::streamsize>(size))) {
    outBytes.clear();
    return {false, false, "ReadBufferArchive", "export-buffer.mvr",
            utf8Path, "MVR export-to-buffer failed to read payload from " + utf8Path};
  }
  return {true};
}

} // namespace mvr_export_transport
