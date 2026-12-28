#include "../culling/fixture_pose_bounds.h"
#include "resource_path_resolution.h"
#include "performance_metrics.h"
#include "resource_sync_system.h"
#include "filesystem_path_utils.h"
#include "cache_service.h"
#include "gdtfloader.h"
#include "mesh_processing.h"
#include "resource_path_search.h"
#include "resource_reference_cache_key.h"

#include "loader3ds.h"
#include "loaderglb.h"
#include "loader_obj.h"
#include "logger.h"
#include "matrixutils.h"
#include "projectutils.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <system_error>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <vector>
#include <string_view>

namespace fs = std::filesystem;

namespace {
using RetryClock = std::chrono::steady_clock;

// Builds a stable summary of GDTF object transforms and mesh sizes.
std::string BuildGdtfObjectSignature(const std::vector<GdtfObject> &objects) {
  std::uint64_t hash = 1469598103934665603ULL;
  size_t vertices = 0;
  size_t indices = 0;
  for (const GdtfObject &object : objects) {
    vertices += object.mesh.vertices.size();
    indices += object.mesh.indices.size();
    const auto hashAxis = [&hash](const std::array<float, 3> &axis) {
      for (float value : axis) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        hash = (hash ^ bits) * 1099511628211ULL;
      }
    };
    hashAxis(object.transform.u);
    hashAxis(object.transform.v);
    hashAxis(object.transform.w);
    hashAxis(object.transform.o);
  }
  std::ostringstream output;
  output << "objects=" << objects.size() << " vertices=" << vertices
         << " indices=" << indices << " transform_hash=" << std::hex << hash;
  return output.str();
}

// Returns the current monotonic time used for retry backoff.
RetryClock::time_point CurrentRetryTime() { return RetryClock::now(); }

struct PathExistenceResult {
  bool exists = false;
  std::error_code error;
  std::string errorMessage;
};

struct PathValidationDiagnostic {
  std::string path;
  std::string message;
};

// Checks whether a filesystem path exists without throwing on filesystem errors.
PathExistenceResult CheckPathExistsNoThrow(const fs::path &path) {
  PathExistenceResult result;
  result.exists = fs::exists(path, result.error);
  return result;
}

// Checks whether a UTF-8 filesystem path exists without throwing on malformed paths.
PathExistenceResult CheckUtf8PathExistsNoThrow(const std::string &path) {
  try {
    return CheckPathExistsNoThrow(PathUtils::PathFromUtf8(path));
  } catch (const fs::filesystem_error &ex) {
    PathExistenceResult result;
    result.error = ex.code();
    result.errorMessage = ex.what();
    return result;
  } catch (const std::exception &ex) {
    PathExistenceResult result;
    result.error = std::make_error_code(std::errc::invalid_argument);
    result.errorMessage = ex.what();
    return result;
  }
}

// Returns the most concise available diagnostic for a path existence failure.
std::string PathExistenceErrorMessage(const PathExistenceResult &result) {
  if (!result.errorMessage.empty())
    return result.errorMessage;
  return result.error.message();
}

// Logs a concise diagnostic when filesystem path validation fails.
void LogPathValidationError(const ResourceSyncCallbacks &callbacks,
                            const std::string &path,
                            const PathExistenceResult &result) {
  if (!result.error || !callbacks.appendConsoleMessage)
    return;
  callbacks.appendConsoleMessage("Resource path validation failed for " + path +
                                 ": " + PathExistenceErrorMessage(result));
}

// Records a path-validation diagnostic for deferred visible-resource logging.
void AddPathValidationDiagnostic(
    std::vector<PathValidationDiagnostic> *diagnostics, const fs::path &path,
    const PathExistenceResult &result) {
  if (!diagnostics || !result.error)
    return;
  diagnostics->push_back(
      PathValidationDiagnostic{path.string(), PathExistenceErrorMessage(result)});
}

// Logs deferred path-validation diagnostics collected during resource resolution.
void LogPathValidationDiagnostics(
    const ResourceSyncCallbacks &callbacks,
    const std::vector<PathValidationDiagnostic> &diagnostics) {
  if (!callbacks.appendConsoleMessage)
    return;
  for (const PathValidationDiagnostic &diagnostic : diagnostics) {
    callbacks.appendConsoleMessage("Resource path validation failed for " +
                                   diagnostic.path + ": " + diagnostic.message);
  }
}

// Returns the retry delay for a failed path-resolution attempt.
std::chrono::seconds ResolutionRetryDelayForAttempt(size_t attemptCount) {
  static constexpr std::array<int, 4> kBackoffSeconds = {1, 5, 30, 120};
  if (attemptCount == 0)
    return std::chrono::seconds(0);
  const size_t index = std::min(attemptCount, kBackoffSeconds.size()) - 1;
  return std::chrono::seconds(kBackoffSeconds[index]);
}

// Checks whether a cached resolved path still points at an existing file.
bool HasValidResolvedPath(const ResourceSyncState::PathResolutionEntry &entry,
                          const ResourceSyncCallbacks &callbacks) {
  if (entry.resolvedPath.empty())
    return false;

  const PathExistenceResult existence =
      CheckUtf8PathExistsNoThrow(entry.resolvedPath);
  LogPathValidationError(callbacks, entry.resolvedPath, existence);
  return existence.exists && !existence.error;
}

// Checks whether a cached failed resolution is still inside its backoff window.
bool ShouldSkipResolveAttempt(const ResourceSyncState::PathResolutionEntry &entry,
                              RetryClock::time_point now) {
  return entry.attempted && entry.attemptCount > 0 && now < entry.nextRetryTime;
}

// Records a successful resource path resolution in the cache.
void MarkResolutionSuccess(ResourceSyncState::PathResolutionEntry &entry,
                           const std::string &resolvedPath,
                           RetryClock::time_point now) {
  entry.resolvedPath = resolvedPath;
  entry.attempted = true;
  entry.lastAttemptTime = now;
  entry.attemptCount = 0;
  entry.nextRetryTime = RetryClock::time_point{};
}

// Records a failed resource path resolution and schedules the next retry.
void MarkResolutionFailure(ResourceSyncState::PathResolutionEntry &entry,
                           RetryClock::time_point now) {
  entry.resolvedPath.clear();
  entry.attempted = true;
  entry.lastAttemptTime = now;
  ++entry.attemptCount;
  entry.nextRetryTime = now + ResolutionRetryDelayForAttempt(entry.attemptCount);
}

// Removes failed path-resolution entries so changed scenes can retry immediately.
void InvalidateNegativeResolutionCache(
    std::unordered_map<std::string, ResourceSyncState::PathResolutionEntry> &cache) {
  for (auto it = cache.begin(); it != cache.end();) {
    if (it->second.attemptCount > 0) {
      it = cache.erase(it);
      continue;
    }
    ++it;
  }
}

bool MatchesFileNameWithExtensionTolerance(const fs::path &candidate,
                                           const std::string &fileName);

// Compares two ASCII strings without considering letter case.
bool EqualIgnoreCaseAscii(std::string_view lhs, std::string_view rhs) {
  if (lhs.size() != rhs.size())
    return false;
  for (size_t i = 0; i < lhs.size(); ++i) {
    const unsigned char a = static_cast<unsigned char>(lhs[i]);
    const unsigned char b = static_cast<unsigned char>(rhs[i]);
    if (std::tolower(a) != std::tolower(b))
      return false;
  }
  return true;
}

// Checks whether a path is already present in a path list.
bool ContainsPath(const std::vector<fs::path> &paths, const fs::path &candidate) {
  return std::any_of(paths.begin(), paths.end(), [&](const fs::path &p) {
    return p == candidate;
  });
}

// Checks whether a candidate path matches a target file name with case-tolerant extensions.
bool MatchesFileNameWithExtensionTolerance(const fs::path &candidate,
                                           const std::string &fileName) {
  const fs::path target(fileName);
  const std::string candidateName = candidate.filename().string();
  if (candidateName == fileName)
    return true;

  if (candidate.stem().string() != target.stem().string())
    return false;
  return EqualIgnoreCaseAscii(candidate.extension().string(),
                              target.extension().string());
}

// Logs recursive-search diagnostics for bounded fallback resolution.
void LogRecursiveSearchDiagnostics(
    const ResourceSyncCallbacks &callbacks,
    const viewer3d::resources::BoundedRecursiveSearchDiagnostics &diagnostics) {
  if (!callbacks.appendConsoleMessage)
    return;

  for (const viewer3d::resources::BoundedRecursiveSearchResult &diagnostic : diagnostics) {
    if (diagnostic.skipped) {
      callbacks.appendConsoleMessage(
          "Recursive resource search skipped for " + diagnostic.fileName +
          " under " + diagnostic.baseDir + ": " + diagnostic.skipReason);
      continue;
    }

    if (!diagnostic.capped && diagnostic.skippedFolder) {
      callbacks.appendConsoleMessage(
          "Recursive resource search skipped protected folders while looking for " +
          diagnostic.fileName + " under " + diagnostic.baseDir + ".");
      continue;
    }

    std::string reason;
    if (diagnostic.cappedByFiles)
      reason = "file limit";
    else if (diagnostic.cappedByDirectories)
      reason = "directory limit";
    else if (diagnostic.cappedByTime)
      reason = "time limit";
    else
      reason = "configured limit";
    callbacks.appendConsoleMessage(
        "Recursive resource search capped by " + reason + " for " +
        diagnostic.fileName + " under " + diagnostic.baseDir + " after visiting " +
        std::to_string(diagnostic.visitedFiles) + " files and " +
        std::to_string(diagnostic.visitedDirectories) + " directories.");
  }
}

// Decodes simple percent escapes that appear in imported resource paths.
std::string DecodePathEscapes(const std::string &input) {
  std::string out;
  out.reserve(input.size());
  for (size_t i = 0; i < input.size(); ++i) {
    if (i + 2 < input.size() && input[i] == '%' && input[i + 1] == '2' &&
        (input[i + 2] == '0')) {
      out.push_back(' ');
      i += 2;
      continue;
    }
    out.push_back(input[i]);
  }
  return out;
}

// Resolves an existing path while collecting non-throwing filesystem diagnostics.
std::string ResolveExistingPath(
    const fs::path &path,
    std::vector<PathValidationDiagnostic> *diagnostics = nullptr) {
  if (path.empty())
    return {};

  std::error_code ec;
  const PathExistenceResult existence = CheckPathExistsNoThrow(path);
  if (existence.exists && !existence.error)
    return path.string();
  AddPathValidationDiagnostic(diagnostics, path, existence);
  if (existence.error && path.is_absolute())
    return path.string();

  const fs::path parent = path.parent_path();
  const fs::path filename = path.filename();
  if (parent.empty() || filename.empty())
    return {};

  const std::string stem = filename.stem().string();
  const std::string ext = filename.extension().string();
  if (stem.empty() || ext.empty())
    return {};

  for (const auto &entry : fs::directory_iterator(parent, ec)) {
    if (ec)
      break;
    if (!entry.is_regular_file(ec) || ec) {
      ec.clear();
      continue;
    }
    const fs::path candidate = entry.path().filename();
    if (candidate.stem().string() != stem)
      continue;
    if (!EqualIgnoreCaseAscii(candidate.extension().string(), ext))
      continue;
    return entry.path().string();
  }
  if (ec) {
    PathExistenceResult result;
    result.error = ec;
    AddPathValidationDiagnostic(diagnostics, parent, result);
    if (path.is_absolute())
      return path.string();
  }
  return {};
}

// Resolves paths that contain a library-root suffix against known library roots.
std::string ResolveFromLibrarySuffix(
    const std::string &base, const std::string &spec,
    std::vector<PathValidationDiagnostic> *diagnostics = nullptr) {
  fs::path specPath(spec);
  std::vector<fs::path> parts;
  for (const auto &part : specPath) {
    if (!part.empty())
      parts.push_back(part);
  }

  fs::path suffix;
  bool foundLibrary = false;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (!EqualIgnoreCaseAscii(parts[i].string(), "library"))
      continue;
    foundLibrary = true;
    for (size_t j = i; j < parts.size(); ++j)
      suffix /= parts[j];
    break;
  }
  if (!foundLibrary || suffix.empty())
    return {};

  std::error_code ec;
  std::vector<fs::path> roots;
  if (!base.empty())
    roots.push_back(fs::path(base));

  const fs::path installedLibraryRoot = ProjectUtils::GetBaseLibraryPath("");
  if (!installedLibraryRoot.empty() && !ContainsPath(roots, installedLibraryRoot))
    roots.push_back(installedLibraryRoot);

  const fs::path writableLibraryRoot = PathUtils::PathFromUtf8(ProjectUtils::GetWritableLibraryPath(""));
  if (!writableLibraryRoot.empty() && !ContainsPath(roots, writableLibraryRoot))
    roots.push_back(writableLibraryRoot);

  const fs::path cwd = fs::current_path(ec);
  if (!ec && !cwd.empty() && !ContainsPath(roots, cwd))
    roots.push_back(cwd);

  for (const fs::path &root : roots) {
    for (fs::path probe = root; !probe.empty(); probe = probe.parent_path()) {
      const std::string resolved = ResolveExistingPath(probe / suffix, diagnostics);
      if (!resolved.empty())
        return resolved;
      if (probe == probe.parent_path())
        break;
    }
  }

  return {};
}

// Resolves direct resource file-name matches from default Perastage library locations.
std::string ResolveFromDefaultLibrary(
    const std::string &fileName,
    std::vector<PathValidationDiagnostic> *diagnostics = nullptr) {
  if (fileName.empty())
    return {};

  const std::array<std::string, 3> librarySubdirs = {
      "fixtures", "trusses", "scene_objects"};
  for (const std::string &subdir : librarySubdirs) {
    const fs::path root = PathUtils::PathFromUtf8(ProjectUtils::GetDefaultLibraryPath(subdir));
    const std::string directResolved =
        ResolveExistingPath(root / fileName, diagnostics);
    if (!directResolved.empty())
      return directResolved;
  }
  return {};
}

// Trims whitespace and wrapping quotes from an imported path reference.
std::string TrimPathRef(std::string value) {
  auto isTrim = [](unsigned char c) {
    return std::isspace(c) != 0 || c == '\r' || c == '\n' || c == '\t';
  };

  while (!value.empty() && isTrim(static_cast<unsigned char>(value.front())))
    value.erase(value.begin());
  while (!value.empty() && isTrim(static_cast<unsigned char>(value.back())))
    value.pop_back();

  if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
    return value.substr(1, value.size() - 2);

  return value;
}

// Normalizes path separators to the current platform separator.
std::string NormalizePath(const std::string &p) {
  std::string out = p;
  char sep = static_cast<char>(fs::path::preferred_separator);
  std::replace(out.begin(), out.end(), '\\', sep);
  std::replace(out.begin(), out.end(), '/', sep);
  return out;
}

// Resolves a GDTF resource specification against scene and library paths.
std::string ResolveGdtfPath(
    const std::string &base, const std::string &spec,
    bool allowRecursiveFallback = false,
    std::vector<PathValidationDiagnostic> *diagnostics = nullptr,
    viewer3d::resources::BoundedRecursiveSearchDiagnostics *recursiveDiagnostics =
        nullptr) {
  const std::string cleanSpec = DecodePathEscapes(TrimPathRef(spec));
  if (cleanSpec.empty())
    return {};

  const std::array<std::string, 2> variants = {cleanSpec,
                                               NormalizePath(cleanSpec)};

  for (const std::string &variant : variants) {
    fs::path absoluteCandidate = fs::path(variant);
    if (absoluteCandidate.is_absolute()) {
      const std::string absoluteResolved =
          ResolveExistingPath(absoluteCandidate, diagnostics);
      if (!absoluteResolved.empty())
        return absoluteResolved;
    }

    const std::string relativeResolved =
        ResolveExistingPath(fs::path(base) / absoluteCandidate, diagnostics);
    if (!relativeResolved.empty())
      return relativeResolved;

    fs::path utf8AbsoluteCandidate = PathUtils::PathFromUtf8(variant);
    if (utf8AbsoluteCandidate.is_absolute()) {
      const std::string utf8AbsoluteResolved =
          ResolveExistingPath(utf8AbsoluteCandidate, diagnostics);
      if (!utf8AbsoluteResolved.empty())
        return utf8AbsoluteResolved;
    }

    const std::string utf8RelativeResolved =
        ResolveExistingPath(fs::path(base) / utf8AbsoluteCandidate, diagnostics);
    if (!utf8RelativeResolved.empty())
      return utf8RelativeResolved;
  }

  const std::string librarySuffixResolved =
      ResolveFromLibrarySuffix(base, cleanSpec, diagnostics);
  if (!librarySuffixResolved.empty())
    return librarySuffixResolved;

  const std::string fileName = fs::path(cleanSpec).filename().string();
  const std::string defaultLibraryResolved =
      ResolveFromDefaultLibrary(fileName, diagnostics);
  if (!defaultLibraryResolved.empty())
    return defaultLibraryResolved;

  if (allowRecursiveFallback)
    return viewer3d::resources::ResolveFromBoundedRecursiveFallback(
        base, fileName, recursiveDiagnostics);
  return {};
}

// Resolves a model resource reference using the shared resource path rules.
std::string ResolveModelPath(
    const std::string &base, const std::string &modelRef,
    bool allowRecursiveFallback = false,
    std::vector<PathValidationDiagnostic> *diagnostics = nullptr,
    viewer3d::resources::BoundedRecursiveSearchDiagnostics *recursiveDiagnostics =
        nullptr) {
  return ResolveGdtfPath(base, modelRef, allowRecursiveFallback, diagnostics,
                         recursiveDiagnostics);
}

// Combines two hash values into a stable aggregate hash.
size_t HashCombine(size_t seed, size_t value) {
  return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6U) + (seed >> 2U));
}

// Hashes a string value for scene-signature calculations.
size_t HashString(const std::string &value) { return std::hash<std::string>{}(value); }

// Hashes a float after quantizing it for stable scene signatures.
size_t HashFloat(float value) {
  return std::hash<int>{}(std::lround(value * 1000.0f));
}

// Hashes a transform matrix for scene-signature calculations.
size_t HashMatrix(const Matrix &m) {
  size_t hash = 0;
  for (float value : m.u)
    hash = HashCombine(hash, HashFloat(value));
  for (float value : m.v)
    hash = HashCombine(hash, HashFloat(value));
  for (float value : m.w)
    hash = HashCombine(hash, HashFloat(value));
  for (float value : m.o)
    hash = HashCombine(hash, HashFloat(value));
  return hash;
}

// Hash render content only; read-only Model inspection metadata does not change identity.
size_t HashGeometryTreeVersion(const GdtfGeometryTree &tree) {
  size_t hash = HashCombine(HashString("nodes"), tree.nodes.size());
  for (const GdtfNode3D &node : tree.nodes) {
    hash = HashCombine(hash, HashString(node.stableName));
    hash = HashCombine(hash, static_cast<size_t>(node.type));
    hash = HashCombine(hash, static_cast<size_t>(node.parentIndex + 1));
    hash = HashCombine(hash, HashMatrix(node.localTransform));
    hash = HashCombine(hash, HashMatrix(node.worldTransform));
    hash = HashCombine(hash, static_cast<size_t>(node.isLens ? 1 : 0));
    hash = HashCombine(hash, static_cast<size_t>(node.hasMesh ? 1 : 0));
  }

  hash = HashCombine(hash, HashString("axis"));
  for (int nodeIndex : tree.axisNodeIndices)
    hash = HashCombine(hash, static_cast<size_t>(nodeIndex + 1));

  hash = HashCombine(hash, HashString("emitters"));
  for (int nodeIndex : tree.emitterNodeIndices)
    hash = HashCombine(hash, static_cast<size_t>(nodeIndex + 1));

  return hash;
}

// Builds the cache signature for a fixture node registry entry.
size_t BuildFixtureRegistrySignature(const std::string &uuid,
                                     const std::string &resolvedGdtfPath,
                                     const Matrix &fixtureTransform,
                                     size_t geometryTreeVersion) {
  size_t signature = HashString(uuid);
  signature = HashCombine(signature, HashString(resolvedGdtfPath));
  signature = HashCombine(signature, HashMatrix(fixtureTransform));
  signature = HashCombine(signature, geometryTreeVersion);
  return signature;
}

// Creates a fixture scene node from a GDTF template node and fixture transform.
FixtureSceneNode BuildInstancedFixtureNode(const GdtfNode3D &templateNode,
                                          const Matrix &fixtureTransform,
                                          int parentIndexOffset) {
  FixtureSceneNode node;
  node.stableName = templateNode.stableName;
  node.parentIndex = templateNode.parentIndex < 0
                         ? parentIndexOffset
                         : templateNode.parentIndex + parentIndexOffset + 1;
  node.localTransform = templateNode.localTransform;
  node.worldTransform = MatrixUtils::Multiply(fixtureTransform, templateNode.worldTransform);
  node.isAxis = templateNode.type == GdtfNodeType::Axis;
  node.isEmitter = templateNode.type == GdtfNodeType::Emitter;
  return node;
}

// Loads a scene-object model from disk based on its file extension and caches GPU-ready data.
void EnsureModelLoaded(const std::string &path, ResourceSyncState &state,
                       const ResourceSyncCallbacks &callbacks,
                       const viewer3d::resources::MeshProcessingOptions &meshProcessingOptions,
                       bool &assetsChanged) {
  if (path.empty())
    return;

  const auto currentRevision =
      viewer3d::resources::ReadPhysicalAssetRevision(path);
  auto loaded = state.loadedMeshes.find(path);
  auto loadedRevision = state.loadedMeshRevisions.find(path);
  if (loaded != state.loadedMeshes.end() &&
      loadedRevision != state.loadedMeshRevisions.end() &&
      currentRevision.metadataAvailable &&
      loadedRevision->second == currentRevision)
    return;
  if (loaded != state.loadedMeshes.end()) {
    if (callbacks.releaseMeshBuffers)
      callbacks.releaseMeshBuffers(loaded->second);
    state.loadedMeshes.erase(loaded);
    state.loadedMeshRevisions.erase(path);
    assetsChanged = true;
  }

  Mesh mesh;
  bool loadedFromSource = false;

  if (meshProcessingOptions.enableDiskCache &&
      viewer3d::resources::TryLoadMeshCache(path, mesh)) {
    loadedFromSource = true;
  }

  std::string ext = fs::path(path).extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (!loadedFromSource) {
    std::string loadException;
    try {
      if (ext == ".3ds") {
        performance::Scope metric(performance::Work::ThreeDsLoad);
        loadedFromSource = Load3DS(path, mesh,
                         meshProcessingOptions.applyThreeDsObjectTransforms, nullptr, true, state.lastSceneBasePath);
      }
      else if (ext == ".glb")
        loadedFromSource = LoadGLB(path, mesh, nullptr, true, state.lastSceneBasePath);
      else if (ext == ".obj") {
        std::string objError;
        loadedFromSource = LoadOBJ(path, mesh, &objError);
        if (!loadedFromSource && callbacks.appendConsoleMessage)
          callbacks.appendConsoleMessage("OBJ load failed for " + path + ": " + objError);
      }
    } catch (const std::exception &ex) {
      loadException = ex.what();
    } catch (...) {
      loadException = "unknown loader exception";
    }

    if (!loadException.empty() && callbacks.appendConsoleMessage)
      callbacks.appendConsoleMessage("Model load exception for " + path + ": " + loadException);

    if (loadedFromSource && meshProcessingOptions.enableMeshOptimization)
      viewer3d::resources::OptimizeMeshForRuntime(mesh);

    if (loadedFromSource && meshProcessingOptions.enableDiskCache)
      viewer3d::resources::TrySaveMeshCache(path, mesh);
  }

  if (loadedFromSource) {
    if (callbacks.setupMeshBuffers)
      callbacks.setupMeshBuffers(mesh);
    state.loadedMeshes[path] = std::move(mesh);
    state.loadedMeshRevisions[path] = currentRevision;
    assetsChanged = true;
  } else if (callbacks.appendConsoleMessage) {
    callbacks.appendConsoleMessage("Failed to load model: " + path);
  }
}

// Uploads mesh buffers for all loaded GDTF objects when a setup callback exists.
void SetupGdtfMeshBuffers(std::vector<GdtfObject> &objects,
                          const ResourceSyncCallbacks &callbacks) {
  if (!callbacks.setupMeshBuffers)
    return;

  for (auto &object : objects)
    callbacks.setupMeshBuffers(object.mesh);
}

// Releases GPU mesh buffers for all cached GDTF objects when a release callback exists.
void ReleaseGdtfMeshBuffers(ResourceSyncState &state,
                            const ResourceSyncCallbacks &callbacks) {
  if (!callbacks.releaseMeshBuffers)
    return;

  for (auto &[path, objects] : state.loadedGdtf) {
    (void)path;
    for (auto &object : objects)
      callbacks.releaseMeshBuffers(object.mesh);
  }
}

} // namespace

// Builds the mode-aware key used for loaded GDTF resources.
std::string BuildGdtfResourceKey(const std::string &resolvedPath,
                                 const std::string &modeName) {
  return resolvedPath + "\nmode=" + modeName;
}

// Synchronizes visible scene resources with cached models, GDTFs, and fixture nodes.
ResourceSyncResult ResourceSyncSystem::Sync(
    const std::string &basePath,
    const std::vector<const std::pair<const std::string, Truss> *> &sceneTrusses,
    const std::vector<const std::pair<const std::string, SceneObject> *> &sceneObjects,
    const std::vector<const std::pair<const std::string, Fixture> *> &sceneFixtures,
    const std::vector<const std::pair<const std::string, Truss> *> &visibleTrusses,
    const std::vector<const std::pair<const std::string, SceneObject> *> &visibleObjects,
    const std::vector<const std::pair<const std::string, Fixture> *> &visibleFixtures,
    ResourceSyncState &state, const ResourceSyncCallbacks &callbacks) {
  performance::Scope metric(performance::Work::ResourceSync);
  ResourceSyncResult result;

  const viewer3d::resources::MeshProcessingOptions meshProcessingOptions =
      callbacks.meshProcessingOptions.value_or(
          viewer3d::resources::MeshProcessingOptions{});
  std::optional<CacheService::ViewerCacheBatch> cacheBatch;
  if (meshProcessingOptions.enableDiskCache) cacheBatch.emplace();

  if (state.lastSceneBasePath != basePath) {
    state.workBudget.Cancel();
    state.lastRequestGeneration.reset();
    for (auto &[path, mesh] : state.loadedMeshes) {
      (void)path;
      if (callbacks.releaseMeshBuffers)
        callbacks.releaseMeshBuffers(mesh);
    }
    state.loadedMeshes.clear();
    state.loadedMeshRevisions.clear();
    ReleaseGdtfMeshBuffers(state, callbacks);
    state.loadedGdtf.clear();
    state.loadedGdtfRevisions.clear();
    state.attemptedGdtfRevisions.clear();
    state.loadedGdtfGeometryTrees.clear();
    state.fixturePoseRadii.clear();
    state.fixtureNodeRegistry.clear();
    state.fixtureAnchorRegistry.clear();
    state.fixtureRegistrySignatureByUuid.clear();
    state.geometryTreeVersionByResolvedGdtfPath.clear();
    state.failedGdtfReasons.clear();
    state.failedGdtfAttemptCounts.clear();
    state.reportedGdtfFailureCounts.clear();
    state.reportedGdtfFailureReasons.clear();
    state.resolvedGdtfSpecs.clear();
    state.resolvedModelRefs.clear();
    state.lastSceneBasePath = basePath;
    result.assetsChanged = true;
  }

  if (!callbacks.requestGeneration ||
      callbacks.requestGeneration != state.lastRequestGeneration) {
    state.resolvedObjectParts.clear();
    performance::Scope signatureMetric(performance::Work::SceneSignature);
    size_t sceneSignature = HashString(basePath);
    for (const auto *entry : sceneTrusses) {
      const auto &[uuid, t] = *entry;
      sceneSignature = HashCombine(sceneSignature, HashString(uuid));
      sceneSignature = HashCombine(sceneSignature, HashString(t.symbolFile));
      sceneSignature = HashCombine(sceneSignature, HashMatrix(t.transform));
      sceneSignature = HashCombine(sceneSignature, HashFloat(t.lengthMm));
      sceneSignature = HashCombine(sceneSignature, HashFloat(t.widthMm));
      sceneSignature = HashCombine(sceneSignature, HashFloat(t.heightMm));
    }
    for (const auto *entry : sceneObjects) {
      const auto &[uuid, o] = *entry;
      sceneSignature = HashCombine(sceneSignature, HashString(uuid));
      sceneSignature = HashCombine(sceneSignature, HashString(o.modelFile));
      sceneSignature = HashCombine(sceneSignature, HashMatrix(o.transform));
      for (const auto &g : o.geometries) {
        sceneSignature = HashCombine(sceneSignature, HashString(g.modelFile));
        sceneSignature = HashCombine(sceneSignature, HashString(g.instanceKey));
        sceneSignature = HashCombine(sceneSignature, HashString(g.sourceSymbolUuid));
        sceneSignature = HashCombine(sceneSignature, HashString(g.sourceSymdefUuid));
        sceneSignature = HashCombine(sceneSignature, HashMatrix(g.localTransform));
      }
    }
    for (const auto *entry : sceneFixtures) {
      const auto &[uuid, f] = *entry;
      sceneSignature = HashCombine(sceneSignature, HashString(uuid));
      sceneSignature = HashCombine(sceneSignature, HashString(f.gdtfSpec));
      sceneSignature = HashCombine(sceneSignature, HashString(f.gdtfMode));
      sceneSignature = HashCombine(sceneSignature, HashMatrix(f.transform));
    }

    if (!state.hasSceneSignature || sceneSignature != state.lastSceneSignature) {
      state.firstSyncTime = std::chrono::steady_clock::now();
      state.firstVisibleRecorded = false;
      state.lastSceneSignature = sceneSignature;
      state.hasSceneSignature = true;
      result.sceneChanged = true;
      size_t references = sceneTrusses.size() + sceneFixtures.size();
      for (const auto *entry : sceneObjects)
        references += std::max(size_t(1), entry->second.geometries.size());
      performance::Count(performance::Work::References, references);

      // Retry previously failed GDTF loads whenever the visible scene changes.
      // This prevents stale failure caches when a fixture GDTF path is updated
      // (or a previously invalid file gets replaced) without changing basePath.
      state.failedGdtfReasons.clear();
      state.failedGdtfAttemptCounts.clear();
      state.reportedGdtfFailureCounts.clear();
      state.reportedGdtfFailureReasons.clear();
      InvalidateNegativeResolutionCache(state.resolvedGdtfSpecs);
      InvalidateNegativeResolutionCache(state.resolvedModelRefs);
    }
    state.lastRequestGeneration = callbacks.requestGeneration;
  }
  result.sceneSignature = state.lastSceneSignature;
  result.hasSceneSignature = state.hasSceneSignature;

  // Synchronous callers intentionally revalidate; interactive continuation does
  // no filesystem work for resource identities already completed this generation.
  if (!callbacks.requestGeneration) state.workBudget.Cancel();
  const bool newGeneration = state.workBudget.Begin(
      callbacks.requestGeneration.value_or(0), callbacks.maxResources, callbacks.timeBudget);
  if (newGeneration) {
    state.workRequests.Clear();
    state.resourcesFailed = 0;
    state.visibleFixtureInstances.clear();
    for (const auto *entry : visibleFixtures) {
      state.workRequests.Add(entry->second.gdtfSpec, entry->second.gdtfMode, true);
      const auto &f = entry->second;
      state.visibleFixtureInstances.push_back({entry->first, f.gdtfSpec, f.gdtfMode, f.transform});
    }
    for (const auto *entry : visibleTrusses)
      state.workRequests.Add(entry->second.symbolFile);
    for (const auto *entry : visibleObjects) {
      if (entry->second.geometries.empty()) state.workRequests.Add(entry->second.modelFile);
      else for (const auto &geometry : entry->second.geometries)
        state.workRequests.Add(geometry.modelFile);
    }
  }
  std::unordered_set<std::string> processedModelPaths;
  auto loadResolvedModel = [&](const std::string &path) {
    if (!path.empty() && processedModelPaths.insert(path).second)
      EnsureModelLoaded(path, state, callbacks, meshProcessingOptions, result.assetsChanged);
  };
  auto ensureGdtfResolvedPath = [&](const std::string &spec) {
    const std::string cleanSpec = TrimPathRef(spec);
    if (cleanSpec.empty())
      return;
    const std::string key =
        viewer3d::resources::BuildResourceReferenceCacheKey(cleanSpec);
    auto [it, inserted] =
        state.resolvedGdtfSpecs.try_emplace(key, ResourceSyncState::PathResolutionEntry{});
    if (!inserted && HasValidResolvedPath(it->second, callbacks))
      return;

    const RetryClock::time_point now = CurrentRetryTime();
    if (ShouldSkipResolveAttempt(it->second, now))
      return;

    std::vector<PathValidationDiagnostic> pathDiagnostics;
    viewer3d::resources::BoundedRecursiveSearchDiagnostics recursiveDiagnostics;
    const std::string resolvedPath =
        ResolveGdtfPath(basePath, cleanSpec, true, &pathDiagnostics,
                        &recursiveDiagnostics);
    if (!resolvedPath.empty()) {
      const PathExistenceResult existence =
          CheckUtf8PathExistsNoThrow(resolvedPath);
      if (existence.exists && !existence.error) {
        LogRecursiveSearchDiagnostics(callbacks, recursiveDiagnostics);
        MarkResolutionSuccess(it->second, resolvedPath, now);
        return;
      }
      if (existence.error)
        LogPathValidationError(callbacks, resolvedPath, existence);
      else
        LogPathValidationDiagnostics(callbacks, pathDiagnostics);
    } else {
      LogPathValidationDiagnostics(callbacks, pathDiagnostics);
      LogRecursiveSearchDiagnostics(callbacks, recursiveDiagnostics);
    }
    MarkResolutionFailure(it->second, now);
  };

  auto ensureModelResolvedPath = [&](const std::string &modelRef) {
    const std::string cleanModelRef = TrimPathRef(modelRef);
    if (cleanModelRef.empty())
      return;
    const std::string key =
        viewer3d::resources::BuildResourceReferenceCacheKey(cleanModelRef);
    auto [it, inserted] =
        state.resolvedModelRefs.try_emplace(key, ResourceSyncState::PathResolutionEntry{});
    if (!inserted && HasValidResolvedPath(it->second, callbacks)) {
      loadResolvedModel(it->second.resolvedPath);
      return;
    }

    const RetryClock::time_point now = CurrentRetryTime();
    if (ShouldSkipResolveAttempt(it->second, now))
      return;

    std::vector<PathValidationDiagnostic> pathDiagnostics;
    viewer3d::resources::BoundedRecursiveSearchDiagnostics recursiveDiagnostics;
    const std::string resolvedPath =
        ResolveModelPath(basePath, cleanModelRef, true, &pathDiagnostics,
                         &recursiveDiagnostics);
    if (!resolvedPath.empty()) {
      const PathExistenceResult existence =
          CheckUtf8PathExistsNoThrow(resolvedPath);
      if (existence.exists && !existence.error) {
        LogRecursiveSearchDiagnostics(callbacks, recursiveDiagnostics);
        MarkResolutionSuccess(it->second, resolvedPath, now);
        loadResolvedModel(resolvedPath);
        return;
      }
      if (existence.error)
        LogPathValidationError(callbacks, resolvedPath, existence);
      else
        LogPathValidationDiagnostics(callbacks, pathDiagnostics);
    } else {
      LogPathValidationDiagnostics(callbacks, pathDiagnostics);
      LogRecursiveSearchDiagnostics(callbacks, recursiveDiagnostics);
    }
    MarkResolutionFailure(it->second, now);
  };

  std::unordered_map<std::string, size_t> gdtfErrorCounts;
  std::unordered_map<std::string, std::string> gdtfErrorReasons;
  std::unordered_set<std::string> processedGdtfPaths;
  std::unordered_set<std::string> missingGdtfSpecs;

  while (!state.workRequests.Empty()) {
    const auto &request = state.workRequests.Front();
    if (!state.workBudget.Acquire(request.key)) break;
    state.workRequests.Advance();
    if (!request.gdtf) {
      ensureModelResolvedPath(request.reference);
      const auto key = viewer3d::resources::BuildResourceReferenceCacheKey(request.reference);
      const auto path = state.resolvedModelRefs.find(key);
      if (path == state.resolvedModelRefs.end() ||
          !state.loadedMeshes.contains(path->second.resolvedPath)) ++state.resourcesFailed;
      continue;
    }
    Fixture f;
    f.gdtfSpec = request.reference;
    f.gdtfMode = request.mode;
    ensureGdtfResolvedPath(f.gdtfSpec);

    auto gdtfPathIt = state.resolvedGdtfSpecs.find(
        viewer3d::resources::BuildResourceReferenceCacheKey(f.gdtfSpec));
    const std::string gdtfPath =
        (gdtfPathIt != state.resolvedGdtfSpecs.end() && gdtfPathIt->second.attempted)
            ? gdtfPathIt->second.resolvedPath
            : std::string();

    if (gdtfPath.empty()) {
      ++state.resourcesFailed;
      ++gdtfErrorCounts[f.gdtfSpec];
      gdtfErrorReasons[f.gdtfSpec] = "GDTF file not found";
      if (!missingGdtfSpecs.insert(f.gdtfSpec).second)
        continue;
      continue;
    }

    const std::string resourceKey = BuildGdtfResourceKey(gdtfPath, f.gdtfMode);
    if (!processedGdtfPaths.insert(resourceKey).second) continue;
    const auto currentRevision =
        viewer3d::resources::ReadPhysicalAssetRevision(gdtfPath);
    auto attemptedRevision = state.attemptedGdtfRevisions.find(resourceKey);
    if (attemptedRevision != state.attemptedGdtfRevisions.end() &&
        attemptedRevision->second != currentRevision) {
      state.failedGdtfReasons.erase(resourceKey);
      state.failedGdtfAttemptCounts.erase(resourceKey);
      state.reportedGdtfFailureCounts.erase(resourceKey);
      state.reportedGdtfFailureReasons.erase(resourceKey);
    }
    auto loadedRevision = state.loadedGdtfRevisions.find(resourceKey);
    const bool revisionMatches =
        currentRevision.metadataAvailable &&
        loadedRevision != state.loadedGdtfRevisions.end() &&
        loadedRevision->second == currentRevision;
    if (state.loadedGdtf.find(resourceKey) != state.loadedGdtf.end() &&
        !revisionMatches) {
      ResourceSyncSystem::InvalidatePhysicalAsset(
          gdtfPath, f.gdtfMode, state, callbacks);
      result.assetsChanged = true;
    }
    auto failedIt = state.failedGdtfReasons.find(resourceKey);
    if (failedIt != state.failedGdtfReasons.end()) {
      const size_t attempts = state.failedGdtfAttemptCounts[resourceKey];
      if (attempts >= 3) {
        ++state.resourcesFailed;
        ++gdtfErrorCounts[resourceKey];
        gdtfErrorReasons[resourceKey] = failedIt->second;
        continue;
      }
      state.failedGdtfReasons.erase(failedIt);
    }


    if (state.loadedGdtf.find(resourceKey) == state.loadedGdtf.end()) {
      std::vector<GdtfObject> objs;
      std::string gdtfError;
      bool loadedFromDiskCache = false;
      try {
        if (meshProcessingOptions.enableDiskCache &&
            viewer3d::resources::TryLoadGdtfCache(gdtfPath, f.gdtfMode, objs)) {
          loadedFromDiskCache = true;
        } else if (LoadGdtf(gdtfPath, objs, f.gdtfMode, &gdtfError)) {
          if (meshProcessingOptions.enableMeshOptimization)
            viewer3d::resources::OptimizeGdtfObjectsForRuntime(objs);
          if (meshProcessingOptions.enableDiskCache)
            viewer3d::resources::TrySaveGdtfCache(gdtfPath, f.gdtfMode, objs);
        }
      } catch (const std::exception &ex) {
        gdtfError = ex.what();
      } catch (...) {
        gdtfError = "unknown GDTF loader exception";
      }

      if (!objs.empty()) {
#ifndef NDEBUG
        Logger::Instance().Log(
            Logger::Level::Debug,
            "GDTF runtime resource path=" + gdtfPath + " mode=\"" +
                f.gdtfMode + "\" source=" +
                (loadedFromDiskCache ? "disk_cache" : "fresh_parse") +
                " revision_size=" + std::to_string(currentRevision.fileSize) +
                " revision_mtime=" +
                std::to_string(currentRevision.modificationTimeNs) + ' ' +
                BuildGdtfObjectSignature(objs));
#endif
        SetupGdtfMeshBuffers(objs, callbacks);
        state.loadedGdtf[resourceKey] = std::move(objs);
        state.loadedGdtfRevisions[resourceKey] = currentRevision;
        state.attemptedGdtfRevisions[resourceKey] = currentRevision;
        state.failedGdtfAttemptCounts.erase(resourceKey);

        GdtfGeometryTree geometryTree;
        std::string geometryTreeError;
        if (LoadGdtfGeometryTree(gdtfPath, geometryTree, f.gdtfMode,
                                 &geometryTreeError)) {
          const size_t geometryTreeVersion = HashGeometryTreeVersion(geometryTree);
          state.fixturePoseRadii[resourceKey] = viewer3d::culling::FixturePoseRadius(geometryTree);
          state.loadedGdtfGeometryTrees[resourceKey] = std::move(geometryTree);
          state.geometryTreeVersionByResolvedGdtfPath[resourceKey] = geometryTreeVersion;
        } else {
          state.geometryTreeVersionByResolvedGdtfPath.erase(resourceKey);
        }

        result.assetsChanged = true;
      } else {
        ++state.resourcesFailed;
        std::string reason = gdtfError.empty() ? "Failed to load GDTF" : gdtfError;
        state.failedGdtfReasons[resourceKey] = reason;
        state.attemptedGdtfRevisions[resourceKey] = currentRevision;
        ++state.failedGdtfAttemptCounts[resourceKey];
        ++gdtfErrorCounts[resourceKey];
        gdtfErrorReasons[resourceKey] = reason;
        result.assetsChanged = true;
      }
    }
  }

  // Model-only continuation needs no fixture traversal or transform hashing.
  if (newGeneration || !processedGdtfPaths.empty()) {
    const auto &instances = state.visibleFixtureInstances;
    std::unordered_set<std::string> visibleFixtureUuids;
    visibleFixtureUuids.reserve(instances.size());
    for (const auto &fixture : instances)
      visibleFixtureUuids.insert(fixture.uuid);

    for (auto it = state.fixtureNodeRegistry.begin();
         it != state.fixtureNodeRegistry.end();) {
      if (visibleFixtureUuids.find(it->first) != visibleFixtureUuids.end()) {
        ++it;
        continue;
      }
      const std::string uuidToRemove = it->first;
      it = state.fixtureNodeRegistry.erase(it);
      state.fixtureAnchorRegistry.erase(uuidToRemove);
      state.fixtureRegistrySignatureByUuid.erase(uuidToRemove);
    }

    for (const auto &fixture : instances) {
      const auto &uuid = fixture.uuid;
      if (fixture.gdtfSpec.empty()) {
        state.fixtureNodeRegistry.erase(uuid);
        state.fixtureAnchorRegistry.erase(uuid);
        state.fixtureRegistrySignatureByUuid.erase(uuid);
        continue;
      }

      auto gdtfPathIt = state.resolvedGdtfSpecs.find(
          viewer3d::resources::BuildResourceReferenceCacheKey(fixture.gdtfSpec));
      if (gdtfPathIt == state.resolvedGdtfSpecs.end() || !gdtfPathIt->second.attempted ||
          gdtfPathIt->second.resolvedPath.empty()) {
        state.fixtureNodeRegistry.erase(uuid);
        state.fixtureAnchorRegistry.erase(uuid);
        state.fixtureRegistrySignatureByUuid.erase(uuid);
        continue;
      }

      const std::string resourceKey =
          BuildGdtfResourceKey(gdtfPathIt->second.resolvedPath, fixture.gdtfMode);
      auto treeIt = state.loadedGdtfGeometryTrees.find(resourceKey);
      if (treeIt == state.loadedGdtfGeometryTrees.end()) {
        state.fixtureNodeRegistry.erase(uuid);
        state.fixtureAnchorRegistry.erase(uuid);
        state.fixtureRegistrySignatureByUuid.erase(uuid);
        continue;
      }

      auto versionIt = state.geometryTreeVersionByResolvedGdtfPath.find(
          resourceKey);
      const size_t geometryTreeVersion = versionIt != state.geometryTreeVersionByResolvedGdtfPath.end()
                                             ? versionIt->second
                                             : HashGeometryTreeVersion(treeIt->second);
      const size_t fixtureSignature = BuildFixtureRegistrySignature(
          uuid, resourceKey, fixture.transform, geometryTreeVersion);

      auto signatureIt = state.fixtureRegistrySignatureByUuid.find(uuid);
      const bool hasStableRegistry = signatureIt != state.fixtureRegistrySignatureByUuid.end() &&
                                     signatureIt->second == fixtureSignature &&
                                     state.fixtureNodeRegistry.find(uuid) != state.fixtureNodeRegistry.end() &&
                                     state.fixtureAnchorRegistry.find(uuid) != state.fixtureAnchorRegistry.end();
      if (hasStableRegistry)
        continue;

      std::vector<FixtureSceneNode> instancedNodes;
      instancedNodes.reserve(treeIt->second.nodes.size() + 1);

      FixtureSceneNode rootNode;
      rootNode.stableName = "Fixture_" + uuid;
      rootNode.parentIndex = -1;
      rootNode.localTransform = fixture.transform;
      rootNode.worldTransform = fixture.transform;
      instancedNodes.push_back(rootNode);

      FixtureAnchorRegistryEntry anchors;
      anchors.fixtureRootName = rootNode.stableName;

      for (const GdtfNode3D &templateNode : treeIt->second.nodes) {
        FixtureSceneNode node = BuildInstancedFixtureNode(templateNode, fixture.transform, 0);
        if (node.isAxis)
          anchors.axisNodes.push_back(node);
        if (node.isEmitter)
          anchors.emitterNodes.push_back(node);
        instancedNodes.push_back(std::move(node));
      }

      state.fixtureNodeRegistry[uuid] = std::move(instancedNodes);
      state.fixtureAnchorRegistry[uuid] = std::move(anchors);
      state.fixtureRegistrySignatureByUuid[uuid] = fixtureSignature;
    }
  }

  if (callbacks.appendConsoleMessage) {
    for (const auto &[path, count] : gdtfErrorCounts) {
      const std::string &reason = gdtfErrorReasons[path];
      auto prevCountIt = state.reportedGdtfFailureCounts.find(path);
      auto prevReasonIt = state.reportedGdtfFailureReasons.find(path);
      const bool sameCount = prevCountIt != state.reportedGdtfFailureCounts.end() &&
                             prevCountIt->second == count;
      const bool sameReason = prevReasonIt != state.reportedGdtfFailureReasons.end() &&
                              prevReasonIt->second == reason;
      if (sameCount && sameReason)
        continue;

      if (count > 1) {
        callbacks.appendConsoleMessage("Failed to load GDTF " + path + " (" +
                                       std::to_string(count) +
                                       " fixtures): " + reason);
      } else {
        callbacks.appendConsoleMessage("Failed to load GDTF " + path + ": " + reason);
      }
      state.reportedGdtfFailureCounts[path] = count;
      state.reportedGdtfFailureReasons[path] = reason;
    }
  }

  state.workBudget.Finish();
  result.workPending = state.workBudget.HasPending();
  result.resourcesProcessed = state.workBudget.Processed();
  if (result.assetsChanged) state.resolvedObjectParts.clear();
  performance::Count(performance::Work::UniqueResources, result.resourcesProcessed);
  if (performance::Enabled() && !result.workPending) {
    std::unordered_set<std::string> resolvedPaths;
    for (const auto &[key, entry] : state.resolvedModelRefs)
      if (!entry.resolvedPath.empty()) resolvedPaths.insert(entry.resolvedPath);
    for (const auto &[key, entry] : state.resolvedGdtfSpecs)
      if (!entry.resolvedPath.empty()) resolvedPaths.insert(entry.resolvedPath);
    Logger::Instance().Log("unique_resolved_paths=" + std::to_string(resolvedPaths.size()) +
                           " " + performance::Summary());
  }
  return result;
}

// Invalidates cached runtime data for one physical asset and optional GDTF mode.
bool ResourceSyncSystem::InvalidatePhysicalAsset(
    const std::string &physicalPath,
    const std::optional<std::string> &exactMode, ResourceSyncState &state,
    const ResourceSyncCallbacks &callbacks) {
  state.resolvedObjectParts.clear();
  bool invalidated = false;
  const auto requestedRevision =
      viewer3d::resources::ReadPhysicalAssetRevision(physicalPath);
  auto meshIt = state.loadedMeshes.find(physicalPath);
  if (meshIt == state.loadedMeshes.end()) {
    for (auto candidate = state.loadedMeshRevisions.begin();
         candidate != state.loadedMeshRevisions.end(); ++candidate) {
      if (candidate->second.physicalPathIdentity ==
          requestedRevision.physicalPathIdentity) {
        meshIt = state.loadedMeshes.find(candidate->first);
        break;
      }
    }
  }
  if (meshIt != state.loadedMeshes.end()) {
    const std::string loadedPath = meshIt->first;
    if (callbacks.releaseMeshBuffers)
      callbacks.releaseMeshBuffers(meshIt->second);
    state.loadedMeshes.erase(meshIt);
    state.loadedMeshRevisions.erase(loadedPath);
    invalidated = true;
  }

  for (auto it = state.loadedGdtf.begin(); it != state.loadedGdtf.end();) {
    const auto revisionIt = state.loadedGdtfRevisions.find(it->first);
    const bool pathMatches =
        (revisionIt != state.loadedGdtfRevisions.end() &&
         revisionIt->second.physicalPathIdentity ==
             requestedRevision.physicalPathIdentity) ||
        it->first.starts_with(physicalPath + "\nmode=");
    const bool modeMatches =
        !exactMode || it->first.ends_with("\nmode=" + *exactMode);
    if (!pathMatches || !modeMatches) {
      ++it;
      continue;
    }
    if (callbacks.releaseMeshBuffers) {
      for (auto &object : it->second)
        callbacks.releaseMeshBuffers(object.mesh);
    }
    const std::string resourceKey = it->first;
    it = state.loadedGdtf.erase(it);
    state.loadedGdtfRevisions.erase(resourceKey);
    state.attemptedGdtfRevisions.erase(resourceKey);
    state.loadedGdtfGeometryTrees.erase(resourceKey);
    state.fixturePoseRadii.erase(resourceKey);
    state.geometryTreeVersionByResolvedGdtfPath.erase(resourceKey);
    state.failedGdtfReasons.erase(resourceKey);
    state.failedGdtfAttemptCounts.erase(resourceKey);
    state.reportedGdtfFailureCounts.erase(resourceKey);
    state.reportedGdtfFailureReasons.erase(resourceKey);
    invalidated = true;
  }
  for (auto it = state.attemptedGdtfRevisions.begin();
       it != state.attemptedGdtfRevisions.end();) {
    const bool pathMatches =
        it->second.physicalPathIdentity == requestedRevision.physicalPathIdentity;
    const bool modeMatches =
        !exactMode || it->first.ends_with("\nmode=" + *exactMode);
    if (!pathMatches || !modeMatches) {
      ++it;
      continue;
    }
    const std::string resourceKey = it->first;
    it = state.attemptedGdtfRevisions.erase(it);
    state.failedGdtfReasons.erase(resourceKey);
    state.failedGdtfAttemptCounts.erase(resourceKey);
    state.reportedGdtfFailureCounts.erase(resourceKey);
    state.reportedGdtfFailureReasons.erase(resourceKey);
    invalidated = true;
  }
  if (invalidated) {
    state.fixtureNodeRegistry.clear();
    state.fixtureAnchorRegistry.clear();
    state.fixtureRegistrySignatureByUuid.clear();
  }
  return invalidated;
}

// CPU consumers use the same scene/library resolver as render resource loading.
std::string viewer3d::resources::ResolveSceneResourcePath(
    const std::string &base, const std::string &reference) {
  return ResolveGdtfPath(base, reference);
}
