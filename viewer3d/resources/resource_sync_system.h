#pragma once

#include "mesh.h"
#include "runtime_mesh_cache.h"
#include "gdtf_geometry_types.h"
#include "mesh_processing.h"
#include "fixture.h"
#include "sceneobject.h"
#include "truss.h"
#include "physical_asset_revision.h"
#include "resource_work_budget.h"
#include "resource_request_queue.h"
#include "progressive_load_policy.h"

#include <functional>
#include <optional>
#include <chrono>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct FixtureSceneNode {
  std::string stableName;
  int parentIndex = -1;
  Matrix localTransform = Matrix{};
  Matrix worldTransform = Matrix{};
  bool isAxis = false;
  bool isEmitter = false;
};

struct FixtureAnchorRegistryEntry {
  std::string fixtureRootName;
  std::vector<FixtureSceneNode> axisNodes;
  std::vector<FixtureSceneNode> emitterNodes;
};

struct ResourceSyncState {
  std::chrono::steady_clock::time_point firstSyncTime{};
  bool firstVisibleRecorded = false;
  bool meshResolvedThisFrame = false;
  struct SceneObjectMeshPart {
    const Mesh *mesh = nullptr;
    Matrix localTransform = Matrix{};
    std::string modelKey;
    std::string instanceKey;
  };
  mutable std::unordered_map<const SceneObject *, std::vector<SceneObjectMeshPart>>
      resolvedObjectParts;
  viewer3d::resources::ResourceWorkBudget workBudget;
  viewer3d::resources::ResourceRequestQueue workRequests;
  size_t resourcesFailed = 0;
  // Owned registry inputs survive continuation without retaining scene pointers.
  struct FixtureResourceInstance {
    std::string uuid, gdtfSpec, gdtfMode;
    Matrix transform;
  };
  std::vector<FixtureResourceInstance> visibleFixtureInstances;
  std::optional<size_t> lastRequestGeneration;
  viewer3d::resources::RuntimeMeshCache runtimeMeshes;
  struct PathResolutionEntry {
    std::string resolvedPath;
    bool attempted = false;
    std::chrono::steady_clock::time_point lastAttemptTime{};
    size_t attemptCount = 0;
    std::chrono::steady_clock::time_point nextRetryTime{};
  };

  std::unordered_map<std::string, Mesh> loadedMeshes;
  std::unordered_map<std::string, viewer3d::resources::PhysicalAssetRevision>
      loadedMeshRevisions;
  std::unordered_map<std::string, std::vector<GdtfObject>> loadedGdtf;
  std::unordered_map<std::string, viewer3d::resources::PhysicalAssetRevision>
      loadedGdtfRevisions;
  std::unordered_map<std::string, viewer3d::resources::PhysicalAssetRevision>
      attemptedGdtfRevisions;
  std::unordered_map<std::string, GdtfGeometryTree> loadedGdtfGeometryTrees;
  std::unordered_map<std::string, float> fixturePoseRadii;
  std::unordered_map<std::string, std::string> failedGdtfReasons;
  std::unordered_map<std::string, size_t> failedGdtfAttemptCounts;
  std::unordered_map<std::string, size_t> reportedGdtfFailureCounts;
  std::unordered_map<std::string, std::string> reportedGdtfFailureReasons;
  std::unordered_map<std::string, PathResolutionEntry> resolvedGdtfSpecs;
  std::unordered_map<std::string, PathResolutionEntry> resolvedModelRefs;
  std::unordered_map<std::string, std::vector<FixtureSceneNode>> fixtureNodeRegistry;
  std::unordered_map<std::string, FixtureAnchorRegistryEntry> fixtureAnchorRegistry;
  std::unordered_map<std::string, size_t> fixtureRegistrySignatureByUuid;
  std::unordered_map<std::string, size_t> geometryTreeVersionByResolvedGdtfPath;
  std::string lastSceneBasePath;
  size_t lastSceneSignature = 0;
  bool hasSceneSignature = false;
};

struct ResourceSyncCallbacks {
  // Absent generation retains the synchronous refresh/validation contract for
  // capture and direct callers. Interactive callers advance it on mutation.
  std::optional<size_t> requestGeneration;
  size_t maxResources = std::numeric_limits<size_t>::max();
  std::chrono::milliseconds timeBudget{0};
  std::function<void(Mesh &)> setupMeshBuffers;
  std::function<void(Mesh &)> releaseMeshBuffers;
  std::function<void(const std::string &)> appendConsoleMessage;
  std::optional<viewer3d::resources::MeshProcessingOptions> meshProcessingOptions;
};

struct ResourceSyncResult {
  bool workPending = false;
  size_t resourcesProcessed = 0;
  bool sceneChanged = false;
  bool assetsChanged = false;
  size_t sceneSignature = 0;
  bool hasSceneSignature = false;
};

// Builds the mode-aware key used for loaded GDTF resources.
std::string BuildGdtfResourceKey(const std::string &resolvedPath,
                                 const std::string &modeName);

class ResourceSyncSystem {
public:
  static ResourceSyncResult
  Sync(const std::string &basePath,
       const std::vector<const std::pair<const std::string, Truss> *> &sceneTrusses,
       const std::vector<const std::pair<const std::string, SceneObject> *> &sceneObjects,
       const std::vector<const std::pair<const std::string, Fixture> *> &sceneFixtures,
       const std::vector<const std::pair<const std::string, Truss> *> &visibleTrusses,
       const std::vector<const std::pair<const std::string, SceneObject> *> &visibleObjects,
       const std::vector<const std::pair<const std::string, Fixture> *> &visibleFixtures,
       ResourceSyncState &state, const ResourceSyncCallbacks &callbacks);

  static bool InvalidatePhysicalAsset(
      const std::string &physicalPath, const std::optional<std::string> &exactMode,
      ResourceSyncState &state, const ResourceSyncCallbacks &callbacks);
};
