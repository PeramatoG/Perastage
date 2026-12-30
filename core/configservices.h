#pragma once

#include "archive_resource_limits.h"
#include "layouts/LayoutImageResourceRegistry.h"

#include <optional>
#include <ostream>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>

namespace startup { struct Metrics; }
#include "mvrscene.h"
#include "ordered_scene_selection.h"
#include "project_cache_validation.h"
#include "project_archive_resource.h"
#include "project_save_diagnostic.h"
#include "symbols/project_fixture_symbols.h"

inline constexpr const char *DEFAULT_LAYER_NAME = "No Layer";

class UserPreferencesStore {
public:
  struct VariableInfo {
    std::string type;
    float defaultValue = 0.0f;
    float value = 0.0f;
    float minValue = 0.0f;
    float maxValue = 0.0f;
    std::vector<std::string> legacyNames;
  };

  void SetValue(const std::string &key, const std::string &value);
  std::optional<std::string> GetValue(const std::string &key) const;
  bool HasKey(const std::string &key) const;
  void RemoveKey(const std::string &key);
  void ClearValues();

  bool LoadFromFile(const std::string &path);
  bool LoadFromBuffer(const std::vector<std::uint8_t> &bytes);
  bool SaveToFile(const std::string &path) const;
  bool SaveToStream(std::ostream &out) const;
  static std::string GetUserConfigFile();
  bool LoadUserConfig();
  bool SaveUserConfig() const;

  void RegisterVariable(const std::string &name, const std::string &type,
                        float defVal, float minVal, float maxVal,
                        std::vector<std::string> legacyNames = {});
  float GetFloat(const std::string &name) const;
  void SetFloat(const std::string &name, float v);
  void ApplyDefaults();

  std::vector<std::string> GetFixturePrintColumns() const;
  void SetFixturePrintColumns(const std::vector<std::string> &cols);
  std::vector<std::string> GetTrussPrintColumns() const;
  void SetTrussPrintColumns(const std::vector<std::string> &cols);
  std::vector<std::string> GetSupportPrintColumns() const;
  void SetSupportPrintColumns(const std::vector<std::string> &cols);
  std::vector<std::string> GetSceneObjectPrintColumns() const;
  void SetSceneObjectPrintColumns(const std::vector<std::string> &cols);

private:
  void ApplyColumnDefaults();

  std::unordered_map<std::string, std::string> configData;
  std::unordered_map<std::string, VariableInfo> variables;
};

class SelectionState {
public:
  const std::vector<scene_grouping::SceneTransformTarget> &GetOrderedSelection() const { return orderedSelection.Items(); }
  const std::vector<std::string> &GetSelectedFixtures() const;
  void SetSelectedFixtures(const std::vector<std::string> &uuids);
  const std::vector<std::string> &GetSelectedTrusses() const;
  void SetSelectedTrusses(const std::vector<std::string> &uuids);
  const std::vector<std::string> &GetSelectedSupports() const;
  void SetSelectedSupports(const std::vector<std::string> &uuids);
  const std::vector<std::string> &GetSelectedSceneObjects() const;
  const std::vector<std::string> &GetSelectedGroupObjects() const;
  void SetSelectedGroupObjects(const std::vector<std::string> &uuids);
  void SetSelectedSceneObjects(const std::vector<std::string> &uuids);
  void RestoreOrderedSelection(const std::vector<scene_grouping::SceneTransformTarget> &ordered);
  void Prune(const MvrScene &scene);
  void Clear();

private:
  OrderedSceneSelection orderedSelection;
  std::vector<std::string> selectedFixtures;
  std::vector<std::string> selectedTrusses;
  std::vector<std::string> selectedSupports;
  std::vector<std::string> selectedSceneObjects;
  std::vector<std::string> selectedGroupObjects;
};

class LayerVisibilityState;

struct SceneAccessPreferences {
  std::optional<std::string> flags;
  std::optional<std::string> hiddenFixtureTypes;
  bool restoreFixtureTypeVisibility = false;
};

class HistoryManager {
public:
  struct Snapshot {
    MvrScene scene;
    std::vector<std::string> selFixtures;
    std::vector<std::string> selTrusses;
    std::vector<std::string> selSupports;
    std::vector<std::string> selSceneObjects;
    std::vector<std::string> selGroupObjects;
    std::string description;
    std::optional<std::string> layoutsCollection;
    std::optional<std::string> fixtureLabelOverrides;
    std::unordered_set<std::string> hiddenLayers;
    std::string currentLayer;
    symbols::ProjectFixtureSymbolStore fixtureSymbols;
    std::optional<layouts::LayoutImageResourceRegistry> layoutImageResources;
    std::vector<scene_grouping::SceneTransformTarget> selectionOrder;
    std::optional<std::string> riggingExtraWeights;
    SceneAccessPreferences sceneAccess;
    std::optional<std::string> dimensions;
    std::optional<SelectionState> selectionOnly;
  };

  void PushSelectionUndo(const SelectionState &selection, const std::string &description);
  bool UndoIsSelectionOnly() const { return CanUndo() && undoStack.back().selectionOnly.has_value(); }
  bool RedoIsSelectionOnly() const { return CanRedo() && redoStack.back().selectionOnly.has_value(); }

  void PushUndoState(const MvrScene &scene, const SelectionState &selection,
                     const std::string &description = "",
                     const std::optional<std::string> &layoutsCollection =
                         std::nullopt,
                     const LayerVisibilityState *layerState = nullptr,
                     const std::optional<std::string> &fixtureLabelOverrides =
                         std::nullopt,
                     const symbols::ProjectFixtureSymbolStore *fixtureSymbols = nullptr,
                     const layouts::LayoutImageResourceRegistry *layoutImageResources = nullptr,
                     const std::optional<std::string> &riggingExtraWeights = std::nullopt,
                     const SceneAccessPreferences &sceneAccess = {},
                     const std::optional<std::string> &dimensions = std::nullopt);
  bool CanUndo() const;
  bool CanRedo() const;
  // Optional metadata pointers are in/out: supply the departing state.
  std::string Undo(MvrScene &scene, SelectionState &selection,
                   std::optional<std::string> *layoutsCollection = nullptr,
                   LayerVisibilityState *layerState = nullptr,
                   std::optional<std::string> *fixtureLabelOverrides = nullptr,
                   symbols::ProjectFixtureSymbolStore *fixtureSymbols = nullptr,
                   layouts::LayoutImageResourceRegistry *layoutImageResources = nullptr,
                   std::optional<std::string> *riggingExtraWeights = nullptr,
                   SceneAccessPreferences *sceneAccess = nullptr,
                   std::optional<std::string> *dimensions = nullptr);
  std::string Redo(MvrScene &scene, SelectionState &selection,
                   std::optional<std::string> *layoutsCollection = nullptr,
                   LayerVisibilityState *layerState = nullptr,
                   std::optional<std::string> *fixtureLabelOverrides = nullptr,
                   symbols::ProjectFixtureSymbolStore *fixtureSymbols = nullptr,
                   layouts::LayoutImageResourceRegistry *layoutImageResources = nullptr,
                   std::optional<std::string> *riggingExtraWeights = nullptr,
                   SceneAccessPreferences *sceneAccess = nullptr,
                   std::optional<std::string> *dimensions = nullptr);
  void ClearHistory();

private:
  static std::string RestoreSnapshot(
      std::vector<Snapshot> &from, std::vector<Snapshot> &to,
      MvrScene &scene, SelectionState &selection,
      std::optional<std::string> *layoutsCollection, LayerVisibilityState *layerState,
      std::optional<std::string> *fixtureLabelOverrides,
      symbols::ProjectFixtureSymbolStore *fixtureSymbols,
      layouts::LayoutImageResourceRegistry *layoutImageResources,
      std::optional<std::string> *riggingExtraWeights, SceneAccessPreferences *sceneAccess,
      std::optional<std::string> *dimensions);
  std::vector<Snapshot> undoStack;
  std::vector<Snapshot> redoStack;
  size_t maxHistory = 20;
};

class LayerVisibilityState {
public:
  std::unordered_set<std::string> GetHiddenLayers() const;
  bool HasHiddenLayers() const { return !hiddenLayers.empty(); }
  void SetHiddenLayers(const std::unordered_set<std::string> &layers);
  bool IsLayerVisible(const std::string &layer) const;

  void SetLayerColor(MvrScene &scene, const std::string &layer,
                     const std::string &color);
  std::optional<std::string> GetLayerColor(const MvrScene &scene,
                                           const std::string &layer) const;
  std::vector<std::string> GetLayerNames(const MvrScene &scene) const;

  const std::string &GetCurrentLayer() const;
  void SetCurrentLayer(const std::string &name);

private:
  std::unordered_set<std::string> hiddenLayers;
  std::string currentLayer = DEFAULT_LAYER_NAME;
};

class ProjectSession {
public:
  struct DirtyState {
    size_t revision = 0;
    size_t savedRevision = 0;
  };
  using SaveConfigFn = std::function<bool(const std::string &path)>;
  using SaveSceneFn = std::function<bool(const std::string &path)>;
  using SaveConfigToBufferFn = std::function<bool(std::vector<uint8_t> &out)>;
  using SaveSceneToBufferFn = std::function<bool(std::vector<uint8_t> &out)>;
  using LoadConfigFn = std::function<bool(const std::string &path)>;
  using LoadSceneFn = std::function<bool(const std::string &path)>;
  struct ProjectConfigPayload {
    std::vector<std::uint8_t> bytes;
    std::string logicalName;
    std::string resourceRoot;
  };
  struct ProjectScenePayload {
    std::vector<std::uint8_t> bytes;
    std::string spillPath;
    std::string logicalName;
    std::string resourceRoot;

    // Reports whether this payload owns bytes instead of a temporary spill file.
    bool IsMemoryBacked() const { return spillPath.empty(); }
  };
  using LoadConfigPayloadFn =
      std::function<bool(const ProjectConfigPayload &payload)>;
  using LoadScenePayloadFn =
      std::function<bool(const ProjectScenePayload &payload)>;
  using ArchiveResource = ProjectArchiveResource;

  using LoadProgressFn =
      std::function<void(const std::string &stage, int completed, int total)>;
  using CollectArchiveResourcesFn = std::function<std::vector<ArchiveResource>()>;
  using CollectArchiveResourcesFromSceneFn =
      std::function<bool(const std::vector<std::uint8_t> &sceneBytes,
                         std::vector<ArchiveResource> &resources,
                         std::string &errorMessage)>;

  MvrScene &GetScene();
  const MvrScene &GetScene() const;
  symbols::ProjectFixtureSymbolStore &GetFixtureSymbols() { return fixtureSymbols; }
  const symbols::ProjectFixtureSymbolStore &GetFixtureSymbols() const { return fixtureSymbols; }

  bool SaveProject(const std::string &path, const SaveConfigFn &saveConfig,
                   const SaveSceneFn &saveScene) const;
  bool SaveProject(const std::string &path,
                   const SaveConfigToBufferFn &saveConfigToBuffer,
                   const SaveSceneToBufferFn &saveSceneToBuffer) const;
  bool SaveProject(const std::string &path,
                   const SaveConfigToBufferFn &saveConfigToBuffer,
                   const SaveSceneToBufferFn &saveSceneToBuffer,
                   const CollectArchiveResourcesFn &collectResources) const;
  bool SaveProject(
      const std::string &path,
      const SaveConfigToBufferFn &saveConfigToBuffer,
      const SaveSceneToBufferFn &saveSceneToBuffer,
      const CollectArchiveResourcesFromSceneFn &collectResources,
      bool recovery = false) const;
  const ProjectSaveFailure &GetLastSaveFailure() const { return lastSaveFailure; }
  bool LoadProject(const std::string &path, const LoadConfigFn &loadConfig,
                   const LoadSceneFn &loadScene,
                   const LoadProgressFn &progress = {});
  bool LoadProject(const std::string &path,
                   const LoadConfigPayloadFn &loadConfig,
                   const LoadScenePayloadFn &loadScene,
                   const LoadProgressFn &progress = {},
                   size_t sceneMemoryLimitBytes = 128 * 1024 * 1024,
                   perastage::archive::Limits archiveLimits = perastage::archive::ProjectLimits);
  const std::vector<ArchiveResource> &GetLoadedArchiveResources() const;
  const project_cache::ValidationContext &GetLoadedCacheValidationContext()
      const;
  void SetStartupMetrics(std::shared_ptr<startup::Metrics> metrics);

  bool IsDirty() const;
  DirtyState CaptureDirtyState() const;
  void RestoreDirtyState(const DirtyState &state);
  void Touch();
  void TouchPresentation();
  size_t GetRenderRevision() const { return renderRevision; }
  void InvalidateRenderState() { ++renderRevision; }
  void MarkSaved();
  void ResetDirty();
  ~ProjectSession();

private:
  void ClearExtractedResourceDirectory();
  bool CreateExtractedResourceDirectory();

  mutable ProjectSaveFailure lastSaveFailure;
  MvrScene scene;
  symbols::ProjectFixtureSymbolStore fixtureSymbols;
  std::string extractedResourceDirectory;
  std::vector<ArchiveResource> loadedArchiveResources;
  project_cache::ValidationContext loadedCacheValidationContext;
  std::shared_ptr<startup::Metrics> startupMetrics;
  size_t revision = 0;
  size_t savedRevision = 0;
  size_t renderRevision = 0;
};
