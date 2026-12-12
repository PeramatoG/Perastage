#include "archive_entry_path.h"
#include "archive_staging_directory.h"
#include "archive_zip_transfer.h"

#include <algorithm>
#include <cassert>
#include <initializer_list>
#include <string_view>
#include <vector>
#include <wx/init.h>
#include <wx/log.h>
#include <wx/mstream.h>

namespace {
namespace archive = perastage::archive;
using archive::zip::BoundedZip;
using archive::zip::TransferStatus;

std::vector<char> MakeArchive(std::initializer_list<std::string_view> payloads) {
  wxMemoryOutputStream output;
  wxZipOutputStream writer(output);
  int index = 0;
  for (const auto bytes : payloads) {
    auto entry = std::make_unique<wxZipEntry>(wxString::Format("entry-%d", ++index));
    entry->SetMethod(wxZIP_METHOD_STORE);
    assert(writer.PutNextEntry(entry.release()));
    writer.Write(bytes.data(), bytes.size());
    assert(writer.CloseEntry());
  }
  assert(writer.Close());
  std::vector<char> bytes(output.GetSize());
  output.CopyTo(bytes.data(), bytes.size());
  return bytes;
}

bool ReadString(BoundedZip &zip, std::string &value) {
  return zip.Read([&](const char *bytes, std::size_t count) {
    value.append(bytes, count);
    return true;
  });
}

void CheckBudgetAndSkippedEntries() {
  const auto bytes = MakeArchive({"skipped payload", "ok", "more"});
  wxMemoryInputStream input(bytes.data(), bytes.size());
  BoundedZip zip(input, {3, 5, 5, 5});
  assert(zip.Next());
  assert(zip.Next());
  std::string result;
  assert(ReadString(zip, result) && result == "ok");
  assert(zip.Next());
  assert(!ReadString(zip, result));
  assert(zip.Status() == TransferStatus::Limit && result == "ok");

  wxMemoryInputStream sameArchive(bytes.data(), bytes.size());
  BoundedZip tooMany(sameArchive, {2, 20, 20, 20});
  assert(!tooMany.Next() && tooMany.Status() == TransferStatus::Limit);
}

void CheckUnknownSizeAndWriteFailure() {
  const auto bytes = MakeArchive({"payload"});
  wxMemoryInputStream input(bytes.data(), bytes.size());
  BoundedZip inventory(input, {1, 20, 20, 20});
  auto entry = inventory.Next();
  assert(entry);
  entry->SetSize(wxInvalidOffset);
  wxMemoryInputStream second(bytes.data(), bytes.size());
  BoundedZip limited(second, {1, 6, 6, 6});
  assert(limited.OpenSelected(*entry));
  std::string result;
  assert(!ReadString(limited, result));
  assert(limited.Status() == TransferStatus::Limit && result.empty());

  wxMemoryInputStream writeInput(bytes.data(), bytes.size());
  BoundedZip writeFailure(writeInput, {1, 20, 20, 20});
  assert(writeFailure.Next());
  assert(!writeFailure.Read([](const char *, std::size_t) { return false; }));
  assert(writeFailure.Status() == TransferStatus::WriteError);
}

void CheckIntegrityAndOptionalRecovery() {
  constexpr std::string_view original = "cache payload";
  auto bytes = MakeArchive({original, "document"});
  auto payload = std::search(bytes.begin(), bytes.end(), original.begin(), original.end());
  assert(payload != bytes.end());
  *payload = 'X';

  wxLogNull suppressExpectedCorruption;
  wxMemoryInputStream input(bytes.data(), bytes.size());
  BoundedZip zip(input, {2, 20, 40, 40});
  assert(zip.Next());
  std::string result;
  assert(!ReadString(zip, result));
  assert(zip.Status() == TransferStatus::ReadError);
  assert(zip.IgnoreOptionalFailure());
  assert(zip.Next());
  result.clear();
  assert(ReadString(zip, result) && result == "document");
  assert(!zip.Next() && zip.Good());

  bytes.resize(bytes.size() - 10);
  wxMemoryInputStream truncated(bytes.data(), bytes.size());
  BoundedZip invalid(truncated, {2, 20, 40, 40});
  assert(!invalid.Next() && invalid.Status() == TransferStatus::ReadError);
}

void CheckDestinationContainment() {
  namespace fs = std::filesystem;
  archive::StagingDirectory workspace(fs::temp_directory_path());
  assert(workspace.Valid());
  const auto root = workspace.Path() / "stage";
  const auto sibling = workspace.Path() / "stage-other";
  assert(fs::create_directory(root));
  assert(fs::create_directory(sibling));
  assert(archive::IsContainedExtractionPath(root, root / "models" / "valid.glb"));
  assert(!archive::IsContainedExtractionPath(root, sibling / "model.glb"));
  assert(!archive::IsUnsafeNormalizedEntryPath("models/Écran.glb"));
  assert(archive::IsUnsafeNormalizedEntryPath("../model.glb"));

  std::error_code error;
  fs::create_directory_symlink(sibling, root / "alias", error);
  if (!error)
    assert(!archive::IsContainedExtractionPath(root, root / "alias" / "model.glb"));
}
} // namespace

int main() {
  wxInitializer initializer;
  assert(initializer.IsOk());
  CheckBudgetAndSkippedEntries();
  CheckUnknownSizeAndWriteFailure();
  CheckIntegrityAndOptionalRecovery();
  CheckDestinationContainment();
}
