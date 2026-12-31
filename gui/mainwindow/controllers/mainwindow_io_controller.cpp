#include "mainwindow_io_controller.h"
#include "mvr_import_report.h"
#include "mvr_preferences.h"

#include "mainwindow.h"

#include <wx/arrstr.h>
#include <wx/scopeguard.h>
#include <wx/weakref.h>
#include <chrono>
#include <wx/choicdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/msgdlg.h>

#include <wx/utils.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include "LayoutManager.h"
#include "configmanager.h"
#include "model_detail_policy.h"
#include "diagnostics/DiagnosticLogger.h"
#include "consolepanel.h"
#include "fixture_label_overrides.h"
#include "fixturetablepanel.h"
#include "guiconfigservices.h"
#include "supporttablepanel.h"
#include "layerpanel.h"
#include "layoutpanel.h"
#include "layoutviewerpanel.h"
#include "mvrimporter.h"
#include "mvr_merge_access.h"
#include "projectutils.h"
#include "sceneobjecttablepanel.h"
#include "splashscreen.h"
#include "trusstablepanel.h"
#include "viewer2dpanel.h"
#include "viewer2drenderpanel.h"
#include "viewer3dpanel.h"

namespace {

enum class MvrImportChoice {
  OpenAsNewProject,
  MergeIntoCurrentProject,
  Cancel,
};

// Shows merge UUID collision policy choices.
std::optional<mvr::MvrMergeUuidCollisionBehavior>
ShowMvrMergeUuidCollisionDialog(wxWindow *parent, std::size_t collisionCount) {
  wxArrayString choices;
  choices.Add(_("Create new UUIDs for imported objects"));
  choices.Add(_("Replace existing project objects"));
  choices.Add(_("Skip incoming colliding objects"));
  wxSingleChoiceDialog dialog(
      parent,
      wxString::Format(_("The selected MVR contains %zu UUIDs that already exist "
                       "in the current project. Choose how Perastage should "
                       "handle those incoming objects."),
                       collisionCount),
      _("MVR Merge UUID Collisions"), choices);
  dialog.SetSelection(0);

  if (dialog.ShowModal() != wxID_OK)
    return std::nullopt;
  if (dialog.GetSelection() == 1)
    return mvr::MvrMergeUuidCollisionBehavior::ReplaceExisting;
  if (dialog.GetSelection() == 2)
    return mvr::MvrMergeUuidCollisionBehavior::SkipIncoming;
  return mvr::MvrMergeUuidCollisionBehavior::GenerateStableUuid;
}

// Formats a fixture type identity for the MVR merge conflict dialog.
wxString FormatFixtureTypeIdentityForDialog(
    const mvr::MvrFixtureTypeIdentity &identity) {
  wxString text = wxString::Format(
      "Type: %s\nGDTF: %s\nMode: %s",
      wxString::FromUTF8(identity.typeName).c_str(),
      wxString::FromUTF8(identity.gdtfSpec.empty() ? "(none)"
                                                   : identity.gdtfSpec)
          .c_str(),
      wxString::FromUTF8(identity.gdtfMode.empty() ? "(default)"
                                                   : identity.gdtfMode)
          .c_str());
  if (!identity.gdtfSha256.empty()) {
    text += wxString::Format(
        "\nSHA-256: %s",
        wxString::FromUTF8(identity.gdtfSha256.substr(0, 16) + "...").c_str());
  }
  return text;
}

// Shows fixture type conflict choices before an MVR merge is applied.
std::optional<mvr::MvrMergeFixtureTypeDecision>
ShowMvrFixtureTypeConflictDialog(wxWindow *parent,
                                 const mvr::MvrFixtureTypeConflict &conflict) {
  wxArrayString choices;
  choices.Add(_("Use current project definition for imported fixtures"));
  choices.Add(wxString::Format(
      _("Keep imported definition by renaming it to \"%s\""),
      wxString::FromUTF8(conflict.suggestedIncomingTypeName).c_str()));
  choices.Add(_("Cancel merge"));

  wxString message = wxString::Format(
      "The imported MVR uses fixture type \"%s\" with a different GDTF "
      "definition than the current project. Choose how Perastage should "
      "resolve all incoming fixtures of this type.\n\nCurrent project "
      "definition:\n%s\n\n"
      "Imported definition:\n%s",
      wxString::FromUTF8(conflict.currentIdentity.typeName).c_str(),
      FormatFixtureTypeIdentityForDialog(conflict.currentIdentity).c_str(),
      FormatFixtureTypeIdentityForDialog(conflict.incomingIdentity).c_str());

  wxSingleChoiceDialog dialog(parent, message,
                              _("MVR Merge Fixture Type Conflict"), choices);
  dialog.SetSelection(0);
  if (dialog.ShowModal() != wxID_OK)
    return std::nullopt;
  if (dialog.GetSelection() == 1)
    return mvr::MvrMergeFixtureTypeDecision::RenameIncomingType;
  if (dialog.GetSelection() == 2)
    return mvr::MvrMergeFixtureTypeDecision::CancelMerge;
  return mvr::MvrMergeFixtureTypeDecision::UseCurrentDefinition;
}

// Formats non-blocking duplicate patch warnings for the merge summary.
std::string FormatMvrMergePatchAddressWarningSummary(
    const mvr::MvrMergeAnalysis &analysis) {
  const std::size_t warningCount = analysis.patchAddressWarnings.size();
  if (warningCount == 0)
    return {};

  return std::to_string(warningCount) +
         (warningCount == 1
              ? " duplicate DMX address warning"
              : " duplicate DMX address warnings") +
         "; duplicate patches will be highlighted after reload";
}

// Shows the user-facing MVR import mode selection dialog.
MvrImportChoice ShowMvrImportChoiceDialog(wxWindow *parent) {
  wxArrayString choices;
  choices.Add(_("Open as new project"));
  choices.Add(_("Merge into current project"));
  wxSingleChoiceDialog dialog(
      parent, _("Choose how Perastage should import the selected MVR file."),
      _("Import MVR"), choices);
  dialog.SetSelection(0);

  if (dialog.ShowModal() != wxID_OK)
    return MvrImportChoice::Cancel;
  if (dialog.GetSelection() == 1)
    return MvrImportChoice::MergeIntoCurrentProject;
  return MvrImportChoice::OpenAsNewProject;
}

} // namespace

// Stores the owning MainWindow pointer for IO operations.
MainWindowIoController::MainWindowIoController(MainWindow &owner)
    : ownerRef_(&owner) {}

// Imports an MVR file and synchronizes UI refreshes.
bool MainWindowIoController::ImportMvrFromPath(const std::string &pathUtf8) {
  constexpr const char *kLayoutsConfigKey = "layouts_collection";
  constexpr const char *kViewer3DRenderStyleConfigKey = "viewer3d_render_style";
  diagnostics::DiagnosticLogger::Info(
      "MVR import started: " +
      diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
  MainWindow *owner = ownerRef_;
  if (owner == nullptr || owner->guiConfigServices == nullptr)
    return false;
  // Marks the full MVR import pipeline as active to defer layout rendering
  // until data is stable.
  owner->mvrImportPipelineActive = true;
  wxON_BLOCK_EXIT_SET(owner->mvrImportPipelineActive, false);
  wxWeakRef<wxWindow> focus(wxWindow::FindFocus());
  const auto restoreFocus = [&] {
    if (owner->IsActive() && focus && !focus->IsBeingDeleted() &&
        focus->IsShownOnScreen() && focus->IsEnabled())
      focus->SetFocus();
  };
  wxON_BLOCK_EXIT0(restoreFocus);
  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  const auto mark = [&](const std::string &phase) {
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - start).count();
    diagnostics::DiagnosticLogger::Info("MVR import +" + std::to_string(elapsed) +
                                        " ms " + phase);
  };
  const wxString filePath = wxString::FromUTF8(pathUtf8);
  ConfigManager &cfg = owner->guiConfigServices->LegacyConfigManager();
  const std::optional<std::string> preservedLayoutsConfig =
      cfg.GetValue(kLayoutsConfigKey);
  const std::optional<std::string> preservedViewer3DRenderStyle =
      cfg.GetValue(kViewer3DRenderStyleConfigKey);
  const auto preservedModelDetail = model_detail::CapturePreferences(cfg);
  auto setImportStatus = [owner](const wxString &message) {
    if (owner == nullptr || !owner->GetStatusBar())
      return;
    owner->SetStatusText(message, 0);
    owner->GetStatusBar()->Update();
  };

  setImportStatus("MVR import: preparing...");
  SplashScreen::Hide();

  const bool shouldShowBlockingImportUi = !owner->IsStartupProjectLoadPending();
  std::unique_ptr<wxWindowDisabler> importDisabler;
  if (shouldShowBlockingImportUi)
    importDisabler = std::make_unique<wxWindowDisabler>();

  gui::MvrImportReport report;
  MvrImportResult result;
  const auto progressCallback = [&](const MvrImporter::ProgressState &progress) {
    if (!wxThread::IsMain())
      return;
    const auto &stage = progress.stage;
    if (stage == "Conflict dialog:show") {
      importDisabler.reset();
      mark(stage);
      return;
    }
    if (stage == "Conflict dialog:hide") {
      mark(stage);
      if (shouldShowBlockingImportUi && !importDisabler)
        importDisabler = std::make_unique<wxWindowDisabler>();
      return;
    }
    wxString message = "MVR import: " + wxString::FromUTF8(stage);
    if (progress.HasCount())
      message += wxString::Format(" (%d/%d)", std::clamp(progress.completed, 0,
                                  progress.total), progress.total);
    setImportStatus(message);
  };
  bool imported;
  {
    owner->LockViewportInteraction();
    const auto unlock = [owner] { owner->UnlockViewportInteraction(); };
    wxON_BLOCK_EXIT0(unlock);
    gui::MvrImportReport::Capture capture(report);
    imported = MvrImporter().ImportFromFile(pathUtf8, result, MvrImportMode::ReplaceProject,
        mvr::preferences::LoadImportOptions(owner->guiConfigServices->Preferences()), progressCallback);
  }
  mark("reader returned");

  preservedModelDetail.Restore(cfg);
  if (!imported) {
    if (preservedLayoutsConfig.has_value())
      cfg.SetValue(kLayoutsConfigKey, *preservedLayoutsConfig);
    else
      cfg.RemoveKey(kLayoutsConfigKey);
    layouts::LayoutManager::Get().LoadFromConfig(cfg);

    importDisabler.reset();
    if (owner->GetStatusBar())
      owner->SetStatusText(_("MVR import failed."), 0);
    mark("failure report begin");
    report.Present(owner, false, result.diagnostics);
    MvrImporter::LogMvrImportDiagnostics(result.diagnostics);
    if (result.diagnostics.empty())
      wxMessageBox(_("Failed to import MVR file."), _("Error"), wxOK | wxICON_ERROR, owner);
    mark("failure report end");
    if (owner->consolePanel)
      owner->consolePanel->AppendMessage("Failed to import " + filePath);
    diagnostics::DiagnosticLogger::Error(
        "MVR import failed: " +
        diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
    owner->mvrImportPipelineActive = false;
    return false;
  }

  setImportStatus("MVR import: refreshing panels...");
  viewer2d::ReconcileFixtureLabelOverridesWithScene(cfg);
  if (owner->consolePanel)
    owner->consolePanel->AppendMessage("Imported " + filePath);
  owner->currentProjectPath.clear();
  owner->currentProjectDisplayName = wxFileName(filePath).GetName();
  ProjectUtils::SaveLastProjectPath("");
  owner->UpdateTitle();

  if (preservedLayoutsConfig.has_value())
    cfg.SetValue(kLayoutsConfigKey, *preservedLayoutsConfig);
  else
    cfg.RemoveKey(kLayoutsConfigKey);
  if (preservedViewer3DRenderStyle.has_value())
    cfg.SetValue(kViewer3DRenderStyleConfigKey, *preservedViewer3DRenderStyle);
  layouts::LayoutManager::Get().LoadFromConfig(cfg);

  mark("panel refresh begin");
  RefreshPanelsAfterMvrSceneChange();
  mark("panel refresh end");
  if (owner->viewportPanel)
    owner->viewportPanel->BeginImportPresentation();

  // Re-enables layout rendering before queuing the scene-dependent preview.
  owner->mvrImportPipelineActive = false;
  owner->NotifySceneVisualContentChanged();

  importDisabler.reset();

  if (owner->GetStatusBar()) {
    const wxString fileName = wxFileName(filePath).GetFullName();
    owner->SetStatusText(wxString::Format(_("MVR imported: %s"), fileName), 0);
  }
  diagnostics::DiagnosticLogger::Info("MVR scene installed, finalizing import");
  owner->NotifyFixtureSymbolProjectReplaced(true);
  owner->RecordRecentFile(pathUtf8);
  mark("modeless report begin");
  report.Present(owner, true, result.diagnostics, &cfg.GetScene());
  mark("modeless report shown, diagnostics begin");
  MvrImporter::LogMvrImportDiagnostics(result.diagnostics);
  mark("diagnostics queued");
  diagnostics::DiagnosticLogger::Info(
      "MVR import completed: " +
      diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
  return true;
}

// Refreshes all scene-dependent UI panels after MVR scene content changes.
void MainWindowIoController::RefreshPanelsAfterMvrSceneChange(
    bool autoColorScene) {
  MainWindow *owner = ownerRef_;
  if (owner == nullptr)
    return;

  if (owner->layoutPanel)
    owner->layoutPanel->ReloadLayouts();
  if (owner->fixturePanel)
    owner->fixturePanel->ReloadData();
  if (owner->trussPanel)
    owner->trussPanel->ReloadData();
  if (owner->supportPanel)
    owner->supportPanel->ReloadData();
  if (owner->sceneObjPanel)
    owner->sceneObjPanel->ReloadData();
  if (owner->viewportPanel) {
    owner->viewportPanel->UpdateScene();
    owner->viewportPanel->Refresh();
  }
  if (owner->viewport2DPanel) {
    if (!owner->HasActiveLayout2DView())
      owner->viewport2DPanel->LoadViewFromConfig();
    owner->viewport2DPanel->UpdateScene();
    owner->viewport2DPanel->Refresh();
  }
  if (owner->viewport2DRenderPanel)
    owner->viewport2DRenderPanel->ApplyConfig();
  if (owner->layerPanel)
    owner->layerPanel->ReloadLayers();
  owner->RefreshSummary();
  owner->RefreshRigging();

  if (autoColorScene) {
    // Keeps MVR scene updates aligned with the existing Tools > Auto color flow.
    wxCommandEvent autoColorEvent;
    owner->OnAutoColor(autoColorEvent);
  }
}

// Opens a file picker and imports the selected MVR file.
void MainWindowIoController::OnImportMVR(wxCommandEvent &) {
  wxString miscDir =
      wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("misc"));
  if (!ownerRef_)
    return;

  wxFileDialog openFileDialog(ownerRef_, _("Import MVR file"), miscDir, "",
                              "MVR files (*.mvr)|*.mvr",
                              wxFD_OPEN | wxFD_FILE_MUST_EXIST);

  if (openFileDialog.ShowModal() == wxID_CANCEL)
    return;

  const wxString filePath = openFileDialog.GetPath();
  const std::string pathUtf8 = filePath.ToUTF8().data();
  (void)ImportMvrWithUserChoice(pathUtf8);
}


// Imports an MVR file after asking whether to open or merge it.
bool MainWindowIoController::ImportMvrWithUserChoice(const std::string &pathUtf8) {
  if (!ownerRef_)
    return false;

  switch (ShowMvrImportChoiceDialog(ownerRef_)) {
  case MvrImportChoice::OpenAsNewProject:
    return ImportMvrWithOfficialPolicy(pathUtf8);
  case MvrImportChoice::MergeIntoCurrentProject:
    return MergeMvrFromPath(pathUtf8);
  case MvrImportChoice::Cancel:
    return false;
  }
  return false;
}

// Merges an MVR file into the current scene.
bool MainWindowIoController::MergeMvrFromPath(const std::string &pathUtf8) {
  constexpr const char *kLayoutsConfigKey = "layouts_collection";
  constexpr const char *kViewer3DRenderStyleConfigKey = "viewer3d_render_style";
  diagnostics::DiagnosticLogger::Info(
      "MVR import started: " +
      diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
  MainWindow *owner = ownerRef_;
  if (owner == nullptr || owner->guiConfigServices == nullptr)
    return false;

  ConfigManager &cfg = owner->guiConfigServices->LegacyConfigManager();
  cfg.CancelScenePreview();
  const auto epoch = cfg.GetSceneEpoch();
  const auto renderRevision = cfg.GetRenderRevision();
  const auto accessRevision = cfg.GetSceneAccessRevision();
  const MvrScene preservedScene = cfg.GetScene();

  diagnostics::DiagnosticLogger::Info(
      "MVR merge started: " +
      diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
  owner->mvrImportPipelineActive = true;
  SplashScreen::Hide();
  if (owner->GetStatusBar())
    owner->SetStatusText(_("MVR merge: importing selected file..."), 0);

  MvrImportResult importResult;
  MvrImporter mergeImporter;
  owner->LockViewportInteraction();
  auto importOptions = mvr::preferences::LoadImportOptions(owner->guiConfigServices->Preferences());
  importOptions.sourceKind = MvrImportSourceKind::MergeImport;
  gui::MvrImportReport report;
  bool imported;
  {
    gui::MvrImportReport::Capture capture(report);
    imported = mergeImporter.ImportFromFile(
        pathUtf8, importResult, MvrImportMode::ParseOnly, importOptions);
  }
  owner->UnlockViewportInteraction();
  report.Present(owner, imported, importResult.diagnostics, &importResult.scene);
  MvrImporter::LogMvrImportDiagnostics(importResult.diagnostics);

  if (!imported) {
    owner->mvrImportPipelineActive = false;
    if (owner->GetStatusBar())
      owner->SetStatusText(_("MVR merge failed."), 0);
    if (importResult.diagnostics.empty())
      wxMessageBox(_("Failed to import MVR file for merge."), _("Error"),
                   wxOK | wxICON_ERROR, owner);
    if (owner->consolePanel)
      owner->consolePanel->AppendMessage("Failed to merge " +
                                         wxString::FromUTF8(pathUtf8));
    diagnostics::DiagnosticLogger::Error(
        "MVR merge failed: " +
        diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
    return false;
  }

  mvr::MvrMergeOptions mergeOptions;
  const mvr::MvrMergeAnalysis preflightAnalysis =
      mvr::AnalyzeImportedSceneMerge(preservedScene, importResult.scene);
  if (preflightAnalysis.uuidCollisionsDetected > 0) {
    const auto collisionBehavior = ShowMvrMergeUuidCollisionDialog(
        owner, preflightAnalysis.uuidCollisionsDetected);
    if (!collisionBehavior.has_value()) {
      owner->mvrImportPipelineActive = false;
      if (owner->GetStatusBar())
        owner->SetStatusText(_("MVR merge cancelled."), 0);
      return false;
    }
    mergeOptions.uuidCollisionBehavior = *collisionBehavior;
  }
  for (const auto &conflict : preflightAnalysis.fixtureTypeConflicts) {
    const auto decision = ShowMvrFixtureTypeConflictDialog(owner, conflict);
    if (!decision.has_value() ||
        *decision == mvr::MvrMergeFixtureTypeDecision::CancelMerge) {
      owner->mvrImportPipelineActive = false;
      if (owner->GetStatusBar())
        owner->SetStatusText(_("MVR merge cancelled."), 0);
      return false;
    }
    mergeOptions.fixtureTypeDecisions[conflict.normalizedTypeName] =
        *decision;
  }
  const mvr::MvrMergeAnalysis applyAnalysis =
      mvr::AnalyzeImportedSceneMerge(preservedScene, importResult.scene,
                                     mergeOptions);
  if (cfg.GetSceneEpoch() != epoch || cfg.GetRenderRevision() != renderRevision ||
      cfg.GetSceneAccessRevision() != accessRevision || cfg.HasScenePreview()) {
    owner->mvrImportPipelineActive = false;
    if (owner->GetStatusBar())
      owner->SetStatusText(_("MVR merge cancelled."), 0);
    return false;
  }
  auto candidate = preservedScene;
  const auto prepared = mvr::ApplyProjectMerge(candidate, importResult.scene, applyAnalysis,
                                               cfg.GetSceneAccessFlags(), cfg.GetSceneAccessIndex());
  if (prepared.denied) {
    owner->mvrImportPipelineActive = false;
    if (owner->GetStatusBar())
      owner->SetStatusText(_("MVR merge cancelled."), 0);
    wxMessageBox(_("The selection contains protected scene elements."),
                 _("MVR Merge Cancelled"), wxOK | wxICON_WARNING, owner);
    return false;
  }
  const auto &mergeResult = prepared.merge;
  if (mergeResult.fixtureTypeConflictsBlocked > 0) {
    owner->mvrImportPipelineActive = false;
    if (owner->GetStatusBar())
      owner->SetStatusText(_("MVR merge cancelled."), 0);
    wxMessageBox(_("The MVR merge was cancelled because fixture type definition "
                 "conflicts were not resolved."),
                 _("MVR Merge Cancelled"), wxOK | wxICON_WARNING, owner);
    return false;
  }
  cfg.PushUndoState("merge MVR");
  cfg.GetScene() = std::move(candidate);
  viewer2d::ReconcileFixtureLabelOverridesWithScene(cfg);
  RefreshPanelsAfterMvrSceneChange(false);
  owner->mvrImportPipelineActive = false;
  owner->NotifySceneVisualContentChanged();

  const wxString fileName =
      wxFileName(wxString::FromUTF8(pathUtf8)).GetFullName();
  if (owner->consolePanel) {
    std::ostringstream summary;
    summary << "Merged " << pathUtf8 << " (" << mergeResult.fixturesAdded
            << " fixtures, " << mergeResult.trussesAdded << " trusses, "
            << mergeResult.supportsAdded << " supports, "
            << mergeResult.sceneObjectsAdded << " objects";
    if (mergeResult.nonObjectLookupConflictsResolved > 0)
      summary << ", " << mergeResult.nonObjectLookupConflictsResolved
              << " lookup conflicts resolved";
    const std::string patchWarningSummary =
        FormatMvrMergePatchAddressWarningSummary(applyAnalysis);
    if (!patchWarningSummary.empty())
      summary << "; Warning: " << patchWarningSummary;
    summary << ")";
    owner->consolePanel->AppendMessage(wxString::FromUTF8(summary.str()));
  }
  if (owner->GetStatusBar())
    owner->SetStatusText(wxString::Format(_("MVR merged: %s"), fileName), 0);
  diagnostics::DiagnosticLogger::Info(
      "MVR merge completed: " +
      diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
  return true;
}

// Applies the official MVR-open policy after dirty checks.
bool MainWindowIoController::ImportMvrWithOfficialPolicy(
    const std::string &pathUtf8, bool startup) {
  if (!ownerRef_)
    return false;

  if (!startup && !ownerRef_->ConfirmSaveIfDirty(_("importing an MVR file"), _("Import MVR")))
    return false;

  // The importer only replaces the project after preparing a usable scene.
  return ImportMvrFromPath(pathUtf8);
}

// Routes startup file paths to the corresponding project or MVR open workflow.
bool MainWindowIoController::OpenPathFromCommandLine(
    const std::string &pathUtf8) {
  if (!ownerRef_)
    return false;

  MainWindow *owner = ownerRef_;
  if (owner == nullptr)
    return false;
  std::string extension =
      wxFileName(wxString::FromUTF8(pathUtf8)).GetExt().Lower().ToStdString();
  std::string projectExtension =
      wxString::FromUTF8(ProjectUtils::PROJECT_EXTENSION)
          .AfterFirst('.')
          .Lower()
          .ToStdString();

  if (extension == projectExtension) {
    const bool shouldSkipDirtyConfirmation =
        owner->IsStartupProjectLoadPending() ||
        owner->IsStartupInitializationPending() ||
        owner->currentProjectPath.empty() ||
        (owner->deferredStartupOpenPath.has_value() &&
         owner->currentProjectPath.empty());
    if (!shouldSkipDirtyConfirmation &&
        !owner->ConfirmSaveIfDirty(_("loading a project"), _("Open Project")))
      return false;

    return OpenProjectFile(pathUtf8);
  }

  if (extension == "mvr") {
    diagnostics::DiagnosticLogger::Info(
        "Opening MVR from external request: " +
        diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
    const bool startup = owner->IsStartupProjectLoadPending() ||
                         owner->IsStartupInitializationPending() ||
                         owner->startupDeferredOpenInProgress;
    const bool imported = ImportMvrWithOfficialPolicy(pathUtf8, startup);
    wxFileName fileInfo(wxString::FromUTF8(pathUtf8));
    if (imported) {
      diagnostics::DiagnosticLogger::Info("MVR imported: " +
                                          fileInfo.GetFullName().ToStdString());
    } else {
      diagnostics::DiagnosticLogger::Error(
          "MVR import failed: " +
          diagnostics::DiagnosticLogger::FileNameOnly(pathUtf8));
    }
    return imported;
  }

  if (owner->GetStatusBar())
    owner->SetStatusText(_("Unsupported startup file format."), 0);
  if (owner->consolePanel) {
    owner->consolePanel->AppendMessage("Unsupported startup file: " +
                                       wxString::FromUTF8(pathUtf8));
  }
  wxMessageBox(wxString::Format(
                   _("Unsupported startup file. Use %s or .mvr files."),
                   wxString::FromUTF8(ProjectUtils::PROJECT_EXTENSION)),
               _("Unsupported file"), wxOK | wxICON_WARNING, owner);
  return false;
}

// Publishes a native project and reports the result through the existing UI.
bool MainWindowIoController::OpenProjectFile(const std::string &pathUtf8) {
  auto *owner = ownerRef_;
  if (!owner) return false;
  if (!owner->LoadProjectFromPath(pathUtf8)) {
    wxMessageBox(_("Failed to load project."), _("Error"), wxOK | wxICON_ERROR,
                 owner);
    if (owner->GetStatusBar())
      owner->SetStatusText(_("Project load failed."), 0);
    if (owner->consolePanel) {
      owner->consolePanel->AppendMessage("Failed to load " +
                                         wxString::FromUTF8(pathUtf8));
    }
    return false;
  }

  if (owner->GetStatusBar()) {
    wxFileName fileInfo(wxString::FromUTF8(pathUtf8));
    owner->SetStatusText(
        wxString::Format(_("Project loaded: %s"), fileInfo.GetFullName()), 0);
  }
  return true;
}
