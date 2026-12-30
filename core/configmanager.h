/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <array>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <vector>
#include <functional>
#include <utility>
#include "configservices.h"
#include "organization/scene_access.h"

// Singleton to manage configuration and MVR scene data globally
class ConfigManager
{
public:
    using DirtyState = ProjectSession::DirtyState;
    using LoadProjectProgressCallback =
        std::function<void(const std::string& stage, int completed, int total)>;
    using ProjectArchiveResourceProvider =
        std::function<std::vector<ProjectSession::ArchiveResource>(
            const project_cache::ValidationContext &)>;
    // Access singleton instance
    static ConfigManager& Get();

    // TransformPreview updates live coordinates without requesting scene reconciliation.
    enum class Change { Scene, Selection, Preferences, TransformPreview, LayoutDocument, SceneAccess, Dimensions };
    using ChangeListener = std::function<void(Change)>;
    std::size_t SubscribeChanges(ChangeListener listener) {
        const auto id = ++nextListenerId;
        changeListeners.emplace(id, std::move(listener));
        return id;
    }
    void UnsubscribeChanges(std::size_t id) { changeListeners.erase(id); }
    void NotifyChange(Change change) {
        if (change == Change::Selection) ++selectionRevision;
        const auto listeners = changeListeners;
        for (const auto &[id, listener] : listeners)
            if (changeListeners.contains(id)) listener(change);
    }
    std::size_t GetSelectionRevision() const { return selectionRevision; }

    // Generic key-value storage for config (persistent or session)
    void SetValue(const std::string& key, const std::string& value);
    std::optional<std::string> GetValue(const std::string& key) const;
    bool HasKey(const std::string& key) const;
    void RemoveKey(const std::string& key);
    void ClearValues();

    // Returns true only for a normal PSTG. A recovery artifact is reported
    // separately so callers can retain the dirty session.
    bool SaveProject(const std::string& path);
    const std::string& GetLastProjectSaveError() const;
    const ProjectSaveOutcome &GetLastProjectSaveOutcome() const { return lastProjectSaveOutcome; }
    bool IsOpenedRecoveryProject() const { return openedRecoveryProject; }
    const ProjectSaveFailure &GetLastProjectSaveFailure() const { return lastProjectSaveFailure; }
    bool LoadProject(const std::string& path,
                     LoadProjectProgressCallback progressCallback = {});
    const std::vector<ProjectSession::ArchiveResource> &
    GetLoadedProjectArchiveResources() const;
    const project_cache::ValidationContext &
    GetLoadedProjectCacheValidationContext() const;
    void SetStartupMetrics(std::shared_ptr<startup::Metrics> metrics);
    void SetProjectArchiveResourceProvider(ProjectArchiveResourceProvider provider);
    // Save/load configuration file (e.g., JSON, INI, TXT…)
    bool LoadFromFile(const std::string& path);
    bool LoadFromBuffer(const std::vector<std::uint8_t>& bytes);
    bool SaveToFile(const std::string& path) const;
    // Default user configuration path helpers
    static std::string GetUserConfigFile();
    bool LoadUserConfig();
    bool SaveUserConfig() const;

    // Access to current MVR scene (modifiable)
    MvrScene& GetScene();
    const MvrScene& GetScene() const;
    std::size_t GetSceneEpoch() const { return sceneEpoch; }
    size_t GetRenderRevision() const { return projectSession.GetRenderRevision(); }
    std::size_t GetSceneAccessRevision() const { return accessRevision; }
    void OwnScenePreview(const void *owner, std::function<void()> cancel,
                         std::vector<scene_grouping::SceneTransformTarget> provisional = {}) {
        CancelScenePreview();
        previewOwner = owner;
        cancelScenePreview = std::move(cancel);
        if (!provisional.empty()) accessIndex.reset();
        provisionalSceneNodes = std::move(provisional);
    }
    void ReleaseScenePreview(const void *owner) {
        if (previewOwner == owner) {
            previewOwner = nullptr;
            cancelScenePreview = {};
            if (!provisionalSceneNodes.empty()) accessIndex.reset();
            provisionalSceneNodes.clear();
        }
    }
    bool HasScenePreview() const { return previewOwner != nullptr; }
    void CancelScenePreview() {
        auto cancel = std::move(cancelScenePreview);
        ReleaseScenePreview(previewOwner);
        if (cancel) cancel();
    }
    void InvalidateScenePreviewRenderData() { projectSession.InvalidateRenderState(); }
    SelectionState CaptureSceneSelection() const { return selectionState; }
    void RestoreSceneSelection(SelectionState state) {
        state.Prune(GetScene());
        selectionState = std::move(state);
        ++selectionRevision;
        NotifyChange(Change::Selection);
    }
    bool CanTransformSceneTargets(
        std::span<const scene_grouping::SceneTransformTarget> targets, bool viewportGesture) const;
    bool HasSceneAccessFilters() const;
    perastage::scene_access::Flags GetSceneAccessFlags() const;
    const perastage::scene_access::Index &GetSceneAccessIndex() const;
    perastage::scene_access::VisibilitySnapshot GetSceneVisibility() const;
    perastage::scene_access::ChangeResult SetSceneAccess(
        const perastage::scene_access::ScopeSelection &selection,
        perastage::scene_access::Action action);
    symbols::ProjectFixtureSymbolStore &GetProjectFixtureSymbols();
    const symbols::ProjectFixtureSymbolStore &GetProjectFixtureSymbols() const;

    // Current selections for different object types
    const std::vector<std::string>& GetSelectedFixtures() const;
    void SetSelectedFixtures(const std::vector<std::string>& uuids);
    const std::vector<std::string>& GetSelectedTrusses() const;
    void SetSelectedTrusses(const std::vector<std::string>& uuids);
    const std::vector<std::string>& GetSelectedSupports() const;
    void SetSelectedSupports(const std::vector<std::string>& uuids);
    const std::vector<std::string>& GetSelectedSceneObjects() const;
    const std::vector<std::string>& GetSelectedGroupObjects() const;
    void SetSelectedGroupObjects(const std::vector<std::string>& uuids);
    // An optional gesture interleaves additions across typed lists.
    void SetSceneSelection(const scene_grouping::ObjectSelection &selection,
        const std::vector<scene_grouping::SceneTransformTarget> &additions = {});
    // Semantic commands may explicitly replace the order of an existing list.
    void SetCommandSelection(const scene_grouping::ObjectSelection &selection);
    void PushSelectionUndo(const std::string &description) {
        CancelScenePreview();
        historyManager.PushSelectionUndo(selectionState, description);
    }
    const std::vector<scene_grouping::SceneTransformTarget>& GetOrderedSelection() {
        selectionState.Prune(GetScene());
        return selectionState.GetOrderedSelection();
    }
    void SetSelectedSceneObjects(const std::vector<std::string>& uuids);

    void RegisterVariable(const std::string& name, const std::string& type,
                          float defVal, float minVal, float maxVal,
                          std::vector<std::string> legacyNames = {});
    float GetFloat(const std::string& name) const;
    void SetFloat(const std::string& name, float v);
    void ApplyDefaults();

    // Column printing preferences
    std::vector<std::string> GetFixturePrintColumns() const;
    void SetFixturePrintColumns(const std::vector<std::string>& cols);
    std::vector<std::string> GetTrussPrintColumns() const;
    void SetTrussPrintColumns(const std::vector<std::string>& cols);
    std::vector<std::string> GetSupportPrintColumns() const;
    void SetSupportPrintColumns(const std::vector<std::string>& cols);
    std::vector<std::string> GetSceneObjectPrintColumns() const;
    void SetSceneObjectPrintColumns(const std::vector<std::string>& cols);

    // Layer visibility management
    std::unordered_set<std::string> GetHiddenLayers() const;
    void SetHiddenLayers(const std::unordered_set<std::string>& layers);
    bool IsLayerVisible(const std::string& layer) const;
    std::unordered_set<std::string> GetHiddenFixtureTypes() const;
    void SetHiddenFixtureTypes(const std::unordered_set<std::string>& types);
    bool IsFixtureTypeVisible(const std::string& fixtureType) const;

    // Layer color management
    void SetLayerColor(const std::string& layer, const std::string& color);
    std::optional<std::string> GetLayerColor(const std::string& layer) const;

    // Retrieve unique presentation labels for existing layers
    std::vector<std::string> GetLayerNames() const;

    // Currently selected Layer UUID (legacy names accepted by the setter)
    const std::string& GetCurrentLayer() const;
    void SetCurrentLayer(const std::string& name);

    // Clear everything (scene + config)
    void Reset();

    // --- Undo/Redo support ---
    void PushUndoState(const std::string& description = "");
    void PushUndoSnapshot(
        const MvrScene &scene, const SelectionState &selection,
        const std::optional<std::string> &fixtureLabelOverrides,
        const std::string &description);
    // Publishes a prepared Layout candidate only after all allocations succeed.
    void CommitLayoutMutation(
        const std::string &metadata,
        const layouts::LayoutImageResourceRegistry &departingResources,
        const std::string &description, bool recordHistory, bool presentationOnly = false);

    bool CommitFixtureLabelMutation(const std::optional<std::string> &metadata,
                                    const std::string &description);
    std::vector<std::string> GetSelectedDimensions() const;
    void SetSelectedDimensions(std::vector<std::string> ids, bool additiveAcrossTables = false);
    bool CommitDimensionMutation(const std::optional<std::string> &expected,
                                 const std::optional<std::string> &replacement,
                                 const std::string &description);
    bool CanUndo() const;
    bool CanRedo() const;
    std::string Undo();
    std::string Redo();
    void ClearHistory();

    // Track unsaved changes
    bool IsDirty() const;
    DirtyState CaptureDirtyState() const;
    void RestoreDirtyState(const DirtyState& state);
    void MarkDirty();
    void MarkFixtureSymbolsDirty() { projectSession.TouchPresentation(); }
    void MarkSaved();

private:
    class RevisionGuard {
    public:
        explicit RevisionGuard(ConfigManager &cfg);
        ~RevisionGuard();

    private:
        ConfigManager &cfg;
        bool previous;
    };

    ConfigManager();
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    UserPreferencesStore preferencesStore;
    ProjectArchiveResourceProvider projectArchiveResourceProvider;
    ProjectSession projectSession;
    std::vector<scene_grouping::SceneTransformTarget> provisionalSceneNodes;
    const void *previewOwner = nullptr;
    std::function<void()> cancelScenePreview;
    SelectionState selectionState;
    std::vector<std::string> dimensionSelection;
    std::size_t dimensionSelectionEpoch = 0;
    HistoryManager historyManager;
    LayerVisibilityState layerVisibilityState;
    bool WriteProject(const std::string &path, const std::string *recoveryIntendedPath);
    ProjectSaveOutcome lastProjectSaveOutcome;
    bool openedRecoveryProject = false;
    ProjectSaveFailure lastProjectSaveFailure;
    std::string lastProjectSaveError;

    bool suppressRevision = false;
    SceneAccessPreferences CaptureSceneAccessPreferences() const;
    void RestoreSceneAccessPreferences(const SceneAccessPreferences &state);
    void PushUndoHistory(const std::string &description, const SceneAccessPreferences &access);
    void PublishSceneAccess(const std::optional<std::string> &metadata,
                            const std::unordered_set<std::string> &layers,
                            const std::unordered_set<std::string> &fixtureTypes,
                            bool changeFixtureTypes);
    std::size_t accessRevision = 0;
    mutable std::array<std::size_t, 3> accessIndexVersion{};
    mutable perastage::scene_access::VisibilitySnapshot sceneVisibility;
    mutable std::unique_ptr<perastage::scene_access::Index> accessIndex;
    std::size_t sceneEpoch = 0;
    std::size_t nextListenerId = 0;
    std::size_t selectionRevision = 0;
    std::unordered_map<std::size_t, ChangeListener> changeListeners;
};
