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
#include "creation_layer.h"
#include "scene_navigator_actions.h"
#include "layer_identity.h"
#include "filesystem_path_utils.h"
#include "mainwindow.h"
#include "organization/allocate_scene_uuid.h"

#include <filesystem>
#include <string>
#include <vector>

#include <wx/msgdlg.h>
#include <wx/string.h>

#include "addfixturedialog.h"
#include "configmanager.h"
#include "consolepanel.h"
#include "continuous_placement_type.h"
#include "fixture.h"
#include "fixture_insertion_context.h"
#include "runtime_storage.h"
#include "fixturetablepanel.h"
#include "gdtfdictionary.h"
#include "gdtf_fixture_insertion_preparation.h"
#include "guiconfigservices.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include "diagnostics/DiagnosticLogger.h"

namespace {

// Returns a UTF-8 filename stem for fallback fixture naming.
std::string Utf8StemFromPath(const std::string &path) {
  const auto stem = PathUtils::PathFromUtf8(path).stem();
  return PathUtils::PathToUtf8(stem);
}

// Writes fixture insertion preparation diagnostics to the app log and console.
void LogPreparationDiagnostics(
    const gdtf::GdtfFixtureInsertionPreparation &preparation,
    ConsolePanel *consolePanel) {
  const std::string filename =
      diagnostics::DiagnosticLogger::FileNameOnly(
          PathUtils::PathToUtf8(preparation.sourcePath));
  for (const auto &diagnostic : preparation.diagnostics) {
    const std::string message =
        "GDTF insertion " + diagnostic.stage + " [" + diagnostic.code +
        "] " + filename + ": " + diagnostic.message +
        (diagnostic.detail.empty() ? std::string()
                                   : " (" + diagnostic.detail + ")");
    if (diagnostic.severity ==
        gdtf::FixtureInsertionDiagnosticSeverity::Error) {
      diagnostics::DiagnosticLogger::Error(message);
      if (consolePanel)
        consolePanel->AppendMessage("[ERROR] " + message);
    } else if (diagnostic.severity ==
               gdtf::FixtureInsertionDiagnosticSeverity::Warning) {
      diagnostics::DiagnosticLogger::Warning(message);
      if (consolePanel)
        consolePanel->AppendMessage("[WARN] " + message);
    } else {
      diagnostics::DiagnosticLogger::Info(message);
    }
  }
}

} // namespace

// Adds fixtures from a validated GDTF path using fixed or continuous placement.
FixtureInsertionResult MainWindow::AddFixtureFromGdtfPath(
    const std::string &gdtfPath, const std::string &suggestedName,
    const FixtureInsertionContext *context, const std::string &packageName,
    const std::string &revisionId) {
  using Result = FixtureInsertionResult;
  namespace fs = std::filesystem;
  if (gdtfPath.empty()) {
    wxMessageBox(_("No GDTF file selected."), _("Add fixture"), wxOK | wxICON_ERROR);
    if (consolePanel)
      consolePanel->AppendMessage(
          "[ERROR] Add fixture failed: empty GDTF path");
    return Result::Rejected;
  }
  const wxString gdtfPathWx = wxString::FromUTF8(gdtfPath);

  auto &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto epoch = cfg.GetSceneEpoch();
  auto source = PathUtils::PathFromUtf8(gdtfPath);
  std::optional<runtime_storage::TemporaryWorkspace> storage;
  if (context) {
    // Pin the bytes used by preparation and by project publication.
    storage.emplace("dropped-gdtf");
    std::error_code error;
    if (storage->IsValid()) {
      const auto copy = storage->Path() / source.filename();
      fs::copy_file(source, copy, error);
      if (!error) source = copy;
    }
    if (!storage->IsValid() || error) {
      wxMessageBox(_("The GDTF file could not be copied into the project."), _("Add fixture"),
                   wxOK | wxICON_ERROR, this);
      return Result::Rejected;
    }
  }
  const auto preparation = gdtf::PrepareGdtfFixtureInsertion(source);
  LogPreparationDiagnostics(preparation, consolePanel);
  if (!preparation.success) {
    const auto *error = gdtf::FirstError(preparation);
    const std::string reason =
        error ? error->message : "The selected GDTF file could not be read.";
    wxMessageBox(wxString(_("Could not add the selected GDTF fixture.\n")) +
                     wxString::FromUTF8(reason),
                 _("Add fixture"), wxOK | wxICON_ERROR);
    return Result::Rejected;
  }

  std::string defaultName =
      suggestedName.empty() ? preparation.fixtureDisplayName : suggestedName;
  if (defaultName.empty())
    defaultName = Utf8StemFromPath(gdtfPath);

  if (consolePanel)
    consolePanel->AppendMessage(
        wxString::Format("[INFO] Loading GDTF fixture from: %s", gdtfPathWx));

  std::vector<std::string> modes = preparation.dmxModeNames;

  diagnostics::DiagnosticLogger::Info(
      "GDTF insertion dialog opened for " +
      diagnostics::DiagnosticLogger::FileNameOnly(gdtfPath) + " modes=" +
      std::to_string(modes.size()));
  AddFixtureDialog dlg(this, wxString::FromUTF8(defaultName), modes, context != nullptr);
  if (dlg.ShowModal() != wxID_OK)
    return Result::Rejected;

  float weight = preparation.weightKg.value_or(0.0f);
  float power = preparation.powerConsumptionW.value_or(0.0f);
  std::string defaultColor = preparation.modelColorHex;
  if (auto dictEntry = GdtfDictionary::Get(defaultName)) {
    if (!dictEntry->visualColorHex.empty())
      defaultColor = dictEntry->visualColorHex;
  }

  const bool continuousPlacement = dlg.IsContinuousPlacementEnabled();
  int count = continuousPlacement ? 1 : dlg.GetUnitCount();
  std::string name = dlg.GetFixtureName();
  int startId = dlg.GetFixtureId();
  std::string mode = dlg.GetMode();

  const auto isEligible = [context](const wxWindow *viewer) {
    return viewer && viewer->IsShownOnScreen() && (!context || context->viewport.get() == viewer);
  };
  auto *target2D = isEligible(viewport2DPanel) ? viewport2DPanel : nullptr;
  auto *target3D = isEligible(viewportPanel) ? viewportPanel : nullptr;
  if (context && (cfg.GetSceneEpoch() != epoch || cfg.HasScenePreview() ||
                  (!target2D && !target3D)))
    return Result::Rejected;
  if (layerdomain::CreationLayer(cfg).empty() || !gui::organization::CheckScopeEditable(*this, cfg,
          {perastage::scene_access::OrganizationKind::Layer, cfg.GetCurrentLayer()}))
    return Result::Rejected;
  cfg.CancelScenePreview();
  const bool preview = continuousPlacement && (target2D || target3D);
  auto &sceneRef = cfg.GetScene();
  std::string spec = PathUtils::PathToUtf8(source);
  if (!sceneRef.basePath.empty() && !storage) {
    std::error_code error;
    const auto relative = fs::relative(source, PathUtils::PathFromUtf8(sceneRef.basePath), error);
    if (!error && !relative.empty() && *relative.begin() != "..")
      spec = PathUtils::PathToUtf8(relative);
  }

  const auto layerName = cfg.GetCurrentLayer();
  runtime_storage::SceneResourceLeasePtr lease;

  int maxId = 0;
  for (const auto &[uuid, fix] : sceneRef.fixtures) {
    if (fix.fixtureId > maxId)
      maxId = fix.fixtureId;
  }
  if (startId <= 0)
    startId = maxId + 1;

  std::string firstAddedFixtureUuid;
  for (int i = 0; i < count; ++i) {
    Fixture f;
    f.uuid = perastage::organization::AllocateSceneUuid(sceneRef);
    if (f.uuid.empty())
      break;
    if (firstAddedFixtureUuid.empty()) {
      if (!preview) cfg.PushUndoState("add fixture");
      if (storage) {
        lease = storage->TransferToSceneLease();
        sceneRef.runtimeResourceLeases.push_back(lease);
      }
      firstAddedFixtureUuid = f.uuid;
    }
    f.instanceName = name;
    f.typeName = defaultName;
    f.fixtureId = startId + i;
    f.gdtfSpec = spec;
    f.package = {spec, packageName.empty() ? PathUtils::PathToUtf8(source.filename()) : packageName,
                 revisionId.empty() ? "local" : "share", revisionId};
    f.gdtfMode = mode;
    layerdomain::AssignLayer(sceneRef, f, layerName);
    f.weightKg = weight;
    f.SetSourcePlanningPower(preparation.powerConsumptionW);
    f.physicalPropertiesSource = FixturePhysicalPropertiesSource::Gdtf;
    f.physicalPropertiesDirty = false;
    f.automaticVisualColorHex = defaultColor;
    sceneRef.fixtures[f.uuid] = f;
  }

  if (firstAddedFixtureUuid.empty())
    return Result::Rejected;
  if (preview) {
    if (target2D)
      target2D->BeginContinuousPlacement(ContinuousPlacementType::Fixture, firstAddedFixtureUuid, lease);
    else
      target3D->BeginContinuousPlacement(ContinuousPlacementType::Fixture, firstAddedFixtureUuid, lease);
  }
  RefreshAfterSceneChange(true, true, !preview);
  if (preview && context) {
    if (target2D)
      target2D->InitializeDroppedPlacement(context->dropPosition, context->placementEnded);
    else
      target3D->InitializeDroppedPlacement(context->dropPosition, context->placementEnded);
  }
  RefreshSummary();
  diagnostics::DiagnosticLogger::Info(
      "GDTF fixture insertion completed for " +
      diagnostics::DiagnosticLogger::FileNameOnly(gdtfPath) + " count=" +
      std::to_string(count) + " mode=" + mode);
  return preview ? Result::PlacementStarted : Result::Inserted;
}
