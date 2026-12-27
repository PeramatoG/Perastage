// This file is part of Perastage. License: GPL-3.0-or-later.
#include "dimensions/DimensionComposition.h"
#include "dimensions/DimensionDocument.h"
#include "dimensions/DimensionGesture.h"
#include "dimensions/DimensionEdits.h"
#include "layouts/PhysicalViewport.h"

#include "units/geometry_display.h"
#include <cassert>
#include <limits>

using namespace dimensions;

int main() {
  using ::Units::DistanceUnitSystem;
  for (auto units : {DistanceUnitSystem::Metric, DistanceUnitSystem::Imperial}) {
    assert(::Units::GeometryDecimals(units) == (units == DistanceUnitSystem::Metric ? 3 : 4));
    for (double mm : {-1234.56, -0.3, 0.1, 0.51, 1234.56789}) {
      auto displayed = ::Units::GeometryDisplay(::Units::DistanceMillimetersToDisplay(mm, units), units);
      assert(std::abs(::Units::DistanceDisplayToMillimeters(displayed, units) - std::round(mm)) < 1e-8);
    }
  }
  LinearDimension d;
  d.id = "d1170eee-b95e-43c6-bc03-234521628b2d";
  d.first = {-1, -2, -3};
  d.second = {2, 2, 9};
  const std::array expected{3.0, 4.0, 5.0, 3.0, 12.0, std::sqrt(153.0),
                            4.0, 12.0, std::sqrt(160.0)};
  for (int p = 0; p < 3; ++p) {
    d.plane = static_cast<Plane>(p);
    for (int k = 0; k < 3; ++k) {
      d.kind = static_cast<Kind>(k);
      const auto m = Measure(d);
      assert(m && std::abs(m->metres - expected[p * 3 + k]) < 1e-10);
      auto reverse = d;
      std::swap(reverse.first, reverse.second);
      assert(Measure(reverse)->lineFirst == m->lineSecond);
      auto edited = reverse;
      const auto original = edited;
      const auto axes = Axes(d.plane);
      assert(SetDistance(edited, m->metres * 2));
      assert(edited.first == original.first && edited.second[axes.normal] == original.second[axes.normal]);
      for (const int axis : {axes.horizontal, axes.vertical}) {
        const double delta = original.second[axis] - original.first[axis];
        const bool changed = (d.kind != Kind::Vertical && axis == axes.horizontal) ||
                             (d.kind != Kind::Horizontal && axis == axes.vertical);
        assert(std::abs(edited.second[axis] - original.first[axis] - (changed ? 2 : 1) * delta) < 1e-10);
      }
      assert(std::abs(Measure(edited)->metres - m->metres * 2) < 1e-10);
      const auto valid = edited;
      assert(!SetDistance(edited, 0) && !SetDistance(edited, std::numeric_limits<double>::infinity()));
      assert(edited == valid);
      reverse.offset = -2.0;
      assert(Measure(reverse)->metres == m->metres);
    }
  }
  assert(Project({3, 4, 12}, Plane::YZ) == Point({-4, 12}));
  assert(AtDepth({-4, 12}, Plane::YZ, 3) == World({3, 4, 12}));
  d.kind = Kind::Horizontal;
  d.plane = Plane::XY;
  d.first = {0, 0, 0};
  d.second = {5, 0, 0};
  const auto paper = layouts::ResolvePhysicalViewport({50, 0, 0}, 300, 300);
  const auto metric = Format(5, dimensions::Units::Metric, 1, ::Units::DistanceUnitSystem::Imperial);
  assert(metric == "5.0 m");
  assert(Format(5, dimensions::Units::Project, 3, ::Units::DistanceUnitSystem::Imperial) == "16.404 ft");
  const auto plan = Compose(d, *Measure(d), paper.pointsPerMeter, metric);
  const auto a = plan.segments[0].first, b = plan.segments[0].second;
  assert(std::abs((b[0] - a[0]) * paper.pointsPerMeter * 25.4 / 72 - 100) < 1e-9);
  auto vertical = d;
  vertical.kind = Kind::Vertical;
  vertical.second = {0, 5, 0};
  const auto verticalPlan = Compose(vertical, *Measure(vertical), paper.pointsPerMeter, metric);
  assert(verticalPlan.segments.front().first[0] - verticalPlan.textAnchor[0] >
         verticalPlan.textHalfExtent[0]);
  Gesture gesture;
  gesture.Begin(Kind::Horizontal, Plane::XY, {0, 0, 0});
  assert(!gesture.SetSecondPoint({0, 0, 5}));
  assert(!gesture.Confirm());
  assert(gesture.SetSecondPoint({5, 0, 0}));
  gesture.PreviewAt({2, -3, 0});
  assert(gesture.Draft().offset == -3);
  const auto confirmed = gesture.Confirm();
  assert(confirmed && Measure(*confirmed)->metres == 5);
  assert(!gesture.Confirm());
  gesture.Begin(Kind::Aligned, Plane::XY, {0, 0, 0});
  gesture.Cancel();
  assert(!gesture.SetSecondPoint({5, 0, 0}) && !gesture.Confirm());
  Document doc;
  doc.records.push_back(d);
  doc.retained.push_back({{"id", "unsupported"}, {"vendorData", 42}});
  const auto copy = Read(Write(doc));
  assert(copy.records == doc.records && copy.retained == doc.retained);
  auto legacy = nlohmann::json::parse(Write(doc));
  legacy["version"] = 1;
  legacy["vendorDocument"] = {{"name", "future data"}};
  legacy["records"][0]["futureField"] = {1, 2, 3};
  for (const auto *key : {"layerUuid", "name", "font", "textAlignment"}) legacy["records"][0].erase(key);
  auto migrated = Read(legacy.dump());
  assert(migrated.records == doc.records);
  migrated.records.front().name = "Cota lateral";
  migrated.records.front().textAlignment = TextAlignment::End;
  migrated.records.front().font = "system:Test";
  migrated.records.front().layerUuid = "stable-layer-uuid";
  const auto upgraded = nlohmann::json::parse(Write(migrated));
  assert(upgraded["version"] == 2 && upgraded["vendorDocument"] == legacy["vendorDocument"]);
  assert(upgraded["records"][0]["futureField"] == legacy["records"][0]["futureField"]);
  assert(Read(upgraded.dump()).records == migrated.records);
  assert(!Read("{\"version\":3,\"records\":[]}").supported);
  auto batch = migrated;
  auto other = batch.records.front();
  other.id = "second";
  batch.records.push_back(other);
  const std::array ids{batch.records.front().id, other.id};
  const auto beforeBatch = batch.records;
  const auto edit = [](auto &record) { return SetDistance(record, 8); };
  assert(!EditRecords(batch, ids, edit, [&](const auto &record) { return record.id != other.id; }));
  assert(batch.records == beforeBatch);
  assert(EditRecords(batch, ids, edit, [](const auto &) { return true; }));
  assert(std::ranges::all_of(batch.records, [](const auto &record) { return Measure(record)->metres == 8; }));
  const auto imperialDistance = ::Units::DistanceDisplayToMillimeters(
      10.0, ::Units::DistanceUnitSystem::Imperial) / 1000.0;
  assert(EditRecords(batch, ids, [&](auto &record) { return SetDistance(record, imperialDistance); },
                     [](const auto &) { return true; }));
  assert(std::ranges::all_of(batch.records, [](const auto &record) {
    return std::abs(Measure(record)->metres - 3.048) < 1e-10;
  }));
  assert(EditRecords(batch, ids, [](auto &record) {
    record.second[2] = 15;
    return true;
  }, [](const auto &) { return true; }));
  assert(std::ranges::all_of(batch.records, [](const auto &record) {
    return record.second[2] == 15 && std::abs(Measure(record)->metres - 3.048) < 1e-10;
  }));
  d.second = {0, 0, 12};
  assert(!Valid(d));
  d.second[0] = std::numeric_limits<double>::infinity();
  assert(!Valid(d));
  doc.records.clear();
  for (int i = 0; i < 2500; ++i) {
    auto entry = copy.records.front();
    entry.id = std::to_string(i);
    doc.records.push_back(std::move(entry));
  }
  assert(Read(Write(doc)).records == doc.records);
}
