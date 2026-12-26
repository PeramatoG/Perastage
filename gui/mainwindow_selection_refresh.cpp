#include "mainwindow.h"

#include "configmanager.h"
#include "fixturetablepanel.h"
#include "guiconfigservices.h"
#include "supporttablepanel.h"
#include "layoutviewerpanel.h"
#include "scene_grouping.h"
#include "sceneobjecttablepanel.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include <string>
#include <vector>

// Refreshes scene panels for tools that manage their own selection state.
void MainWindow::RefreshAfterToolSceneUpdate() { RefreshAfterSceneChange(); }

// Refreshes scene panels while preserving the authoritative command selection.
void MainWindow::RefreshAfterToolSceneUpdate(
    const scene_grouping::ObjectSelection &selection) {
  RefreshAfterSceneChange();
  RefreshAfterToolSelectionUpdate(selection);
}

// The mutation host already notified listeners. Reload using the existing
// selection without writing automatic colors or publishing another change.
void MainWindow::RefreshAfterPublishedFixtureEdit() {
  RefreshAfterSceneChange(true, false, false);
}

// Refreshes panels after a command has already sent the scene notification.
void MainWindow::RefreshAfterPublishedSceneUpdate(bool refreshViewport) {
  ConfigManager &config = guiConfigServices->LegacyConfigManager();
  config.GetOrderedSelection(); // Prune nodes removed by the command.
  const scene_grouping::ObjectSelection selection{
      config.GetSelectedFixtures(), config.GetSelectedTrusses(), config.GetSelectedSupports(),
      config.GetSelectedSceneObjects(), config.GetSelectedGroupObjects()};
  RefreshAfterSceneChange(refreshViewport, false);
  RefreshAfterToolSelectionUpdate(selection);
}

// Publishes selection to tables and viewers without refreshing scene content.
void MainWindow::RefreshAfterToolSelectionUpdate(
    const scene_grouping::ObjectSelection &selection) {
  ConfigManager &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  config.SetSceneSelection(selection);

  if (fixturePanel)
    fixturePanel->SelectByUuid(selection.fixtures, false);
  if (trussPanel)
    trussPanel->SelectByUuid(selection.trusses, false);
  if (supportPanel)
    supportPanel->SelectByUuid(selection.supports, false);
  if (sceneObjPanel)
    sceneObjPanel->SelectByUuid(selection.sceneObjects, false);

  std::vector<std::string> mergedSelection;
  const auto appendSelection = [&](const std::vector<std::string> &source) {
    mergedSelection.insert(mergedSelection.end(), source.begin(), source.end());
  };
  appendSelection(selection.fixtures);
  appendSelection(selection.trusses);
  appendSelection(selection.supports);
  appendSelection(selection.sceneObjects);
  appendSelection(selection.groupObjects);
  if (viewportPanel)
    viewportPanel->SetSelectedFixtures(mergedSelection);
  if (viewport2DPanel)
    viewport2DPanel->SetSelectedUuids(mergedSelection);
  if (layoutViewerPanel)
    layoutViewerPanel->RefreshAfterSelectionOnlyUpdate();
}
