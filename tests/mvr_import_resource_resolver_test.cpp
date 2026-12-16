#include "mvr_import_resource_resolver.h"

#include "filesystem_path_utils.h"
#include "truss.h"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {
int dictionaryLookups = 0;

void AssertSameFile(const std::string &actual, const fs::path &expected) {
  std::error_code error;
  assert(fs::equivalent(PathUtils::PathFromUtf8(actual), expected, error));
  assert(!error);
}
}

namespace mvr {
// Supplies archive-path normalization for this isolated resolver test.
std::string NormalizeImportArchivePath(const std::string &path) {
  std::string normalized = path;
  std::replace(normalized.begin(), normalized.end(), '\\', '/');
  while (normalized.starts_with("./"))
    normalized.erase(0, 2);
  const std::string extension = ".gdtf";
  const size_t extensionPosition = normalized.rfind(extension);
  if (extensionPosition != std::string::npos) {
    size_t trimPosition = extensionPosition;
    while (trimPosition > 0 && normalized[trimPosition - 1] == ' ')
      --trimPosition;
    normalized.erase(trimPosition, extensionPosition - trimPosition);
  }
  return normalized;
}

// Disables primitive aliases because this test exercises file resources.
bool ResolvePrimitiveTokenFromModelRef(const std::string &, std::string &) {
  return false;
}
} // namespace mvr

namespace GdtfDictionary {
// Counts dictionary loads so cache behavior can be verified deterministically.
std::optional<Entry> Get(const std::string &) {
  ++dictionaryLookups;
  return Entry{};
}
} // namespace GdtfDictionary

// Supplies empty GDTF modes for path-only test resources.
std::vector<std::string> GetGdtfModes(const std::string &) { return {}; }

// Supplies an unavailable channel count for path-only test resources.
int GetGdtfModeChannelCount(const std::string &, const std::string &) {
  return -1;
}

// Supplies empty fixture names for path-only test resources.
std::string GetGdtfFixtureName(const std::string &) { return {}; }

// Supplies empty manufacturers for path-only test resources.
std::string GetGdtfFixtureManufacturer(const std::string &) { return {}; }

// Supplies empty fixture identifiers for path-only test resources.
std::string GetGdtfFixtureTypeId(const std::string &) { return {}; }

// Supplies absent physical properties for path-only test resources.
bool GetGdtfProperties(const std::string &, float &, float &) { return false; }

// Supplies failed truss loading for path-only test resources.
bool LoadTrussDefinition(const std::string &, Truss &) { return false; }

// Exercises resource lookup, caching, Unicode paths, and mode fallback order.
int main() {
  const fs::path root =
      fs::temp_directory_path() / fs::path(u8"perastage_resource_ünicode");
  fs::remove_all(root);
  fs::create_directories(root);
  const fs::path exactNamePath = fs::path(u8"Fixture Ä.gdtf");
  const std::string exactName = PathUtils::PathToUtf8(exactNamePath);
  const fs::path exact = root / exactNamePath;
  std::ofstream(exact).put('\n');
  const fs::path unrelated = root / "Unrelated.gdtf";
  std::ofstream(unrelated).put('\n');
  const fs::path canonical = root / "Maker@Canonical Fixture@Perastage.gdtf";
  std::ofstream(canonical).put('\n');
  const fs::path support = root / "Support Fixture.gdtf";
  std::ofstream(support).put('\n');

  mvr::MvrImportResourceResolver resolver(root);
#ifdef _WIN32
  assert(resolver.ResolveScenePath("CON.gdtf").empty());
  assert(resolver.ResolveScenePath("defs/Lpt1.gdtf").empty());
#endif
  AssertSameFile(resolver.ResolveGdtfPath(exactName), exact);
  AssertSameFile(resolver.ResolveGdtfPath(
                     PathUtils::PathToUtf8(fs::path(u8"Fixture Ä"))), exact);
  AssertSameFile(resolver.ResolveGdtfPath(
                     PathUtils::PathToUtf8(fs::path(u8"fixture Ä.GDTF"))), exact);
  AssertSameFile(resolver.ResolveGdtfPath("Canonical Fixture"), canonical);
  assert(resolver.ResolveGdtfPath("---.gdtf") !=
         PathUtils::PathToUtf8(unrelated));
  assert(!resolver.GdtfFileExists(resolver.ResolveGdtfPath("---.gdtf")));
  const std::string &first = resolver.ResolveGdtfPath(exactName);
  const std::string &second = resolver.ResolveGdtfPath(exactName);
  assert(&first == &second);
  assert(!resolver.GdtfFileExists(resolver.ResolveGdtfPath("missing")));
  assert(resolver.MakeSceneRelative(exact) == exactName);
  const fs::path unicodeModelPath = fs::path(u8"models/é.glb");
  assert(resolver.ResolveScenePath(PathUtils::PathToUtf8(unicodeModelPath)) ==
         fs::weakly_canonical(root / unicodeModelPath));
  assert(!resolver.GdtfFileExists(
      resolver.ResolveGdtfPath("Missing Fixture .gdtf")));
  assert(resolver.NormalizeSupportGdtfSpec("Missing Fixture .gdtf") ==
         "Missing Fixture .gdtf");
  assert(resolver.NormalizeSupportGdtfSpec("Support Fixture .gdtf") ==
         "Support Fixture.gdtf");

  fs::create_directories(root / "resolved-gdtf");
  std::ofstream(root / "resolved-gdtf/fixture.gdtf").put('B');
  const auto portable = resolver.ResolveScenePath("resolved-gdtf/fixture.gdtf");
  assert(portable == resolver.ResolveScenePath("resolved-gdtf\\fixture.gdtf"));
  assert(resolver.MakeSceneRelative(portable) == "resolved-gdtf/fixture.gdtf");
  for (const auto &unsafe : {"../escape.gdtf", "..\\escape.gdtf", "a/../fixture.gdtf",
                            "a\\..\\fixture.gdtf", "C:fixture.gdtf", "a//b.gdtf",
                            "a/./b.gdtf", "a./b.gdtf", "a /b.gdtf"}) {
    assert(resolver.ResolveScenePath(unsafe).empty());
    assert(!resolver.GdtfFileExists(resolver.ResolveGdtfPath(unsafe)));
  }
  // Native temporary directories can contain symlink or short-name aliases.
  const auto alias = root.parent_path() / "perastage-resource-root-alias";
  std::error_code aliasError;
  fs::remove(alias, aliasError);
  fs::create_directory_symlink(root, alias, aliasError);
  if (!aliasError) {
    mvr::MvrImportResourceResolver aliasedResolver(alias);
    AssertSameFile(aliasedResolver.ResolveGdtfPath(exactName), exact);
    assert(aliasedResolver.MakeSceneRelative(exact) == exactName);
    fs::remove(alias);
  }

  // A link must not turn a safe-looking scene reference into a workspace escape.
  std::error_code linkError;
  fs::create_directory_symlink(root.parent_path(), root / "escape", linkError);
  if (!linkError)
    assert(resolver.ResolveScenePath("escape/other.gdtf").empty());

  const std::vector<std::string> modes = {"Mode 16", "Standard", "Basic"};
  const auto count = [](const std::string &mode) {
    return mode == "Basic" ? 8 : 16;
  };
  assert(mvr::MvrImportResourceResolver::SelectMode(modes, " mode 16 ", {},
                                                    count) == "Mode 16");
  assert(mvr::MvrImportResourceResolver::SelectMode(modes, "Legacy 016", {},
                                                    count) == "Legacy 016");
  assert(mvr::MvrImportResourceResolver::SelectMode(modes, "Unknown", 8,
                                                    count) == "Basic");
  assert(mvr::MvrImportResourceResolver::SelectMode(modes, "Unknown", {},
                                                    count) == "Unknown");
  assert(mvr::MvrImportResourceResolver::SelectMode(
             {"First", "Second"}, "Unknown", {}, count) == "Unknown");

  resolver.DictionaryEntry("Fixture");
  resolver.DictionaryEntry("Fixture");
  assert(dictionaryLookups == 1);
  fs::remove_all(root);
  return 0;
}
