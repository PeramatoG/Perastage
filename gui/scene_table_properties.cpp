// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layer_identity.h"
#include "scene_navigator_actions.h"
#include "scene_table_properties.h"

#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "dataview_item_identity.h"
#include "table_cell_input.h"
#include "project_mutation_host.h"
#include "properties/scene_property_edits.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <memory>
#include <wx/msgdlg.h>

namespace gui::scene_tables {

EditAccess::EditAccess(wxWindow &owner, const ConfigManager &config,
                       perastage::scene_identity::ObjectKind kind,
                       const std::vector<std::string> &uuids)
    : owner_(owner), config_(config), epoch_(config.GetSceneEpoch()),
      revision_(config.GetRenderRevision()) {
  targets_.reserve(uuids.size());
  for (const auto &uuid : uuids)
    targets_.push_back({kind, uuid});
}

bool EditAccess::Validate() const {
  return epoch_ == config_.GetSceneEpoch() && revision_ == config_.GetRenderRevision() &&
         organization::CheckTargetsEditable(owner_, config_, targets_, false);
}

bool EditAccess::ValidateLayer(const wxString &name) const {
  return organization::CheckScopeEditable(owner_, config_,
      {perastage::scene_access::OrganizationKind::Layer,
       layerdomain::ResolveLayerReference(config_.GetScene(), std::string(name.ToUTF8()))});
}

namespace {
using namespace perastage;
using query::PropertyStatus;
using scene_identity::ObjectKind;

std::optional<ObjectKind> EntityKind(tables::Row row) {
  switch (row) {
  case tables::Row::Fixture: return ObjectKind::Fixture;
  case tables::Row::Truss: return ObjectKind::Truss;
  case tables::Row::Support: return ObjectKind::Support;
  case tables::Row::SceneObject: return ObjectKind::SceneObject;
  default: return std::nullopt;
  }
  return std::nullopt;
}

wxString FormatPosition(double mm, Units::DistanceUnitSystem units) {
  return wxString::FromUTF8(Units::FormatDistanceFromMillimeters(
      mm, units, Units::ValueFormatContext::Table));
}
} // namespace

CommonCells FormatCommonCells(const perastage::query::SceneRow &row,
                              Units::DistanceUnitSystem distance) {
  return {wxString::FromUTF8(row.name.data(), row.name.size()),
          {FormatPosition(row.worldTransform.o[0], distance),
           FormatPosition(row.worldTransform.o[1], distance),
           FormatPosition(row.worldTransform.o[2], distance)}};
}

CellEditResult EditPropertyCell(ConfigManager &config, wxDataViewListCtrl &table,
                                const StableDataViewIdentityIndex &identity,
                                const wxDataViewItemArray &selection,
                                perastage::tables::Id tableId, int modelColumn,
                                const wxString &input, Units::DistanceUnitSystem units,
                                const char *undoLabel, bool handleName) {
  const auto &schema = tables::GetSchema(tableId);
  const auto *column = tables::FindModelColumn(schema, modelColumn);
  const auto kind = EntityKind(schema.row);
  const auto *field = column ? query::FindProperty(column->property) : nullptr;
  const bool entityRotation = field && query::RotationComponent(field->id) &&
      (tableId == tables::Id::FocusPoints || tableId == tables::Id::VideoDevices);
  if (!field || !kind || (column->edit != tables::Edit::Direct && !entityRotation))
    return {CellEdit::Specialized};
  const bool rename = std::string_view(column->property) == "object.name";
  if (rename && !handleName)
    return {CellEdit::Specialized};

  const auto reject = [&] {
    wxMessageBox(field->type == query::ValueType::Text ? _("Invalid value") : _("Invalid numeric value"),
                 _("Error"), wxOK | wxICON_ERROR, &table);
    return CellEditResult{CellEdit::Rejected};
  };

  auto &scene = config.GetScene();
  std::set<std::string> pending;
  for (const auto &item : selection) {
    auto uuid = identity.UuidForKey(StableItemKey(table, item));
    if (uuid.empty())
      return reject();
    pending.insert(std::move(uuid));
  }
  std::vector<std::string> ordered;
  ordered.reserve(pending.size());
  for (const auto &target : config.GetOrderedSelection()) {
    // The cell selection may contain a fallback row that is not selected in
    // the scene. Only UUIDs captured from this table are editable here.
    if (pending.erase(target.uuid))
      ordered.push_back(target.uuid);
  }
  ordered.insert(ordered.end(), pending.begin(), pending.end());

  if (config.HasScenePreview()) {
    // Capture stable identities before cancelling a gesture can refresh the table.
    std::vector<scene_identity::ObjectReference> targets;
    for (const auto &uuid : ordered) targets.push_back({*kind, uuid});
    if (config.GetSceneAccessIndex().Validate(targets, false, false)) return reject();
    config.CancelScenePreview();
  }

  std::vector<query::PropertyEdit> edits;
  edits.reserve(ordered.size());
  for (std::size_t i = 0; i < ordered.size(); ++i) {
    query::PropertyEdit edit{{*kind, std::move(ordered[i])}, column->property, {}};
    const auto before = query::ReadProperty(scene, edit.target, edit.property);
    if (before.status != PropertyStatus::Value) return reject();
    const auto parsed = ParseCell(*field, input, before.value, i, ordered.size(), units);
    if (!parsed) return reject();
    edit.value = *parsed;
    edits.push_back(std::move(edit));
  }

  scene_grouping::ObjectSelection selected{
      .fixtures = config.GetSelectedFixtures(), .trusses = config.GetSelectedTrusses(),
      .supports = config.GetSelectedSupports(), .sceneObjects = config.GetSelectedSceneObjects(),
      .groupObjects = config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config);
  command::ExecutionContext context{scene, selected, host};
  std::unique_ptr<command::MutationTransaction> transaction;
  auto result = query::ApplyPropertyEdits(scene, edits,
      std::cref(config.GetSceneAccessIndex()), [&] {
    transaction = std::make_unique<command::MutationTransaction>(context);
  });
  if (result.status != PropertyStatus::Value)
    return reject();
  if (!transaction)
    return {CellEdit::Unchanged};

  for (const auto &target : result.affected) {
    const auto row = identity.ModelRowForUuid(target.uuid);
    if (!row)
      continue;
    const auto actual = query::ReadProperty(scene, target, column->property);
    if (auto value = FormatCell(*field, actual.value, units))
      table.SetValue(*value, *row, modelColumn);
  }
  transaction->Commit({true, false}, undoLabel);
  return {CellEdit::Changed, std::move(result.affected)};
}
} // namespace gui::scene_tables
