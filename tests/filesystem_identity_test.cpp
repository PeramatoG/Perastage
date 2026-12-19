#include "recent_files.h"
#include "filesystem_path_utils.h"
#include "trussloader.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

// Writes a small temporary file used by path identity regression checks.
static fs::path WriteTempFile(const fs::path &path) {
  fs::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  out << "identity";
  return path;
}

// Runs filesystem identity checks for spaces and UTF-8 path spelling.
int main() {
  const fs::path root = fs::temp_directory_path() / "perastage_identity_test_å";
  fs::remove_all(root);
  const fs::path path = WriteTempFile(root / "Folder With Spaces" / "Sample File.gdtf");

  const std::string key = PathUtils::BuildFilesystemIdentityKey(path);
  assert(!key.empty());
  assert(key.find('\\') == std::string::npos);

  const std::string relativeKey = PathUtils::BuildFilesystemIdentityKey(
      fs::path("Folder With Spaces") / "Sample File.gdtf", root);
  assert(key == relativeKey);

#ifdef _WIN32
  fs::path upper = path.parent_path() / "SAMPLE FILE.gdtf";
  assert(PathUtils::BuildFilesystemIdentityKey(upper) == key);
  assert(BuildGdtfExtractionCacheDirForTesting(upper) ==
         BuildGdtfExtractionCacheDirForTesting(path));
#else
  assert(BuildGdtfExtractionCacheDirForTesting(path) ==
         BuildGdtfExtractionCacheDirForTesting(path));
#endif

  recent_files::List files;
  for (int i = 0; i < 12; ++i)
    recent_files::Record(files, PathUtils::PathToUtf8(root / (std::to_string(i) + ".pstg")));
  assert(files.size() == 10 && files.front().ends_with("11.pstg"));
  const auto mvr = WriteTempFile(root / "Show.mvr");
  recent_files::Record(files, PathUtils::PathToUtf8(mvr));
  recent_files::Record(files, PathUtils::PathToUtf8(root / "." / "Show.mvr"));
  assert(files.size() == 10 && files[1].ends_with("11.pstg"));
  fs::remove_all(root);
  assert(recent_files::Read(recent_files::Write(files)) == files);
  assert(recent_files::Read("invalid").empty());
  return 0;
}
