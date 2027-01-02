/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/break_properties.h"
#include "configmanager.h"
#include "project_mutation_host.h"
#include "position_selection.h"
#include <wx/intl.h>
#include <wx/msgdlg.h>

namespace gui::patching {
using namespace perastage;
void BreakProperties::Update(const MvrScene &scene, const sceneproperties::Projection &projection,
                             properties::Sheet &sheet) {
  source.reset();
  choices = {};
  std::vector<dmx_patch::FixtureBreaks> views;
  MvrScene subset;
  for (const auto &ref : projection.selection) {
    if (ref.kind != scene_identity::ObjectKind::Fixture || !scene.fixtures.contains(ref.uuid)) {
      preferred.clear();
      return;
    }
    subset.fixtures.emplace(ref.uuid, scene.fixtures.at(ref.uuid));
  }
  if (subset.fixtures.empty()) { preferred.clear(); return; }
  source = std::make_unique<dmx_patch::Snapshot>(dmx_patch::BuildSnapshot(subset, 0, Resolver(scene)));
  for (const auto &[id, f] : subset.fixtures)
    views.push_back(dmx_patch::InspectBreaks(f, source->allocations.at(id)));
  choices = dmx_patch::SelectBreaks(views, preferred);
  const auto *selected = choices.Selected();
  preferred = selected ? selected->id : "";
  if (!choices.visible) { source.reset(); return; }
  properties::ReferenceChoice options;
  options.placeholder = _("Invalid break ID");
  for (const auto &choice : choices.choices)
    options.options.push_back({Label(choice, views.size()), choice.id});
  if (selected) options.selected = selected->id;
  properties::Row selector{kBreakSelector, _("DMX Break"), options, selected != nullptr, false, {}, "dmx.break"};
  const auto address = selected ? patch::ParseFixturePatchAddress(selected->address) : std::nullopt;
  const bool supported = selected && selected->editable;
  if (!supported) selector.reason = Blocked();
  if (views.size() == 1) selector.reason += "\n" + Summary(views.front());
  for (auto &section : sheet.sections) {
    auto first = section.rows.end();
    for (auto it = section.rows.begin(); it != section.rows.end(); ++it) {
      auto &row = *it;
      const bool width = row.key == "dmx.footprint";
      if (!width && row.key != "dmx.universe" && row.key != "dmx.channel") continue;
      if (first == section.rows.end()) first = it;
      row.editable = !width && supported && !projection.protectedCount;
      row.value = wxString{};
      if (!supported) row.hint = row.reason = Blocked();
      else if (width ? selected->mixedWidth : selected->mixedAddress) row.hint = _("Mixed");
      else if (width && selected->width) row.value = std::int64_t(*selected->width);
      else if (!width && address)
        row.value = std::int64_t(row.key == "dmx.universe" ? address->universe : address->channel);
      else row.hint = width ? _("Unknown") : _("Unassigned");
      if (row.editable) row.reason = _("Press Enter to apply or Esc to cancel.");
    }
    if (first != section.rows.end()) { section.rows.insert(first, std::move(selector)); break; }
  }
}

bool BreakProperties::Select(const properties::Value &value) {
  auto *option = std::get_if<properties::ReferenceSelection>(&value);
  if (!option || !std::ranges::any_of(choices.choices, [&](const auto &c) { return c.id == option->id; }))
    return false;
  preferred = option->id;
  return true;
}

bool BreakProperties::Apply(ConfigManager &config, const sceneproperties::Projection &projection,
                            bool universe, const properties::Value &value) {
  const auto *choice = choices.Selected();
  if (!source || !choice || !choice->editable || projection.protectedCount ||
      config.GetSceneAccessIndex().Validate(projection.selection, false, false)) return false;
  const auto *step = std::get_if<properties::NumberStep>(&value);
  const auto *text = std::get_if<wxString>(&value);
  long number = step ? step->direction : 0;
  if (!step && (!text || (!text->empty() && !text->ToLong(&number)))) return false;
  if (number < -1 || number > std::numeric_limits<int>::max()) return false;
  auto &scene = config.GetScene();
  std::vector<dmx_patch::BreakEdit> edits;
  for (const auto &ref : projection.selection) {
    const auto &allocation = source->allocations.at(ref.uuid);
    Fixture component;
    if (auto pos = allocation.starts.find(choice->id); pos != allocation.starts.end())
      component.address = std::to_string(pos->second.universe) + "." + std::to_string(pos->second.channel);
    const auto next = patch::EditPrimaryPatchComponent(component, universe, static_cast<int>(number), step != nullptr);
    if (!next) return false;
    edits.push_back({ref.uuid, {{choice->id, *next}}});
  }
  auto batch = dmx_patch::StageBreaks(scene, *source, edits);
  if (!batch) {
    wxMessageBox(wxString::FromUTF8(batch.error), _("Edit DMX Patch"), wxOK | wxICON_WARNING);
    return false;
  }
  if (batch.changes.empty()) return true;
  const auto selection = position_selection::SelectionFrom(config);
  const MvrScene before = scene;
  GuiProjectMutationHost host(config);
  for (auto &change : batch.changes) {
    auto &fixture = scene.fixtures.at(change.fixtureUuid);
    fixture.dmxAddresses = std::move(change.addresses);
    fixture.address = std::move(change.primary);
  }
  host.CommitMutation(before, selection, "edit DMX break");
  return true;
}
} // namespace gui::patching
