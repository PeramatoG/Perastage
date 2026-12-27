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

#include "edit_ids.h"
#include "viewer2dstate.h"
#include "../viewer2d/viewer2d_measure_tool.h"
#include "shortcut_registry.h"
#include "scene_clipboard.h"
#include <wx/aui/aui.h>
#include <wx/frame.h>

#include <memory>
#include <optional>
#include <chrono>
#include <array>
#include <functional>
#include <unordered_set>
#include <vector>

namespace TablePrinter { struct TableSource; }

wxDECLARE_EVENT(EVT_PROJECT_LOADED, wxCommandEvent);

// Forward declarations for GUI components
class wxNotebook;
class wxIdleEvent;
class wxBusyInfo;
namespace gui { class WindowTasks; }
class wxWindowDisabler;
class FixtureTablePanel;
class TrussTablePanel;
class SupportTablePanel;
class SceneObjectTablePanel;
class Viewer3DPanel;
class Viewer2DPanel;
class Viewer2DRenderPanel;
class Viewer2DOffscreenRenderer;
namespace startup { struct Metrics; }
class ConsolePanel;
class PositionToolPanel;
class DmxPatchPanel;
class ViewportPatchWorkspace;
class LayerPanel;
class SceneNavigatorPanel;
class LayoutPanel;
class LayoutViewerPanel;
namespace gui::properties { class Panel; }
class SummaryPanel;
class RiggingPanel;
namespace gui::inspection { class InspectorWorkspacePanel; }
struct LayoutViewPreset;
enum class SceneObjectKind;

class MainWindowIoController;
struct FixtureInsertionContext;
enum class FixtureInsertionResult;
class IGuiConfigServices;
class MainWindowLayoutController;
class MainWindowPrintController;
class MainWindowViewController;
namespace gui {
class FixtureSymbolPreparationService;
class SceneFileDrop;
}
enum class Viewer2DView;
namespace scene_grouping {
struct ObjectSelection;
struct SceneTransformTarget;
} // namespace scene_grouping

// Main application window for GUI components
class MainWindow : public wxFrame {
public:
  explicit MainWindow(
      const wxString &title, IGuiConfigServices *services = nullptr,
      std::shared_ptr<startup::Metrics> startupMetrics = nullptr);
  ~MainWindow();

  bool LoadProjectFromPath(const std::string &path,
                           bool showBlockingLoadUi = true); // Load given project
  void LoadStartupProjectFromPath(const std::string &path);
  void EnqueueExternalOpenPath(const std::string &path);
  void CancelStartupProjectLoadForExternalOpenPath(const std::string &path);
  bool OpenProjectAtRuntime(const std::string &path);
  bool OpenPathFromCommandLine(const std::string &path);
  bool ImportMvrWithUserChoice(const std::string &path);
  void ResetProject(bool applyLayoutDefaultsForNewProject = false); // Clear current project
  bool IsStartupProjectLoadPending() const { return startupProjectLoadPending; }
  bool IsStartupInitializationPending() const { return startupSplashInitializationPending; }
  bool IsMvrImportPipelineActive() const { return mvrImportPipelineActive; }
  bool IsScenePlacementActive() const;
  bool ShouldDeferAutomaticSceneWork() const;
  bool CanProcessExternalOpenPath() const;
  wxString GetCurrentProjectDisplayName() const;

  static MainWindow *Instance();
  static void SetInstance(MainWindow *inst);

  void EnableShortcuts(bool enable);
  void FocusConsoleForQuickCommand(const wxString &prefill);
  void FocusPositionTool();
  void DuplicateSceneSelection(bool in3D);
  bool ApplyShortcutDecision(const gui::ShortcutExecutionDecision &decision);
  bool CanSelectDimensions() const;
  bool CrossTableActionsEnabled() const;
  void ShowDimensionsTable();
  void SyncViewportToolToggleState(bool measureEnabled, Viewer2DMeasureMode mode = Viewer2DMeasureMode::CenterToCenter);
  void SyncAxisConstraintToolToggleState();
  void SyncLeftDragMoveToolToggleState();
  void SyncLocalAxesToolToggleState();
  void SyncCrossTableActionsToolToggleState();
  void ApplyViewportMovementToolState();
  void Ensure2DViewportAvailable();
  Viewer2DPanel *GetLayoutCapturePanel() const;
  Viewer2DOffscreenRenderer *GetOffscreenRenderer();
  bool IsLayout2DViewEditing() const;
  void PersistLayout2DViewState();
  void RefreshAfterFixtureSymbolUpdate();
  void RefreshAutomaticSymbolViewer();
  void RefreshAutomaticLayoutSymbols(const std::unordered_set<std::string> &fixtureIds);
  void RefreshAfterFixtureLabelUpdate();
  void NotifyFixtureSymbolProjectReplaced(bool scheduleScan = true);
  void PromoteManualFixtureSymbolPreparation(const std::string &fixtureUuid);
  void CompleteManualFixtureSymbolPreparation(const std::string &fixtureUuid,
                                               bool applied);
  void FindFixtureProfiles(std::vector<std::string> selection);
  void RefreshAfterToolSceneUpdate();
  void RefreshAfterPublishedSceneUpdate(bool refreshViewport, bool persistAutoColors = true);
  void AddStandardSceneObject(SceneObjectKind kind);
  bool DeleteStandardSceneSelection(const std::vector<scene_grouping::SceneTransformTarget> &targets);
  void ShowSceneObjectProperties();
  void ShowHangPositions();
  void RefreshAfterToolSceneUpdate(
      const scene_grouping::ObjectSelection &selection);
  void RefreshAfterToolSelectionUpdate(
      const scene_grouping::ObjectSelection &selection);
  void NotifySceneVisualContentChanged();
  void UpdateHighlightedWorldPositionInStatusBar(
      const std::optional<std::array<float, 3>> &positionMeters);
  void ClearHighlightedWorldPositionInStatusBar();

private:
  void SetupLayout();   // Set up main window layout
  wxMenu *recentFilesMenu = nullptr;
  std::vector<std::string> recentFiles;
  void RecordRecentFile(const std::string &path);
  void RefreshRecentFiles();
  void SaveRecentFiles();
  void CreateMenuBar(); // Create menus
  void CreateAlignmentToolBar();
  void CreateToolBars(); // Create toolbars
  void UpdateToolBarAvailability();
  void UpdateCursorWorldPositionInStatusBar(
      const std::optional<std::array<float, 3>> &positionMeters);
  void ClearCursorWorldPositionInStatusBar();
  void UpdateTitle();   // Refresh window title
  void Ensure3DViewport(bool commitAui = true);
  void Ensure2DViewport(bool commitAui = true);
  void OnProjectLoaded(wxCommandEvent &event);
  void OnUiUnitsChanged(wxCommandEvent &event);
  void OnPreferencesApplied(wxCommandEvent &event);

  std::string currentProjectPath;
  wxString currentProjectDisplayName;
  IGuiConfigServices *guiConfigServices = nullptr;
  wxNotebook *notebook = nullptr;
  FixtureTablePanel *fixturePanel = nullptr;
  TrussTablePanel *trussPanel = nullptr;
  SupportTablePanel *supportPanel = nullptr;
  SceneObjectTablePanel *sceneObjPanel = nullptr;
  wxAuiManager *auiManager = nullptr;
  Viewer3DPanel *viewportPanel = nullptr;
  Viewer2DPanel *viewport2DPanel = nullptr;
  std::shared_ptr<startup::Metrics> startupMetrics_;
  Viewer2DRenderPanel *viewport2DRenderPanel = nullptr;
  std::unique_ptr<Viewer2DOffscreenRenderer> offscreenViewer2DRenderer;
  ConsolePanel *consolePanel = nullptr;
  DmxPatchPanel *dmxPatchPanel = nullptr;
  ViewportPatchWorkspace *viewport2DWorkspace = nullptr;
  ViewportPatchWorkspace *viewport3DWorkspace = nullptr;
  void OnInteractivePatch(wxCommandEvent &event);
  void OnToggleDmxPatch(wxCommandEvent &event);
  void ToggleDmxPatch();
  void SyncDmxPatchWorkspace();
  void SaveDmxPatchPreference(const std::string &key, const std::string &value);
  ViewportPatchWorkspace *CreateDmxViewportWorkspace();
  PositionToolPanel *positionToolPanel = nullptr;
  void CreatePositionTool();
  void InitializePositionToolSidebar(bool sceneWorkspace);
  void OnTogglePositionTool(wxCommandEvent &event);
  LayerPanel *layerPanel = nullptr;
  SceneNavigatorPanel *sceneNavigatorPanel = nullptr;
  LayoutPanel *layoutPanel = nullptr;
  LayoutViewerPanel *layoutViewerPanel = nullptr;
  void CreateObjectProperties();
  void RefreshObjectProperties();
  void SetObjectPropertiesWorkspace(bool sceneWorkspace);
  void SaveObjectPropertiesPane();
  void SaveObjectPropertiesVisibility(bool visible);
  void OnToggleObjectProperties(wxCommandEvent &);
  void CreateLayoutProperties();
  void RefreshLayoutProperties();
  void OnToggleLayoutProperties(wxCommandEvent &);
  void SaveLayoutPropertiesVisibility(bool shown);
  void RestoreLayoutPropertiesVisibility(bool layoutMode);
  void SaveLayoutWorkspacePerspective();
  std::optional<std::string> ReadLayoutWorkspacePerspective() const;
  SummaryPanel *summaryPanel = nullptr;
  RiggingPanel *riggingPanel = nullptr;
  gui::inspection::InspectorWorkspacePanel *inspectorWorkspacePanel = nullptr;
  wxAuiToolBar *fileToolBar = nullptr;
  wxAuiToolBar *editToolBar = nullptr;
  wxAuiToolBar *layoutToolBar = nullptr;
  wxAuiToolBar *layoutViewsToolBar = nullptr;
  wxAuiToolBar *toolsToolBar = nullptr;

  wxAcceleratorTable m_accel;
  bool shortcutHandlingEnabled = true;
  std::unique_ptr<MainWindowIoController> ioController;
  std::unique_ptr<MainWindowLayoutController> layoutController;
  std::unique_ptr<MainWindowPrintController> printController;
  std::unique_ptr<MainWindowViewController> viewController;
  std::unique_ptr<gui::FixtureSymbolPreparationService>
      fixtureSymbolPreparationService;
  std::shared_ptr<int> cursorStatusCallbackLifetimeToken =
      std::make_shared<int>(0);

  void OnNew(wxCommandEvent &event);    // Start new project
  void OnLoad(wxCommandEvent &event);   // Load project
  void OnSave(wxCommandEvent &event);   // Save project
  void OnSaveAs(wxCommandEvent &event); // Save project as
  void
  OnImportRider(wxCommandEvent &event);    // Import fixtures/trusses from rider
  void OnImportRiderText(wxCommandEvent &event); // Import rider from text editor
  void OnDistributeHoistWeights(wxCommandEvent &event); // Recalculate hoist weights by position
  void OnDistributeFixturesOnTruss(wxCommandEvent &event);
  void OnDistributeFixturesBetweenPoints(wxCommandEvent &event);
  void OnDistributeFixtures(wxCommandEvent &event);
  void ReportFixtureDistributionMessage(const std::string &message);
  void RestoreFixtureDistributionSelection(
      const std::vector<std::string> &selection);
  void OnImportMVR(wxCommandEvent &event); // Handle the Import MVR action
  void OnExportMVR(wxCommandEvent &event); // Handle the Export MVR action
  void OnMvrXchange(wxCommandEvent &event); // Open the MVR-xchange publisher dialog
  void OnExportTruss(wxCommandEvent &event);       // Export truss metadata
  void OnExportFixture(wxCommandEvent &event);     // Export fixture GDTF
  void OnExportSceneObject(wxCommandEvent &event); // Export scene object model
  void OnAutoPatch(wxCommandEvent &event);         // Auto patch fixtures
  void OnAutoColor(wxCommandEvent &event);         // Auto assign colors
  void OnConvertToSupport(wxCommandEvent &event);    // Convert fixtures to supports
  void OnConvertSceneObjectsToTruss(wxCommandEvent &event); // Convert scene objects to trusses
  void OnGenerateFixtureSymbols(wxCommandEvent &event); // Generate fixture symbols
  void OnAssignSelectedFixtureCategory(wxCommandEvent &event); // Debug category assignment
  void OnPrintViewer2D(wxCommandEvent &event); // Print 2D view to PDF
  void OnPrintLayout(wxCommandEvent &event);   // Print layout to PDF
  std::vector<TablePrinter::TableSource> OutputTables();
  void OnPrintTable(wxCommandEvent &event);        // Print selected table
  void OnPrintMenu(wxCommandEvent &event);         // Show print options popup
  void OnExportCSV(wxCommandEvent &event);         // Export table to CSV
  void
  OnDownloadGdtf(wxCommandEvent &event);   // Download fixture from GDTF Share
  void OnEditDictionaries(wxCommandEvent &event); // Edit fixture/truss dictionaries
  void OnOpenUserLibraryFolder(wxCommandEvent &event); // Open writable library folder
  void OnClose(wxCommandEvent &event);     // Handle the Close action
  void OnCloseWindow(wxCloseEvent &event); // Handle window close
  void OnToggleConsole(wxCommandEvent &event);        // Toggle console panel
  void OnToggleFixtures(wxCommandEvent &event);       // Toggle fixture panel
  void OnToggleViewport(wxCommandEvent &event);       // Toggle 3D viewport
  void OnToggleViewport2D(wxCommandEvent &event);     // Toggle 2D viewport
  void OnToggleRender2D(wxCommandEvent &event);       // Toggle 2D render panel
  void OnToggleLayers(wxCommandEvent &event);         // Toggle layer panel
  void OnToggleLayouts(wxCommandEvent &event);        // Toggle layout panel
  void OnToggleSummary(wxCommandEvent &event);        // Toggle summary panel
  void OnToggleRigging(wxCommandEvent &event);        // Toggle rigging panel
  void OnShowHelp(wxCommandEvent &event);             // Show help dialog
  void OnOpenOnlineDocumentation(wxCommandEvent &event); // Open online docs website
  void OnOpenLogsFolder(wxCommandEvent &event);       // Open diagnostics folder
  void OnExportDiagnosticReport(wxCommandEvent &event); // Export diagnostics report
  void OnShowAbout(wxCommandEvent &event);            // Show about dialog
  void BeginUpdateCheck(bool manual);
  void BeginDirectUpdateCheck(bool manual);
  void StopBackgroundTasks();
  void OnCheckForUpdates(wxCommandEvent &event);      // Check online for new releases
  void OnSelectFixtures(wxCommandEvent &event);       // Switch to fixtures tab
  void OnSelectTrusses(wxCommandEvent &event);        // Switch to trusses tab
  void OnSelectSupports(wxCommandEvent &event);       // Switch to supports tab
  void OnSelectObjects(wxCommandEvent &event);        // Switch to objects tab
  void OnNotebookPageChanged(wxBookCtrlEvent &event); // Update summary panel
  bool StartPlacementInput(wxKeyEvent &event, wxWindow *focus);
  void OnGlobalCharHook(wxKeyEvent &event);
  void RefreshSummary();                              // Refresh summary counts
  void RefreshAfterSceneChange(bool refreshViewport = true, bool notify = true,
                               bool persistAutoColors = true);
  void RefreshAfterUnitSystemChange();
  void LockViewportInteraction();
  void UnlockViewportInteraction();
  void RefreshRigging();                              // Refresh rigging summary

  void OnPreferences(wxCommandEvent &event);        // Show preferences dialog
  void OnApplyDefaultLayout(wxCommandEvent &event); // Reset to default layout
  void OnApply2DLayout(wxCommandEvent &event);      // Apply 2D layout
  void OnApplyLayoutModeLayout(wxCommandEvent &event); // Apply layout mode
  void OnApplyInspectorLayout(wxCommandEvent &event); // Apply Inspector layout
  void OnViewportTopView(wxCommandEvent &event);
  void OnViewportFrontView(wxCommandEvent &event);
  void OnViewportSideView(wxCommandEvent &event);
  void OnViewportSelectTool(wxCommandEvent &event);
  void OnViewportMeasureTool(wxCommandEvent &event);
  void OnViewportDimensionTool(wxCommandEvent &event);
  void OnShowDimensions3D(wxCommandEvent &event);
  void OnUpdateShowDimensions3D(wxUpdateUIEvent &event);
  class wxPanel *dimensionsTable = nullptr;
  void OnViewportGapMeasureTool(wxCommandEvent &event);
  void OnViewportMagnet(wxCommandEvent &event);
  void OnViewportCrossTableActions(wxCommandEvent &event);
  void OnViewportLeftDragMove(wxCommandEvent &event);
  void OnViewportLocalAxes(wxCommandEvent &event);
  void OnViewportAxisConstraint(wxCommandEvent &event);

  void OnUndo(wxCommandEvent &event);           // Undo action placeholder
  void OnRedo(wxCommandEvent &event);           // Redo action placeholder
  void OnCut(wxCommandEvent &event);
  void OnCopy(wxCommandEvent &event);
  void OnPaste(wxCommandEvent &event);
  bool CopySceneSelection();
  bool CopyNativeDimensions();
  bool PasteNativeDimensions();
  std::optional<std::string> dimensionClipboard;
  void PasteSceneClipboard(std::optional<bool> target3D = std::nullopt);
  void InvalidateSceneClipboard();
  void CancelActiveSceneClipboardPlacement();
  void OnAddFixture(wxCommandEvent &event);     // Add fixture from GDTF
  FixtureInsertionResult AddFixtureFromGdtfPath(
      const std::string &gdtfPath, const std::string &suggestedName = "",
      const FixtureInsertionContext *context = nullptr,
      const std::string &packageName = {}, const std::string &revisionId = {});
  void OnAddTruss(wxCommandEvent &event);       // Add truss from library
  bool InsertSceneObject(std::string path, const std::string &name,
                         const std::string &templateUuid, const FixtureInsertionContext *context);
  void OpenRiderEditor(const wxString &text = {}, const wxString &source = {});
  void OnAddSceneObject(wxCommandEvent &event); // Add generic scene object
  void OnAddPrimitiveSphere(wxCommandEvent &event); // Add primitive sphere
  void OnAddPrimitiveCube(wxCommandEvent &event); // Add primitive cube
  void OnAddPrimitiveCylinder(wxCommandEvent &event); // Add primitive cylinder
  void OnDelete(wxCommandEvent &event);         // Delete selected items
  void OnGroupSelection(wxCommandEvent &event);  // Group selected scene items
  void OnUngroupSelection(wxCommandEvent &event); // Ungroup selected scene items
  void OnReplaceSelectedFixtures(wxCommandEvent &event); // Replace selected fixtures
  void OnReplaceSelectedTrusses(wxCommandEvent &event); // Replace selected trusses
  void OnLayoutAdd2DView(wxCommandEvent &event); // Layout 2D view creation
  void OnLayoutAddLegend(wxCommandEvent &event); // Layout legend creation
  void OnLayoutAddEventTable(wxCommandEvent &event); // Layout event table
  void OnLayoutAddScale(wxCommandEvent &event);
  void OnLayoutAddText(wxCommandEvent &event); // Layout text creation
  void OnLayoutAddImage(wxCommandEvent &event); // Layout image creation
  void OnLayout2DViewOk(wxCommandEvent &event); // Confirm layout 2D view edit
  void OnLayout2DViewCancel(wxCommandEvent &event); // Cancel layout 2D edit
  void OnLayoutViewEdit(wxCommandEvent &event);
  void OnLayoutRenderStatus(wxCommandEvent &event);
  void OnLayoutRenderReady(wxCommandEvent &event);

  void OnPaneClose(wxAuiManagerEvent &event); // Keep View menu in sync

  void SaveCameraSettings();
  void SaveUserConfigWithViewport2DState();
  void ApplySavedLayout();
  void ActivateInspectorIfVisible();
  void ApplyLayoutPreset(const LayoutViewPreset &preset,
                         const std::optional<std::string> &perspective,
                         bool layoutMode, bool persistPerspective,
                         bool commitAui = true);
  void ApplyCanonicalPaneDocking();
  void EnforceMainToolbarVisibility();
  void ApplyLayoutModePerspective(bool resetDocking = false);
  void BeginLayout2DViewEdit();
  void UpdateViewMenuChecks();
  void OnLayoutSelected(wxCommandEvent &event);
  void ActivateLayoutView(const std::string &layoutName);
  void ShowLayoutLoadingIndicator(const wxString &message);
  void ClearLayoutLoadingIndicator();
  void ApplyViewportShortcut(Viewer2DView view);
  bool ApplyFitShortcut();
  bool HasActiveLayout2DView() const;
  void SyncSceneData();
  void SyncLayerVisibilityPanels();
  void SetStartupProjectLoadPending(bool pending);
  void ReapplyStartupLayoutAfterProjectLoad();
  bool GuardStartupProjectLoadAction(const wxString &actionLabel);
  bool ConfirmSaveIfDirty(const wxString &actionLabel,
                          const wxString &dialogTitle);
  void CompleteStartupSplashInitialization();
  void PublishInitialMainWindow();
  void OnStartupScenePaint(wxPaintEvent &event);
  void TryFinishStartupPresentation();
  void FinishStartupSplashInitialization();
  bool startupNativeGuiPublished = false;
  bool startupScenePaintCheckQueued = false;
  bool startupSceneSourcesPresented = false;
  void RequestStartupSplashCompletion();
  void QueueDeferredStartupOpenPath(const std::string &path);
  void ProcessDeferredStartupOpenPath();
  void OnStartupSplashCloseIdle(wxIdleEvent &event);
  bool initialMainWindowPublished = false;
  bool layoutModeActive = false;
  std::string activeLayoutName;
  bool layout2DViewEditing = false;
  int layout2DViewEditingId = 0;
  std::unique_ptr<viewer2d::ScopedViewer2DState> layout2DViewStateGuard;
  Viewer2DPanel *layout2DViewEditPanel = nullptr;
  Viewer2DRenderPanel *layout2DViewEditRenderPanel = nullptr;
  std::optional<viewer2d::Viewer2DState> standalone2DState;
  bool startupSplashInitializationPending = true;
  bool startupSplashCloseRequested = false;
  bool startupProjectLoadPending = true;
  bool mvrImportPipelineActive = false;
  bool layoutSceneRefreshPending = false;
  bool startupDeferredOpenInProgress = false;
  std::optional<std::string> deferredStartupOpenPath;
  std::unique_ptr<gui::WindowTasks> windowTasks;
  std::unique_ptr<wxBusyInfo> manualUpdateBusyInfo;
  bool userConfigPersistedOnClose = false;
  int viewportInteractionLockDepth = 0;
  scene_clipboard::Service sceneClipboard;
  std::uint64_t sceneClipboardEpoch = 1;

  friend class MainWindowIoController;
  friend class gui::SceneFileDrop;
  std::weak_ptr<gui::SceneFileDrop> activeFileDrop;
  friend class MainWindowLayoutController;
  friend class MainWindowPrintController;
  friend class MainWindowViewController;

  bool startupFixtureScanDeferredForLayout_ = false;
  gui::properties::Panel *layoutPropertiesPanel = nullptr;
  std::size_t layoutPropertiesSubscription = 0;
  gui::properties::Panel *objectPropertiesPanel_ = nullptr;
  std::size_t objectPropertiesSubscription_ = 0;
  bool objectPropertiesSceneWorkspace_ = false;
  inline static MainWindow *s_instance = nullptr;
  wxDECLARE_EVENT_TABLE();
};
