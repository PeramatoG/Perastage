/* This file is part of Perastage. */
#include "mvr_import_resource_resolver.h"
#include "filesystem_path_utils.h"
#include "mvrscene.h"
#include "uuidutils.h"

namespace mvr {
// Commit external selections to the same leased workspace as imported resources.
// One physical definition is copied once, independently of instance modes.
bool MvrImportResourceResolver::RetainSceneGdtfs(
    MvrScene &scene, std::string &diagnostic) {
  namespace fs = std::filesystem;
  std::unordered_map<std::string, std::string> retained;
  auto retain = [&](const std::string &spec) -> std::string {
    const auto source = ResolveScenePath(spec);
    if (source.empty() || !FixtureMetadata(PathUtils::PathToUtf8(source)).hasProperties)
      return {};
    const auto relative = MakeSceneRelative(source);
    if (!PathUtils::PathFromUtf8(relative).is_absolute())
      return relative;
    const auto destination = PathUtils::ResolveSceneResourcePath(
        "resolved-gdtf/" + GenerateUuid() + ".gdtf", sceneBasePath_);
    std::error_code error;
    if (!destination.empty()) fs::create_directories(destination.parent_path(), error);
    if (destination.empty() || error || !fs::copy_file(source, destination, error))
      return {};
    return MakeSceneRelative(destination);
  };
  for (auto &[uuid, fixture] : scene.fixtures) {
    if (fixture.gdtfSpec.empty()) continue;
    auto [entry, inserted] = retained.try_emplace(fixture.gdtfSpec);
    if (inserted) {
      entry->second = retain(fixture.gdtfSpec);
      if (entry->second.empty())
        diagnostic += "Could not retain GDTF for " + uuid + ": " + fixture.gdtfSpec + "\n";
    }
    if (entry->second.empty() && fixture.originalMvrGdtfSpec.empty())
      fixture.originalMvrGdtfSpec = fixture.gdtfSpec;
    if (!entry->second.empty()) {
      if (!fixture.package.Matches(fixture.gdtfSpec) &&
          !gdtf_package::InternalName(gdtf_package::Leaf(fixture.gdtfSpec)))
        fixture.package = {fixture.gdtfSpec, gdtf_package::SafeName(fixture.gdtfSpec), "local", {}};
      if (fixture.package.Matches(fixture.gdtfSpec))
        fixture.package.binding = entry->second;
    }
    fixture.gdtfSpec = entry->second;
  }
  return true;
}
} // namespace mvr
