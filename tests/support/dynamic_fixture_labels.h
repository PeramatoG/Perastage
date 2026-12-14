// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "fixture_label_values.h"
#include "fixture_label_composition.h"
#include "fixture_label_style_serialization.h"
#include "runtime_storage.h"
#include "filesystem_path_utils.h"
#include "archive_entry_test_utils.h"
#include <cassert>
#include <chrono>
#include <iostream>

inline void CheckDynamicLabels(ConfigManager &cfg, const typography::FontPair &fonts) {
  using namespace fixture_labels;
  using namespace viewer2d;
  auto &scene = cfg.GetScene();
  Fixture fixture;
  fixture.uuid = "check";
  const auto value = [&](Field field) {
    return Value(field, fixture, scene, Units::WeightUnitSystem::Metric);
  };
  auto styles = ResolveEditableFieldStyles(cfg, {}, fixture.uuid, 0, fonts, &fixture);
  FixtureLabelOverrideMap all;
  for (const auto &d : registry) {
    const auto index = Index(d.field);
    assert(Find(d.key) == index && Describe(index).key == d.key);
    if (index < 3) continue;
    assert(!styles[index].visible && value(d.field).empty());
    if (index > 3) assert(styles[index].y < styles[index - 1].y);
    styles[index].visible = true;
    all[kLabelDefaultsKey].fieldStyles[0][index] = styles[index];
  }
  fixture.fixtureId = 7;
  fixture.fixtureIdText = "Q-α";
  fixture.identifierSource = MvrIdentifierSource{7, true};
  fixture.instanceName = "Key";
  fixture.typeName = "Spot";
  fixture.category = "Moving";
  fixture.address = "1.023";
  fixture.dmxAddresses = FixtureDmxAddresses{{{{}, "23"}, {"1", "523"}}};
  fixture.gdtfMode = "Standard";
  fixture.function = "Luz lateral";
  fixture.visualColorHex = "#AA0000";
  fixture.mvrFixtureColorHex = "#FF00AB";
  fixture.SetSourcePlanningPower(0);
  fixture.weightKg = 12;
  assert(value(Field::Id) == "ID: 7" && value(Field::CanonicalId) == "Q-α");
  assert(value(Field::Unit) == "0" && value(Field::Power) == "0 W");
  assert(value(Field::Weight).ends_with("kg"));
  assert(Value(Field::Weight, fixture, scene, Units::WeightUnitSystem::Imperial) != value(Field::Weight));
  assert(value(Field::Category) == "Moving" && value(Field::Type) == "Spot");
  assert(value(Field::Address) == "1.023" && value(Field::Mode) == "Standard");
  assert(value(Field::Color) == "#FF00AB" && value(Field::Function) == "Luz lateral");
  runtime_storage::TemporaryWorkspace workspace("fixture-label-profile");
  const auto path = workspace.Path() / "labels.gdtf";
  const std::string xml = R"(<GDTF DataVersion="1.2"><FixtureType Name="Spot"
    Manufacturer="Example" FixtureTypeID="00000000-0000-4000-8000-000000000001">
    <DMXModes><DMXMode Name="Standard"><DMXChannels>
    <DMXChannel Offset="1,2" Geometry="Head"/>
    </DMXChannels></DMXMode></DMXModes></FixtureType></GDTF>)";
  std::string diagnostic;
  assert(tests::archive::WriteStoredZipWithRawNames(path, {{"description.xml",xml}}, diagnostic));
  fixture.gdtfSpec = PathUtils::PathToUtf8(path);
  const auto resolved = ResolveLabelValues(cfg, fixture, styles);
  assert(resolved[Index(Field::Manufacturer)] == "Example");
  assert(resolved[Index(Field::Footprint)] == "2");
  // A second fixture using the same profile shares the resolved mode.
  auto sibling = fixture;
  sibling.uuid = "sibling";
  assert(ResolveLabelValues(cfg, sibling, styles)[Index(Field::Footprint)] == "2");
  fixture.gdtfMode = "Absent";
  assert(ResolveLabelValues(cfg, fixture, styles)[Index(Field::Footprint)].empty());
  fixture.gdtfMode = "Standard";
  auto replacement = xml;
  replacement.replace(replacement.find("Example"), 7, "Replacement");
  assert(tests::archive::WriteStoredZipWithRawNames(path, {{"description.xml", replacement}}, diagnostic));
  // No archive IO during a repaint within the same revision.
  assert(ResolveLabelValues(cfg, fixture, styles)[Index(Field::Manufacturer)] == "Example");
  cfg.MarkDirty();
  assert(ResolveLabelValues(cfg, fixture, styles)[Index(Field::Manufacturer)] == "Replacement");
  const Metadata metadata{"Manufacturer", 37};
  assert(Value(Field::Footprint, fixture, scene, Units::WeightUnitSystem::Metric, metadata) == "37");
  assert(Value(Field::Manufacturer, fixture, scene, Units::WeightUnitSystem::Metric, metadata) == "Manufacturer");
  scene.layers[fixture.layerUuid = "l"].name = "Layer A";
  scene.classes[fixture.classing = "c"].name = "Class A";
  scene.groupObjects[fixture.parentGroupUuid = "g"].name = "Immediate";
  scene.positions[fixture.position = "p"] = "Boom";
  scene.positions["p2"] = "Boom";
  fixture.positionName = "stale";
  assert(value(Field::Layer) == "Layer A" && value(Field::Class) == "Class A");
  assert(value(Field::Group) == "Immediate" && value(Field::Position) == "Boom");
  scene.sceneObjects[fixture.focus = "point"].name = "Target";
  assert(value(Field::Focus).empty());
  scene.sceneObjects.at("point").kind = SceneObjectKind::FocusPoint;
  assert(value(Field::Focus) == "Target");
  FixtureLabelCompositionCache cache;
  const auto text = [&] {
    std::string result;
    for (const auto &glyph : cache.Resolve(cfg, all, fixture, 0, {}, fonts).text)
      result += glyph.text;
    return result;
  };
  assert(text().find("Target") != std::string::npos);
  scene.sceneObjects.at("point").name = "Renamed";
  assert(text().find("Renamed") != std::string::npos);
  scene.sceneObjects.erase("point");
  assert(text().find("Renamed") == std::string::npos);
  fixture.function = "Backlight";
  assert(text().find("Backlight") != std::string::npos);
  scene.positions["p"] = "Balcony";
  assert(text().find("Balcony") != std::string::npos);
  auto &local = all[fixture.uuid].fieldStyles;
  local[0][Index(Field::Function)] = LabelFieldStyle{.visible = false};
  assert(text().find("Backlight") == std::string::npos);
  assert(!ResolveFieldStyle(cfg, all, fixture.uuid, 3, Index(Field::Position)).visible);
  nlohmann::json j;
  WriteFieldStyles(j, local);
  assert(j["presentation"]["version"] == 5);
  auto &row = j["presentation"]["fields"][0];
  assert(row["function"]["visible"] == false);
  row["future.test"] = {{"opaque", 23}};
  row["power"] = {{"sizeMetres", -1}};
  LabelFieldStyles restored;
  ReadFieldStyles(j, restored);
  nlohmann::json saved;
  WriteFieldStyles(saved, restored);
  assert(saved["presentation"]["fields"][0]["future.test"] == row["future.test"]);
  assert(!saved["presentation"]["fields"][0].contains("power"));
  scene.positions.erase("p");
  scene.positions.erase("p2");
  scene.layers.erase("l");
  scene.groupObjects.erase("g");
  scene.classes.erase("c");
}

inline void BenchmarkDynamicLabels(ConfigManager &cfg, const typography::FontPair &fonts) {
  using namespace fixture_labels;
  using namespace viewer2d;
  using Clock = std::chrono::steady_clock;
  FixtureLabelOverrideMap styles;
  for (auto field : {Field::Id, Field::Unit, Field::Address, Field::Function})
    styles[kLabelDefaultsKey].fieldStyles[0][Index(field)] = LabelFieldStyle{};
  styles[kLabelDefaultsKey].fieldStyles[0][0] = LabelFieldStyle{.visible = false};
  for (const int count : {100, 1000, 10000}) {
    FixtureLabelCompositionCache cache;
    std::vector<Fixture> fixtures(count);
    std::vector<const TextCommand *> entries;
    for (int i = 0; i < count; ++i) {
      auto &f = fixtures[i];
      f.uuid = std::to_string(i);
      f.unitNumber = f.fixtureId = i+1;
      f.function = "Key";
      f.address = "1.01";
    }
    const auto start = Clock::now();
    for (const auto &f : fixtures)
      entries.push_back(cache.Resolve(cfg, styles, f, 0, {}, fonts).text.data());
    const auto warm = Clock::now();
    int reused = 0;
    for (int i = 0; i < count; ++i)
      reused += entries[i] == cache.Resolve(cfg, styles, fixtures[i], 0, {}, fonts).text.data();
    const auto end = Clock::now();
    assert(reused == count);
    using Milliseconds = std::chrono::duration<double, std::milli>;
    std::cout << count << " fixtures, cold " << Milliseconds(warm-start).count()
              << " ms, warm " << Milliseconds(end-warm).count() << " ms, reused " << reused << '\n';
  }
}
