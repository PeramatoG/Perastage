// This file is part of Perastage. License: GPL-3.0-or-later.
#include "loose_model.h"
#include "../viewer3d/loader3ds.h"
#include "../viewer3d/loader_obj.h"
#include "../viewer3d/loaderglb.h"
#include "filesystem_path_utils.h"
#include "mvr_model_resource_closure.h"
#include "runtime_storage.h"
#include "scene_file_drop_plan.h"
#include <algorithm>
#include <cmath>
namespace gui::file_drop {
namespace fs = std::filesystem;

runtime_storage::SceneResourceLeasePtr StageModel(std::string &path) try {
  const auto source = fs::absolute(PathUtils::PathFromUtf8(path));
  if (Classify(source) != Route::Models || fs::is_symlink(source) ||
      !fs::is_regular_file(source) || fs::file_size(source) > 64 * 1024 * 1024)
    return {};
  runtime_storage::TemporaryWorkspace workspace("model-import");
  if (!workspace.IsValid())
    return {};
  auto target = workspace.Path() / source.filename();
  auto extension = source.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 ::tolower);
  if (extension == ".obj") {
    target.replace_extension(".glb");
    if (!ConvertObjFileToGlb(path, PathUtils::PathToUtf8(target)))
      return {};
  } else {
    auto tree =
        mvr::DiscoverModelResourceClosure(source, source.parent_path(), true);
    if (!tree.error.empty())
      return {};
    for (const auto &file : tree.files) {
      auto relative = file.lexically_relative(tree.root);
      if (relative.empty() || *relative.begin() == "..")
        return {};
      auto copy = workspace.Path() / relative;
      fs::create_directories(copy.parent_path());
      fs::copy_file(file, copy);
    }
  }
  // Validate the actual snapshot, including relative references, before
  // publication.
  if (!mvr::DiscoverModelResourceClosure(target, workspace.Path(), true)
           .error.empty())
    return {};
  Mesh mesh;
  const auto staged = PathUtils::PathToUtf8(target);
  const bool loaded =
      extension == ".3ds"
          ? Load3DS(staged, mesh, viewer3d::kApplyThreeDsObjectTransforms,
                    nullptr, false)
          : LoadGLB(staged, mesh, nullptr, false);
  if (!loaded || mesh.indices.empty() || !HasValidTriangleIndices(mesh) ||
      !std::all_of(mesh.vertices.begin(), mesh.vertices.end(),
                   [](float v) { return std::isfinite(v); }))
    return {};
  auto lease = workspace.TransferToSceneLease();
  if (lease)
    path = staged;
  return lease;
} catch (const std::exception &) {
  return {};
}
} // namespace gui::file_drop
