/* This file is part of Perastage. */
#include "project_recovery.h"

#include "filesystem_path_utils.h"
#include "mvr_model_resource_closure.h"
#include "mvr_scene_resource_lookup.h"
#include "uuidutils.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

namespace project_recovery {
namespace {
namespace fs = std::filesystem;
using PathUtils::PathFromUtf8;
using PathUtils::PortablePathToUtf8;

template <class Operation>
void VisitResources(MvrScene &scene, Operation visit) {
  for (auto &[id, fixture] : scene.fixtures) {
    visit(fixture.gdtfSpec, false);
    visit(fixture.originalMvrGdtfSpec, false);
  }
  for (auto &[id, truss] : scene.trusses) {
    visit(truss.gdtfSpec, false);
    visit(truss.perastageAuxGdtfArchivePath, false);
    visit(truss.modelFile, true);
    visit(truss.symbolFile, true);
  }
  const auto visitObjects = [&](auto &objects) {
    for (auto &[id, object] : objects) {
      if constexpr (requires { object.gdtfSpec; })
        visit(object.gdtfSpec, false);
      visit(object.modelFile, true);
      for (auto &geometry : object.geometries)
        visit(geometry.modelFile, true);
    }
  };
  visitObjects(scene.supports);
  visitObjects(scene.sceneObjects);
  for (auto &[id, object] : scene.sceneObjects)
    if (object.video) {
      if (auto &gdtf = object.video->gdtfSpec; gdtf && !gdtf->empty()) visit(*gdtf, false);
      VisitMvrVideoSources(*object.video, [&](auto &source) {
        if (source.type == MvrVideoSourceType::File) visit(source.value, false);
      });
    }
  for (auto &[id, symdef] : scene.symdefs)
    for (auto &geometry : symdef.geometries)
      visit(geometry.file, true);
}

bool AddFile(const fs::path &file, const std::string &name,
             std::vector<ProjectArchiveResource> &out) {
  std::error_code error;
  if (!fs::is_regular_file(file, error))
    return false;
  std::ifstream input(file, std::ios::binary);
  if (!input)
    return false;
  std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>{input}, {});
  if (input.bad() || bytes.size() != fs::file_size(file, error) || error)
    return false;
  out.push_back({std::string(kAssetRoot) + name, std::move(bytes), true});
  return true;
}
} // namespace

void CollectAssets(Snapshot &snapshot, std::vector<ProjectArchiveResource> &out) {
  const auto base = PathFromUtf8(snapshot.scene.basePath);
  std::set<std::string> copied;
  // Retained standard XML can refer to files that have no editable node. Keep
  // the existing project-owned archive tree, including their dependencies.
  std::error_code error;
  const bool packagedBase = !base.empty() && base != base.root_path() &&
      (fs::exists(base / "GeneralSceneDescription.xml", error) ||
       (base.filename() == "assets" && base.parent_path().filename() == "recovery"));
  if (packagedBase) {
    fs::recursive_directory_iterator cursor(base, fs::directory_options::skip_permission_denied, error);
    const fs::recursive_directory_iterator end;
    while (!error && cursor != end) {
      const auto relative = PortablePathToUtf8(cursor->path().lexically_relative(base));
      const auto safePath = PathUtils::ResolveSceneResourcePath(relative, base);
      if (!safePath.empty() && fs::is_regular_file(cursor->symlink_status(error))) {
        if (AddFile(safePath, relative, out))
          copied.insert(relative);
        else
          snapshot.assetFindings.push_back("Unreadable project resource: " + relative);
      }
      cursor.increment(error);
    }
    if (error)
      snapshot.assetFindings.push_back("Incomplete project resource scan: " + error.message());
  }

  std::set<std::string> visited;
  VisitResources(snapshot.scene, [&](const std::string &reference, bool isModel) {
    if (reference.empty() || !visited.insert(reference).second)
      return;
    const auto source = mvr::ResolveExistingSceneResource(reference, base, true);
    if (source.empty()) {
      snapshot.assetFindings.push_back("Unavailable resource: " + reference);
      return;
    }
    const auto relative = PortablePathToUtf8(source.lexically_relative(base));
    if (copied.contains(relative)) {
      if (relative != reference)
        snapshot.assetBindings.emplace(reference, relative);
      return;
    }

    auto root = source.parent_path();
    std::vector<fs::path> files{source};
    if (isModel) {
      auto closure = mvr::DiscoverModelResourceClosure(source);
      if (!closure.error.empty())
        snapshot.assetFindings.push_back(reference + ": " + closure.error);
      if (!closure.root.empty() && !closure.files.empty()) {
        root = std::move(closure.root);
        files = std::move(closure.files);
      }
    }
    const auto prefix = "external/" + GenerateUuid() + "/";
    for (const auto &file : files) {
      const auto name = mvr::ModelResourceRelativeName(file, root);
      if (name.empty() || !AddFile(file, prefix + name, out)) {
        snapshot.assetFindings.push_back("Unreadable external resource: " + PortablePathToUtf8(file));
      } else if (file == source) {
        snapshot.assetBindings.emplace(reference, prefix + name);
      }
    }
  });
}

void RebindAssets(Snapshot &snapshot, const std::string &extractedRoot) {
  const auto base = PathFromUtf8(extractedRoot) / "recovery" / "assets";
  snapshot.scene.basePath = PathUtils::PathToUtf8(base);
  VisitResources(snapshot.scene, [&](std::string &reference, bool) {
    const auto binding = snapshot.assetBindings.find(reference);
    if (binding == snapshot.assetBindings.end())
      return;
    const auto &relative = binding->second;
    if (relative.empty() || PathFromUtf8(relative).is_absolute())
      return;
    std::error_code error;
    if (fs::is_regular_file(PathUtils::ResolveSceneResourcePath(relative, base), error))
      reference = relative;
  });
}
} // namespace project_recovery
