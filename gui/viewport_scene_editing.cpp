/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 * License: GNU General Public License version 3 or later
 */
#include "viewport_scene_editing.h"
#include "configmanager.h"
#include "fixture_patch_service.h"
#include "fixture_network_reference.h"
#include "filesystem_path_utils.h"
#include "gdtfloader.h"
#include "command/command_mutation_transaction.h"
#include "fixturepatchdialog.h"
#include "fixturetablepanel.h"
#include "guiconfigservices.h"
#include "mainwindow.h"
#include "project_mutation_host.h"
#include "trusstablepanel.h"

#include <algorithm>

// Resolve identities through the table's stable item keys, including sorted rows.
void FixtureTablePanel::EditByUuid(const std::string &uuid) {
  for (unsigned row = 0; row < table->GetItemCount(); ++row) {
    const auto item = table->RowToItem(row);
    if (UuidForItem(item) != uuid) continue;
    wxDataViewEvent event(wxEVT_DATAVIEW_ITEM_ACTIVATED, table, item);
    OnItemActivated(event);
    return;
  }
}

void TrussTablePanel::EditByUuid(const std::string &uuid) {
  const auto item = ItemForUuid(uuid);
  if (!item.IsOk()) return;
  wxDataViewEvent event(wxEVT_DATAVIEW_ITEM_ACTIVATED, table, item);
  OnItemActivated(event);
}

namespace gui::viewport {
bool ApplyFixturePatch(ConfigManager &config, const std::string &uuid,
                       int fixtureId, const std::string &address,
                       std::string &error) {
  auto &scene = config.GetScene();
  const auto found = scene.fixtures.find(uuid);
  if (found == scene.fixtures.end() || fixtureId < 0) return false;
  Fixture candidate = found->second;
  const auto result = perastage::patch::SetFixturePrimaryPatch(candidate, address);
  if (!result) { error = result.detail; return false; }
  candidate.fixtureId = fixtureId;
  if (candidate.fixtureId == found->second.fixtureId &&
      candidate.address == found->second.address &&
      candidate.dmxAddresses == found->second.dmxAddresses) return false;
  const perastage::scene_identity::ObjectReference target{
      perastage::scene_identity::ObjectKind::Fixture, uuid};
  if (config.GetSceneAccessIndex().Validate(std::span(&target, 1), false, false)) {
    error = std::string(_("The selection contains protected scene elements.").ToUTF8());
    return false;
  }
  config.CancelScenePreview();
  const scene_grouping::ObjectSelection selection{
      config.GetSelectedFixtures(), config.GetSelectedTrusses(),
      config.GetSelectedSupports(), config.GetSelectedSceneObjects(),
      config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config);
  const MvrScene before = scene;
  found->second.fixtureId = candidate.fixtureId;
  found->second.address = std::move(candidate.address);
  found->second.dmxAddresses = std::move(candidate.dmxAddresses);
  host.CommitMutation(before, selection, "edit fixture patch");
  return true;
}

bool ApplyFixtureMode(ConfigManager &config, const std::string &uuid,
                      const std::string &mode) {
  auto &scene = config.GetScene();
  const auto existing = scene.fixtures.find(uuid);
  const perastage::scene_identity::ObjectReference target{
      perastage::scene_identity::ObjectKind::Fixture, uuid};
  if (existing == scene.fixtures.end() || mode.empty() || existing->second.gdtfSpec.empty() ||
      config.GetSceneAccessIndex().Validate(std::span(&target, 1), false, false)) return false;
  if (existing->second.gdtfMode == mode) return true;
  const auto path = PathUtils::ResolveSceneResourcePath(existing->second.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath));
  const auto modes = ReadGdtfModeChoices(PathUtils::PathToUtf8(path));
  if (std::ranges::count(modes, mode) != 1) return false;
  auto candidate = existing->second;
  candidate.gdtfMode = mode;
  if (!fixture_network::InspectReferences(candidate, path)) return false;
  scene_grouping::ObjectSelection selection{
      config.GetSelectedFixtures(), config.GetSelectedTrusses(), config.GetSelectedSupports(),
      config.GetSelectedSceneObjects(), config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config);
  perastage::command::ExecutionContext context{scene, selection, host};
  perastage::command::MutationTransaction transaction(context);
  existing->second.gdtfMode = mode;
  transaction.Commit({true, false}, "edit fixture mode");
  return true;
}

bool EditFixturePatch(wxWindow *parent, const std::string &uuid,
                      const std::function<bool()> &contextCurrent) {
  auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto found = config.GetScene().fixtures.find(uuid);
  if (found == config.GetScene().fixtures.end()) return false;
  const auto epoch = config.GetSceneEpoch();
  const auto revision = config.GetRenderRevision();
  FixturePatchDialog dialog(parent, found->second);
  if (dialog.ShowModal() != wxID_OK || config.GetSceneEpoch() != epoch ||
      config.GetRenderRevision() != revision || (contextCurrent && !contextCurrent())) return false;
  const int universe = dialog.GetUniverse(), channel = dialog.GetChannel();
  const std::string address = universe == 0 ? std::string{}
      : std::to_string(universe) + "." + std::to_string(channel);
  std::string error;
  if (!ApplyFixturePatch(config, uuid, dialog.GetFixtureId(), address, error)) {
    if (!error.empty()) wxMessageBox(wxString::FromUTF8(error),
        _("Edit DMX Patch"), wxOK | wxICON_ERROR, parent);
    return false;
  }
  if (MainWindow::Instance()) MainWindow::Instance()->RefreshAfterToolSceneUpdate();
  return true;
}
} // namespace gui::viewport
