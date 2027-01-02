/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "fixturetablepanel.h"
#include "fixturetable/patch_warning_ranges.h"
#include "fixturetable/fixture_table_columns.h"
#include "guiconfigservices.h"
#include "configmanager.h"
#include "patch/break_editor.h"
#include "viewport_scene_editing.h"
#include "fixture_patch_edit_plan.h"
#include "addressdialog.h"
#include "position_selection.h"
#include "project_mutation_host.h"
#include "mainwindow.h"
#include <limits>
#include <wx/settings.h>
#include <wx/utils.h>

void FixtureTablePanel::HighlightPatchConflicts() {
  using namespace gui::patching;
  const auto universe = FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Universe);
  const auto channel = FixtureTableColumns::ToIndex(FixtureTableColumns::Column::Channel);
  patchWarnings.clear();
  const auto &config = static_cast<const ConfigManager &>(guiConfigServices->LegacyConfigManager());
  const auto &scene = config.GetScene();
  const auto snapshot = Snapshot(scene);
  const auto accent = wxSystemSettings::GetColour(wxSYS_COLOUR_HOTLIGHT);
  for (unsigned row = 0; row < table->GetItemCount() && row < rowUuids.size(); ++row) {
    store->ClearCellTextColour(row, universe);
    store->ClearCellTextColour(row, channel);
    const auto &id = rowUuids[row];
    if (!snapshot.allocations.contains(id) || !scene.fixtures.contains(id)) continue;
    const auto &a = snapshot.allocations.at(id);
    const auto view = dmx_patch::InspectBreaks(scene.fixtures.at(id), a);
    const bool warning = a.invalid || a.unresolved || std::ranges::any_of(view.rows, [](const auto &pair) {
      return pair.second.Warning() || pair.second.address.empty();
    });
    if (!warning && !view.Multiple()) continue;
    auto &tooltip = patchWarnings[id];
    tooltip = Summary(view);
    if (view.Multiple()) tooltip += "\n" + _("Edit DMX Patch...");
    else {
      const auto &primary = view.rows.at("0");
      if (primary.invalid)
        tooltip = _("Invalid DMX start address. The channel must be between 1 and 512.");
      if (primary.overflow && primary.width && a.starts.at("0").universe <= std::numeric_limits<int>::max()) {
        const auto start = a.starts.at("0");
        const auto ranges = wxString::FromUTF8(fixture_patch_presentation::SpanRanges(
            start.universe, start.channel, *primary.width));
        tooltip = wxString::Format(_("DMX footprint exceeds universe %d. Primary footprint: %d channels. Start: %s. Hypothetical continuous Auto Span ranges: %s. The manually entered start address is preserved. Continuous operation requires routing support in the receiving or controlling application; these ranges do not define additional DMX breaks."),
            static_cast<int>(start.universe), *primary.width, wxString::FromUTF8(primary.address), ranges);
      }
      if (primary.overlap && primary.overflow) tooltip += "\n" + _("DMX overlap with another fixture in the assigned universe.");
    }
    store->SetCellTextColour(row, channel, warning ? *wxRED : accent);
    if (!a.overlaps.empty() || view.Multiple())
      store->SetCellTextColour(row, universe, !a.overlaps.empty() ? *wxRED : accent);
  }
  if (!activeHoverTooltip.empty())
    UpdateHoverTooltip(table->ScreenToClient(wxGetMousePosition()));
}

// Keep table values numeric and primary-only. Stage the whole selection before
// publishing, so a failed row cannot leave partially changed cells or history.
void FixtureTablePanel::EditPatchCells(const std::vector<std::string> &ids, const std::string &current) {
  using namespace gui::patching;
  using namespace perastage;
  auto &config = guiConfigServices->LegacyConfigManager();
  const auto epoch = config.GetSceneEpoch(), revision = config.GetRenderRevision();
  const auto selection = config.GetSelectionRevision();
  const auto &scene = static_cast<const ConfigManager &>(config).GetScene();
  const auto snapshot = Snapshot(scene);
  std::vector<scene_identity::ObjectReference> targets;
  std::vector<dmx_patch::FixtureBreaks> views;
  for (const auto &id : ids) {
    if (!snapshot.allocations.contains(id) || !scene.fixtures.contains(id)) return;
    targets.push_back({scene_identity::ObjectKind::Fixture, id});
    views.push_back(dmx_patch::InspectBreaks(scene.fixtures.at(id), snapshot.allocations.at(id)));
  }
  const auto valid = [&] {
    return epoch == config.GetSceneEpoch() && revision == config.GetRenderRevision() &&
        selection == config.GetSelectionRevision() && !config.GetSceneAccessIndex().Validate(targets, false, false);
  };
  if (views.empty() || !valid() || !scene.fixtures.contains(current)) return;
  std::vector<dmx_patch::BreakEdit> edits;
  const auto choices = dmx_patch::SelectBreaks(views);
  if (choices.visible) {
    wxMenu menu;
    const auto action = menu.Append(wxID_ANY, _("Edit DMX Patch..."))->GetId();
    if (GetPopupMenuSelectionFromUser(menu) != action || !valid()) return;
    if (ids.size() == 1) {
      gui::viewport::EditFixturePatch(this, ids.front(), valid);
      return;
    }
    wxDialog dialog(this, wxID_ANY, _("Edit DMX Patch"));
    auto *layout = new wxBoxSizer(wxVERTICAL);
    auto *grid = new wxFlexGridSizer(2, 5, 5);
    BreakFields fields;
    fields.Add(&dialog, grid, views.front(), _("Universe:"), _("Channel:"));
    fields.ForSelection(views);
    layout->Add(grid, 1, wxALL | wxEXPAND, 12);
    layout->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 12);
    dialog.SetSizerAndFit(layout);
    if (dialog.ShowModal() != wxID_OK || !valid()) return;
    auto values = fields.Edits();
    if (!values) {
      wxMessageBox(_("Invalid address"), _("DMX Patch"), wxOK | wxICON_WARNING, this);
      return;
    }
    for (const auto &id : ids) edits.push_back({id, *values});
  } else {
    if (ids.size() > 1 && dmx_patch::UnsafePlacement(snapshot, {ids.begin(), ids.end()})) {
      wxMessageBox(Unsafe(), _("DMX Patch"), wxOK | wxICON_WARNING, this);
      return;
    }
    const auto start = patch::ParseFixturePatchAddress(scene.fixtures.at(current).address);
    AddressDialog dialog(this, start ? start->universe : 0, start ? start->channel : 0);
    if (dialog.ShowModal() != wxID_OK || !valid()) return;
    std::vector<int> counts;
    for (const auto &view : views) counts.push_back(view.rows.at("0").width.value_or(0));
    const auto plan = patch::PlanTablePatch(counts, dialog.GetUniverse(), dialog.GetChannel());
    if (plan.size() != ids.size()) {
      wxMessageBox(_("Invalid address"), _("DMX Patch"), wxOK | wxICON_WARNING, this);
      return;
    }
    for (size_t i = 0; i < ids.size(); ++i)
      edits.push_back({ids[i], {{"0", std::to_string(plan[i].universe) + "." + std::to_string(plan[i].channel)}}});
  }
  auto batch = dmx_patch::StageBreaks(scene, snapshot, edits);
  if (!batch) {
    wxMessageBox(wxString::FromUTF8(batch.error), _("DMX Patch"), wxOK | wxICON_WARNING, this);
    return;
  }
  if (batch.changes.empty()) return;
  const MvrScene before = scene;
  const auto selected = position_selection::SelectionFrom(config);
  GuiProjectMutationHost host(config);
  for (auto &change : batch.changes) {
    auto &f = config.GetScene().fixtures.at(change.fixtureUuid);
    f.address = std::move(change.primary);
    f.dmxAddresses = std::move(change.addresses);
  }
  host.CommitMutation(before, selected, "edit DMX patch");
  if (auto *main = dynamic_cast<MainWindow *>(wxGetTopLevelParent(this))) main->RefreshAfterToolSceneUpdate();
  else ReloadData();
}
