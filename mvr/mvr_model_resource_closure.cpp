#include "mvr_model_resource_closure.h"
#include "mvr_model_dependencies.h"
#include "filesystem_path_utils.h"
#include "file_import_utils.h"
#include "uuidutils.h"
#include <algorithm>
#include <set>

namespace mvr {
namespace {
namespace fs = std::filesystem;
bool Within(const fs::path &path, const fs::path &root) {
  const auto relative = path.lexically_relative(root);
  return !relative.empty() && !relative.is_absolute() &&
         *relative.begin() != "..";
}
std::string Lower(std::string value) {
  std::transform(
      value.begin(), value.end(), value.begin(),
      [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return value;
}
} // namespace
std::string ModelResourceRelativeName(const fs::path &file,
                                      const fs::path &root) {
  const auto value = file.lexically_relative(root).generic_u8string();
  return {value.begin(), value.end()};
}
std::string
ModelResourcePrefix(const ModelResourceClosure &closure,
                    const std::function<bool(const std::string &)> &available) {
  std::string seed = "MVR model resource tree";
  for (const auto &file : closure.files) {
    const auto hash = FileImportUtils::ComputeFileSha256(file);
    if (!hash)
      return {};
    seed += ModelResourceRelativeName(file, closure.root) + ":" + *hash + ";";
  }
  const auto base = "model-" + DeriveDeterministicUuid(seed);
  for (size_t suffix = 0;; ++suffix) {
    const auto candidate =
        base + (suffix ? "-" + std::to_string(suffix) : "") + "/";
    if (available(candidate))
      return candidate;
  }
}
ModelResourceClosure DiscoverModelResourceClosure(const fs::path &model,
                                                  const fs::path &packageRoot, bool looseImport) {
  ModelResourceClosure result;
  std::error_code error;
  auto primary = fs::weakly_canonical(model, error);
  if (error || !fs::is_regular_file(primary, error)) {
    result.missingResource = true;
    result.error =
        "Model resource is unavailable: " + PathUtils::PathToUtf8(model);
    return result;
  }
  auto boundary = fs::weakly_canonical(packageRoot, error);
  const bool constrained =
      !packageRoot.empty() && !error && Within(primary, boundary);
  if (looseImport && !constrained) {
    result.error = "Missing model acquisition boundary.";
    return result;
  }
  std::uintmax_t remaining = 128 * 1024 * 1024;
  result.root = primary.parent_path();
  std::set<fs::path> seen;
  std::vector<fs::path> pending{primary};
  while (!pending.empty()) {
    auto file = pending.back();
    pending.pop_back();
    if (!seen.insert(file).second)
      continue;
    if (looseImport) {
      const auto bytes = fs::file_size(file, error);
      if (error || !bytes || bytes > remaining || bytes > 64 * 1024 * 1024 || seen.size() > 256) {
        result.error = "Invalid model size or dependency limit exceeded.";
        return result;
      }
      remaining -= bytes;
    }
    result.files.push_back(file);
    const auto extension = Lower(file.extension().string());
    if (extension != ".3ds" && extension != ".gltf" && extension != ".glb")
      continue;
    auto inspected = InspectModelDependencies(file);
    if (!inspected.error.empty()) {
      result.error =
          inspected.error + " Resource: " + PathUtils::PathToUtf8(file);
      return result;
    }
    if (looseImport && inspected.references.size() + pending.size() > 1024) {
      result.error = "Too many model references.";
      return result;
    }
    for (auto reference : inspected.references) {
      bool missing = false;
      const auto target = PathUtils::ModelDependency(file.parent_path(), reference,
          constrained ? boundary : primary.parent_path(), extension != ".3ds", &missing);
      if (target.empty()) {
        result.missingResource = missing;
        result.error = (missing ? "Required model dependency is unavailable: "
                                : "Model dependency leaves its acquired package: ") + reference;
        return result;
      }
      while (!Within(target, result.root) && result.root.has_parent_path() &&
             result.root != result.root.parent_path())
        result.root = result.root.parent_path();
      result.dependencies[file].push_back(target);
      pending.push_back(target);
    }
  }
  std::sort(result.files.begin(), result.files.end());
  return result;
}
} // namespace mvr
