#pragma once

#include "archive_resource_limits.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <wx/zipstrm.h>

namespace perastage::archive::zip {

enum class TransferStatus { Ok, Limit, EntryLimit, ReadError, WriteError };

inline const char *TransferMessage(TransferStatus status) {
  switch (status) {
  case TransferStatus::EntryLimit:
  case TransferStatus::Limit: return "Archive resource limit exceeded.";
  case TransferStatus::WriteError: return "Archive output could not be written or finalized.";
  case TransferStatus::ReadError: return "Archive directory or entry integrity check failed.";
  case TransferStatus::Ok: return "";
  }
  return "";
}

// The seekable input lets wx skip unselected entries without inflating them.
// Fully read entries reach wx's length and CRC checks before being accepted.
class BoundedZip {
public:
  BoundedZip(wxInputStream &input, Limits limits)
      : zip_(input), budget_(limits), limits_(limits) {
    if (!input.IsSeekable()) {
      status_ = TransferStatus::ReadError;
      return;
    }
    const auto length = input.GetLength();
    if (length >= 0) {
      const auto bytes = static_cast<std::uint64_t>(length);
      // Allow container headers and compression overhead independently of payload.
      if (bytes > limits.totalBytes && bytes - limits.totalBytes > 64 * MiB)
        status_ = TransferStatus::Limit;
    }
  }

  std::unique_ptr<wxZipEntry> Next() {
    if (status_ != TransferStatus::Ok)
      return {};
    if (!started_) {
      started_ = true;
      declaredEntries_ = zip_.GetTotalEntries();
      if (declaredEntries_ > limits_.entries) {
        status_ = TransferStatus::Limit;
        return {};
      }
    }
    std::unique_ptr<wxZipEntry> entry(zip_.GetNextEntry());
    if (!entry) {
      if (zip_.GetLastError() != wxSTREAM_EOF || declaredEntries_ != budget_.Entries())
        status_ = TransferStatus::ReadError;
      return {};
    }
    if (!budget_.BeginEntry(limits_.entryBytes)) {
      status_ = TransferStatus::Limit;
      return {};
    }
    const auto nameLength = entry->GetName(wxPATH_UNIX).ToUTF8().length();
    if (nameLength > 32 * MiB - nameBytes_) {
      status_ = TransferStatus::Limit;
      return {};
    }
    nameBytes_ += nameLength;
    claimedSize_ = entry->GetSize();
    return entry;
  }

  // Reads an entry previously inventoried on the same seekable input.
  bool OpenSelected(wxZipEntry &entry) {
    if (!Good()) return false;
    if (!budget_.BeginEntry(limits_.entryBytes)) {
      status_ = TransferStatus::Limit;
      return false;
    }
    if (!zip_.OpenEntry(entry)) {
      status_ = TransferStatus::ReadError;
      return false;
    }
    claimedSize_ = entry.GetSize();
    return true;
  }

  TransferStatus Status() const { return status_; }
  bool Good() const { return status_ == TransferStatus::Ok; }
  std::uint64_t Remaining() const { return budget_.Remaining(); }

  // Optional data may be omitted after a failed read. A seekable ZIP resumes
  // at the next central record. Operation-wide exhaustion remains fatal.
  bool IgnoreOptionalFailure() {
    if (status_ != TransferStatus::ReadError && status_ != TransferStatus::EntryLimit)
      return false;
    zip_.Reset();
    status_ = TransferStatus::Ok;
    return true;
  }

  template <class Sink>
  bool Read(Sink &&sink, std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max()) {
    const auto available = budget_.Remaining();
    const auto ceiling = std::min(maximum, available);
    if (claimedSize_ >= 0 && static_cast<std::uint64_t>(claimedSize_) > ceiling) {
      status_ = maximum < available ? TransferStatus::EntryLimit : TransferStatus::Limit;
      return false;
    }
    std::uint64_t remaining = ceiling;
    std::array<char, 64 * 1024> buffer;
    while (Good()) {
      // Read one byte beyond the limit without retaining it to distinguish EOF.
      const auto request = remaining >= buffer.size() ? buffer.size() : remaining + 1;
      zip_.Read(buffer.data(), static_cast<std::size_t>(request));
      const auto count = zip_.LastRead();
      if (!budget_.Consume(count))
        status_ = TransferStatus::Limit;
      else if (count > remaining)
        status_ = TransferStatus::EntryLimit;
      else if (count && !sink(buffer.data(), count))
        status_ = TransferStatus::WriteError;
      else if (zip_.GetLastError() == wxSTREAM_EOF) {
        const auto actual = ceiling - remaining + count;
        if (claimedSize_ < 0 || actual == static_cast<std::uint64_t>(claimedSize_))
          return true;
        status_ = TransferStatus::ReadError;
      } else if (zip_.GetLastError() != wxSTREAM_NO_ERROR || !count)
        status_ = TransferStatus::ReadError;
      else
        remaining -= count;
    }
    return false;
  }

  template <class Sink>
  bool ReadPrefix(Sink &&sink, std::uint64_t maximum, bool &complete) {
    std::array<char, 8192> buffer;
    complete = false;
    while (maximum && Good()) {
      const auto request = std::min({maximum, budget_.Remaining(), std::uint64_t{buffer.size()}});
      if (!request) {
        status_ = TransferStatus::Limit;
        return false;
      }
      zip_.Read(buffer.data(), static_cast<std::size_t>(request));
      const auto count = zip_.LastRead();
      if (!budget_.Consume(count)) {
        status_ = TransferStatus::Limit;
        return false;
      }
      if (count) sink(buffer.data(), count);
      if (zip_.GetLastError() == wxSTREAM_EOF) {
        complete = true;
        return true;
      }
      if (zip_.GetLastError() != wxSTREAM_NO_ERROR || !count) {
        status_ = TransferStatus::ReadError;
        return false;
      }
      maximum -= count;
    }
    return Good();
  }

private:
  wxZipInputStream zip_;
  Budget budget_;
  Limits limits_;
  wxFileOffset claimedSize_ = wxInvalidOffset;
  std::uint64_t declaredEntries_ = 0;
  std::uint64_t nameBytes_ = 0;
  bool started_ = false;
  TransferStatus status_ = TransferStatus::Ok;
};

// Samples filesystem space before writing and after each allocation interval.
// Stream errors remain authoritative if free space changes concurrently.
class DiskHeadroom {
public:
  explicit DiskHeadroom(std::filesystem::path root) : root_(std::move(root)) {}

  bool Reserve(std::uint64_t bytes) {
    if (bytes > untilCheck_) {
      std::error_code error;
      const auto available = std::filesystem::space(root_, error).available;
      if (error || available < headroom_ || bytes > available - headroom_)
        return false;
      untilCheck_ = std::min(16 * MiB, available - headroom_);
      untilCheck_ = std::max(bytes, untilCheck_);
    }
    untilCheck_ -= bytes;
    return true;
  }

private:
  static constexpr std::uint64_t headroom_ = 128 * MiB;
  std::filesystem::path root_;
  std::uint64_t untilCheck_ = 0;
};

inline bool FinishOutput(std::ofstream &out) {
  out.flush();
  out.close();
  return !out.fail();
}

template <class Observe>
bool TransferFile(BoundedZip &zip, std::ofstream &out, DiskHeadroom &disk,
                  Observe &&observe, std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max()) {
  const bool read = zip.Read([&](const char *bytes, std::size_t count) {
    if (!disk.Reserve(count))
      return false;
    out.write(bytes, static_cast<std::streamsize>(count));
    if (!out)
      return false;
    observe(bytes, count);
    return true;
  }, maximum);
  return FinishOutput(out) && read;
}

} // namespace perastage::archive::zip
