// This file is part of Perastage. License: GPL-3.0-or-later.
#include "tables/table_presentation_settings.h"

#include <algorithm>
#include <cassert>
#include <unordered_set>

using namespace perastage::tables;

int main() {
  assert(Registry().size() == 10);
  for (const auto &schema : Registry()) {
    std::unordered_set<std::string_view> ids;
    const auto factory = FactoryPresets(schema);
    assert(factory[0].id == kDefaultPreset && factory[1].id == kAllPreset);
    for (const auto &preset : factory) {
      assert(ids.insert(preset.id).second);
      for (const auto id : preset.visible)
        assert(FindColumn(schema, id));
      const auto layout = FactoryLayout(schema, preset);
      assert(layout.size() == schema.columns.size());
      if (!preset.visible.empty()) {
        for (std::size_t i = 0; i < preset.visible.size(); ++i)
          assert(layout[i].visible && layout[i].id == preset.visible[i]);
        assert(std::ranges::count(layout, true, &ColumnSetting::visible) == preset.visible.size());
      }
    }
  }

  const auto &fixtures = GetSchema(Id::Fixtures);
  const auto &layers = GetSchema(Id::Layers);
  assert(FindColumn(layers, "layer.visible")->modelIndex == 0);
  assert(FindColumn(layers, "layer.color")->modelIndex == 2);
  assert(FindColumn(layers, "layer.editable")->modelIndex == 3);
  const ColumnLayout legacyLayers{{"layer.color", true, 66},
                                   {"layer.name", true, 125},
                                   {"layer.visible", false, {}}};
  const auto upgraded = NormalizeLayout(layers, legacyLayers);
  const auto newColumn = std::ranges::find(upgraded, "layer.editable", &ColumnSetting::id);
  assert(newColumn != upgraded.end() && newColumn->visible);
  assert(upgraded[0].id == "layer.active" && upgraded[0].visible);
  assert(upgraded[1].id == "layer.color" && upgraded[1].width == 66);
  assert(upgraded[3].id == "layer.visible" && !upgraded[3].visible);
  for (Id id : {Id::Classes, Id::Positions}) {
    const auto &schema = GetSchema(id);
    TablePresentation definitions;
    assert(ApplyPreset(schema, definitions, "essential"));
    assert(std::ranges::count(definitions.working, true, &ColumnSetting::visible) == 2);
    const std::string prefix = id == Id::Classes ? "class" : "position";
    assert(!SetColumnVisible(schema, definitions, prefix + ".name", false));
    assert(ApplyPreset(schema, definitions, kDefaultPreset));
    assert(definitions.working.at(0).id == prefix + ".visible");
    assert(definitions.working.at(1).id == prefix + ".editable");
    assert(ApplyPreset(schema, definitions, kAllPreset));
    assert(std::ranges::count(definitions.working, true, &ColumnSetting::visible) == 5);
    assert(SetColumnVisible(schema, definitions, prefix + ".editable", false));
    assert(std::ranges::count(definitions.working, true, &ColumnSetting::visible) == 4);
  }
  auto priorDefinitions = ReadPresentationSettings(R"({
    "version":1,"tables":{
      "classes":{"activePreset":"default","working":[
        {"id":"class.name","visible":true},
        {"id":"class.member_count","visible":true},
        {"id":"class.uuid","visible":false}
      ]},
      "positions":{"activePreset":"default","working":[
        {"id":"position.name","visible":true,"width":170},
        {"id":"position.member_count","visible":true},
        {"id":"position.uuid","visible":false},
        {"id":"position.visible","visible":true},
        {"id":"position.editable","visible":true}
      ]}
    }
  })");
  const auto &upgradedClasses = priorDefinitions.For(GetSchema(Id::Classes));
  assert(upgradedClasses.working.front().id == "class.visible");
  assert(upgradedClasses.working[1].id == "class.editable");
  const auto &customizedPositions = priorDefinitions.For(GetSchema(Id::Positions));
  assert(customizedPositions.working.front() == (ColumnSetting{"position.name", true, 170}));

  PresentationSettings settings;
  auto &table = settings.For(fixtures);
  auto &layer = settings.For(layers);
  assert(!SetColumnVisible(layers, layer, "layer.name", false));
  assert(ApplyPreset(fixtures, table, "patch"));
  assert(!HasWorkingChanges(fixtures, table));
  assert(SaveNamedPreset(fixtures, table, " Default ") == PresetNameResult::Reserved);
  assert(SaveNamedPreset(fixtures, table, " \t ") == PresetNameResult::Invalid);
  const std::vector<std::string> reserved{"Por defecto"};
  assert(SaveNamedPreset(fixtures, table, "por DEFECTO", {}, reserved) == PresetNameResult::Reserved);
  assert(SaveNamedPreset(fixtures, table, "  Éclairage 场景  ") == PresetNameResult::Accepted);
  const auto personalId = table.activePreset;
  assert(table.customPresets.front().name == "Éclairage 场景");
  assert(SaveNamedPreset(fixtures, table, "ÉCLAIRAGE 场景") == PresetNameResult::Duplicate);
  assert(SaveNamedPreset(fixtures, table, "Patch color", personalId) == PresetNameResult::Accepted);
  assert(table.activePreset == personalId);
  table.working.front().width = 234;
  assert(HasWorkingChanges(fixtures, table));
  assert(!table.customPresets.front().columns.front().width);
  assert(UpdateCustomPreset(table, personalId));
  assert(!HasWorkingChanges(fixtures, table));
  for (std::size_t i = 1; i < kCustomPresetLimit; ++i)
    assert(SaveNamedPreset(fixtures, table, "Show " + std::to_string(i)) == PresetNameResult::Accepted);
  assert(SaveNamedPreset(fixtures, table, "Sixth") == PresetNameResult::Limit);
  assert(DeleteCustomPreset(table, table.activePreset));
  assert(table.activePreset == kCustomWorking && table.working.front().width == 234);
  assert(ApplyPreset(fixtures, table, kDefaultPreset));
  assert(table.customPresets.size() == kCustomPresetLimit - 1);
  assert(table.working == NormalizeLayout(fixtures, {}));

  const auto snapshot = WritePresentationSettings(settings);
  assert(snapshot && ReadPresentationSettings(*snapshot).tables == settings.tables);
  auto unsupported = ReadPresentationSettings(R"({"version":2,"tables":{}})");
  assert(unsupported.readOnly && !WritePresentationSettings(unsupported));
  assert(ReadPresentationSettings(std::string(600000, 'x')).readOnly);
  assert(ReadPresentationSettings("malformed").tables.empty());

  auto loaded = ReadPresentationSettings(R"({
    "version":1,"tables":{
      "future_table":{"saved":42},
      "fixtures":{"activePreset":"missing","working":[
        {"id":"object.name","visible":true,"width":2000000000000},
        {"id":"object.name","visible":false},
        {"id":"future.field","visible":false,"width":73},
        {"id":"fixture.id","visible":false,"width":-1}
      ]}
    }
  })");
  auto &repaired = loaded.For(fixtures);
  assert(repaired.activePreset == kCustomWorking);
  assert(repaired.working.front() == (ColumnSetting{"object.name", true, 1200}));
  assert(repaired.working.back() == (ColumnSetting{"future.field", false, 73}));
  assert(repaired.working[1] == (ColumnSetting{"fixture.id", false, {}}));
  assert(std::ranges::count(repaired.working, true, &ColumnSetting::visible) == 1);
  assert(!SetColumnVisible(fixtures, repaired, "object.name", false));
  assert(WritePresentationSettings(loaded)->find("future_table") != std::string::npos);

  ColumnLayout hidden;
  for (const auto &column : fixtures.columns)
    hidden.push_back({column.id, false, 400});
  assert(NormalizeLayout(fixtures, hidden) == NormalizeLayout(fixtures, {}));
  auto unknown = fixtures;
  unknown.key = "future_schema";
  std::vector<Column> columns(fixtures.columns.begin(), fixtures.columns.end());
  auto extra = columns.back();
  extra.id = "future.column";
  extra.visible = false;
  columns.push_back(extra);
  unknown.columns = columns;
  const auto future = FactoryPresets(unknown);
  assert(future.size() == 2);
  assert(!FactoryLayout(unknown, future[0]).back().visible);
  assert(FactoryLayout(unknown, future[1]).back().visible);
}
