#include "symbols/fixture_symbol_operation_counters.h"
#include "archive_zip_entry_reader.h"
#include "archive_zip_transfer.h"

#include "wx_path_utils.h"

#include <algorithm>
#include <memory>
#include <unordered_map>

#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace perastage::archive::zip {
namespace {

// Reads one validated local ZIP record with all-or-nothing limit semantics.
template <typename InputStream>
EntryReadResult ReadEntryFromStream(InputStream &input,
                                    const DirectoryEntry &expected,
                                    std::uint64_t maxBytes) {
  BoundedZip zip(input, ProjectLimits);
  while (auto entry = zip.Next()) {
    if (entry->GetOffset() < 0 ||
        static_cast<std::uint64_t>(entry->GetOffset()) != expected.localHeaderOffset)
      continue;
    if (entry->IsDir() != expected.directory)
      return {EntryReadStatus::ReadFailed, {}};
    EntryReadResult result{EntryReadStatus::Success, {}};
    const auto append = [&](const char *bytes, std::size_t count) {
      result.bytes.insert(result.bytes.end(), bytes, bytes + count);
      return true;
    };
    if (!zip.Read(append, std::min(maxBytes, ProjectLimits.retainedBytes)))
      return {zip.Status() == TransferStatus::Limit || zip.Status() == TransferStatus::EntryLimit
                  ? EntryReadStatus::EntryTooLarge : EntryReadStatus::ReadFailed, {}};
    if (result.bytes.size() != expected.uncompressedSize)
      return {EntryReadStatus::ReadFailed, {}};
    result.complete = true;
    return result;
  }
  return {zip.Good() ? EntryReadStatus::EntryMissing : EntryReadStatus::ReadFailed, {}};
}

// Reads selected prefixes without decompressing the rest of each entry.
template <typename InputStream>
std::vector<EntryReadResult>
ReadPrefixesFromStream(InputStream &input,
                       const std::vector<DirectoryEntry> &expected,
                       std::uint64_t maxBytes) {
  std::vector<EntryReadResult> results(expected.size(),
                                      {EntryReadStatus::EntryMissing, {}});
  std::unordered_map<std::uint64_t, std::size_t> byOffset;
  for (std::size_t index = 0; index < expected.size(); ++index)
    byOffset.emplace(expected[index].localHeaderOffset, index);

  BoundedZip zip(input, ProjectLimits);
  std::uint64_t retained = 0;
  while (auto entry = zip.Next()) {
    if (entry->GetOffset() < 0) continue;
    const auto selected = byOffset.find(static_cast<std::uint64_t>(entry->GetOffset()));
    if (selected == byOffset.end()) continue;
    auto &result = results[selected->second];
    if (entry->IsDir() != expected[selected->second].directory) {
      result.status = EntryReadStatus::ReadFailed;
      continue;
    }
    if (maxBytes > ProjectLimits.retainedBytes - retained) {
      result.status = EntryReadStatus::EntryTooLarge;
      continue;
    }
    const auto append = [&](const char *bytes, std::size_t count) {
      result.bytes.insert(result.bytes.end(), bytes, bytes + count);
    };
    if (!zip.ReadPrefix(append, maxBytes, result.complete)) {
      result = {EntryReadStatus::ReadFailed, {}};
      if (!zip.IgnoreOptionalFailure()) break;
      continue;
    }
    if (result.complete && result.bytes.size() != expected[selected->second].uncompressedSize) {
      result = {EntryReadStatus::ReadFailed, {}};
      continue;
    }
    result.status = EntryReadStatus::Success;
    retained += result.bytes.size();
  }
  return results;
}
} // namespace

// Reports whether the selected ZIP payload was read completely or as a prefix.
bool EntryReadResult::Success() const {
  return status == EntryReadStatus::Success;
}

// Opens a filesystem stream at one validated local-record offset.
EntryReadResult ReadEntry(const std::filesystem::path &archivePath,
                          const DirectoryEntry &entry, std::uint64_t maxBytes) {
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(archivePath));
  symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
  if (!input.IsOk())
    return {EntryReadStatus::OpenFailed, {}};
  return ReadEntryFromStream(input, entry, maxBytes);
}

// Opens a memory stream at one validated local-record offset.
EntryReadResult ReadEntry(std::span<const std::uint8_t> archiveBytes,
                          const DirectoryEntry &entry, std::uint64_t maxBytes) {
  wxMemoryInputStream input(archiveBytes.data(), archiveBytes.size());
  return ReadEntryFromStream(input, entry, maxBytes);
}

// Reads selected filesystem prefixes without rescanning the archive per entry.
std::vector<EntryReadResult>
ReadEntryPrefixes(const std::filesystem::path &archivePath,
                  const std::vector<DirectoryEntry> &entries,
                  std::uint64_t maxBytes) {
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(archivePath));
  symbols::diagnostics::Count(symbols::diagnostics::Operation::ArchiveOpen);
  if (!input.IsOk())
    return std::vector<EntryReadResult>(entries.size(),
                                        {EntryReadStatus::OpenFailed, {}});
  return ReadPrefixesFromStream(input, entries, maxBytes);
}

// Reads selected memory prefixes without rescanning the archive per entry.
std::vector<EntryReadResult>
ReadEntryPrefixes(std::span<const std::uint8_t> archiveBytes,
                  const std::vector<DirectoryEntry> &entries,
                  std::uint64_t maxBytes) {
  wxMemoryInputStream input(archiveBytes.data(), archiveBytes.size());
  return ReadPrefixesFromStream(input, entries, maxBytes);
}

} // namespace perastage::archive::zip
