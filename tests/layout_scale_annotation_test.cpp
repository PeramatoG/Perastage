// This file is part of Perastage. License: GPL-3.0-or-later.
#include "LayoutDocumentEdit.h"

#include <cassert>
#include <limits>

using namespace layouts;

int main() {
  LayoutDefinition page;
  page.name = "Scale annotations";
  Layout2DViewDefinition a;
  a.id = 1;
  a.scaleMode = ViewportScaleMode::Fixed;
  a.physicalScale = PhysicalViewport{50, 0, 0};
  SetViewportFrame(a, {12.25, 16.75, 204.125, 100.25});
  auto b = a;
  b.id = 2;
  b.physicalScale->denominator = 100;
  page.view2dViews = {a, b};
  LayoutScaleAnnotation annotation;
  annotation.id = 1;
  annotation.source.id = a.id;
  annotation.presentation = ScalePresentation::Both;
  annotation.prefix = "Plan";
  annotation.x = 24.5;
  annotation.y = 36.75;
  page.scaleAnnotations = {annotation};

  for (const auto denominator : {25., 50., 100., 200., 500., 73.25}) {
    for (const auto orientation : {0, 1, 2}) {
      auto &source = page.view2dViews.front();
      source.physicalScale = PhysicalViewport{denominator, 600, 300};
      source.camera.view = orientation;
      const auto mapping = ResolveScaleAnnotation(page, annotation);
      const auto expected = annotation.distanceMeters * 1000 / denominator * 72 / 25.4;
      assert(mapping.status == ScaleStatus::Resolved && std::abs(mapping.length - expected) < 1e-10);
      const auto metric = ComposeScaleAnnotation(annotation, mapping, Units::DistanceUnitSystem::Metric);
      const auto imperial = ComposeScaleAnnotation(annotation, mapping, Units::DistanceUnitSystem::Imperial);
      assert(metric.rectangles[0].width * annotation.subdivisions == imperial.rectangles[0].width * annotation.subdivisions);
      assert(metric.texts.front().value == "Plan 1:" + ScaleNumber(denominator));
      assert(metric.texts.back().value == "5 m" && imperial.texts.back().value.ends_with(" ft"));
      assert(std::abs(metric.texts.back().x - metric.texts[1].x - expected) < 1e-10);
      for (int tick = 0; tick < annotation.subdivisions; ++tick) {
        const auto firstTick = metric.texts[1].x;
        assert(std::abs(metric.texts[tick + 1].x - firstTick - tick * expected / annotation.subdivisions) < 1e-10);
      }
      source.physicalScale->centerX = -4593;
      source.camera.offsetPixelsX = 77;
      source.camera.zoom = 12;
      SetViewportFrame(source, {34.875, 102, 683.625, 722.5});
      assert(ResolveScaleAnnotation(page, annotation).length == mapping.length);
    }
  }

  auto fractional = annotation;
  fractional.subdivisions = 3;
  const auto fractionalMapping = ResolveScaleAnnotation(page, fractional);
  const auto fractionalBar = ComposeScaleAnnotation(
      fractional, fractionalMapping, Units::DistanceUnitSystem::Metric);
  assert(fractionalBar.texts[2].value == "1.67");
  assert(fractionalBar.texts[3].value == "3.33");
  assert(fractionalBar.texts.back().value == "5 m");
  assert(ScaleNumber(-0.001, 2) == "0");
  fractional.twoSided = true;
  const auto symmetric = ComposeScaleAnnotation(
      fractional, fractionalMapping, Units::DistanceUnitSystem::Metric);
  assert(symmetric.texts.size() == 6);
  assert(symmetric.texts[1].value == "-2.5");
  assert(symmetric.texts[3].value == "0");
  assert(symmetric.texts.back().value == "2.5 m");
  assert(symmetric.texts.back().x == fractionalBar.texts.back().x);
  for (const bool vertical : {false, true}) {
    for (const bool above : {false, true}) {
      fractional.verticalBar = vertical;
      fractional.labelsAbove = above;
      const auto plan = ComposeScaleAnnotation(
          fractional, fractionalMapping, Units::DistanceUnitSystem::Metric);
      if (vertical) {
        assert(std::abs(plan.texts[1].baseline - plan.texts.back().baseline -
                        fractionalMapping.length) < 1e-10);
        assert(plan.rectangles.front().width == fractional.barHeight);
        assert(std::abs(plan.rectangles.front().height * 4 - fractionalMapping.length) < 1e-10);
        assert(plan.texts[1].alignEnd == above);
        assert((plan.texts[1].x < plan.rectangles.front().x) == above);
      } else {
        assert((plan.texts[1].baseline < plan.rectangles.front().y) == above);
        assert(!plan.texts[1].alignEnd);
      }
    }
  }

  auto &source = page.view2dViews.front();
  source.scaleMode = ViewportScaleMode::Free;
  SetViewportFrame(source, {5, 6, 496, 248});
  source.camera.viewportWidth = 496;
  source.camera.viewportHeight = 248;
  source.camera.zoom = static_cast<float>(1000 * print::kPointsPerMillimeter / (124 * 25));
  auto mapping = ResolveScaleAnnotation(page, annotation);
  assert(mapping.status == ScaleStatus::Resolved);
  assert(FormatScaleDenominator(mapping.denominator) == "124");
  assert(std::abs(mapping.length / print::kPointsPerMillimeter - 5000.0 / 124) < 0.00001);
  source.camera.offsetPixelsX += 250;
  assert(ResolveScaleAnnotation(page, annotation).length == mapping.length);
  source.camera.zoom *= 2;
  assert(FormatScaleDenominator(ResolveScaleAnnotation(page, annotation).denominator) == "62");
  SetViewportFrame(source, {5, 6, 248, 124});
  assert(ResolveScaleAnnotation(page, annotation).length == mapping.length);
  source.camera.viewportWidth = source.camera.viewportHeight = 0;
  assert(FormatScaleDenominator(ResolveScaleAnnotation(page, annotation).denominator) == "62");
  assert(FormatScaleDenominator(124.5) == "124.5");
  source.scaleMode = ViewportScaleMode::Fixed;
  source.physicalScale->denominator = std::numeric_limits<double>::quiet_NaN();
  assert(ResolveScaleAnnotation(page, annotation).status == ScaleStatus::InvalidScale);
  source.physicalScale->denominator = 50;
  assert(ResolveScaleAnnotation(page, annotation).status == ScaleStatus::Resolved);
  auto other = annotation;
  other.source.id = b.id;
  assert(ResolveScaleAnnotation(page, other).length * 2 == ResolveScaleAnnotation(page, annotation).length);
  for (const auto invalid : {0., -7., 1e8, std::numeric_limits<double>::infinity()}) {
    other.distanceMeters = invalid;
    assert(ResolveScaleAnnotation(page, other).status == ScaleStatus::InvalidScale);
  }

  const LayoutElementRef ref{LayoutElementKind::ScaleAnnotation, annotation.id};
  auto moved = TranslateElements(page, {ref, annotation.source}, 12.125, -2.25);
  assert(moved.scaleAnnotations.front().x == annotation.x + 12.125);
  assert(ResolveElementFrame(moved, ref).width == ResolveElementFrame(page, ref).width);
  auto frame = ResolveElementFrame(page, ref);
  frame.width *= 2;
  bool rejected = false;
  try { SetElementFrame(page, ref, frame); } catch (const std::invalid_argument &) { rejected = true; }
  assert(rejected);
  auto deleted = DeleteElements(page, {annotation.source});
  assert(deleted.scaleAnnotations.front() == annotation);
  assert(ResolveScaleAnnotation(deleted, annotation).status == ScaleStatus::MissingViewport);
  assert(ResolveScaleAnnotation(page, annotation).status == ScaleStatus::Resolved);
  assert(DefaultScaleDistance(120, ResolveScaleViewport(a).pointsPerMeter,
                              Units::DistanceUnitSystem::Metric) == 2);
}
