#include "organization/continuous_placement_scene.h"
#include "continuous_placement_state.h"
#include "../core/organization/placement_coordinates.h"
#include "mvrscene.h"
#include "uuidutils.h"

#include <cassert>
#include <cstdint>
#include <limits>

// Verifies cloning and removal for every supported continuous placement type.
int main() {
  using namespace continuous_placement;
  using System = Units::DistanceUnitSystem;
  assert((ParseCoordinates("-6, 3, 12", System::Metric) == Coordinates{-6, 3, 12}));
  assert((ParseCoordinates("-,5; +2,5; 0", System::Metric) == Coordinates{-.5f, 2.5f, 0}));
  assert((ParseCoordinates(".5, -10, 0", System::Imperial) == Coordinates{.1524f, -3.048f, 0}));
  for (auto text : {"", "1,2", "1,,2", "1,2,3,4", "1,2;3", "nan,2,3", "1,2,inf",
                    "1e9,2,3", "1,2,3x", "1,2,+-3", "10000001,0,0"})
    assert(!ParseCoordinates(text, System::Metric));
  assert(ResolveEntry(true, false, true) == EntryAction::Clear);
  assert(ResolveEntry(true, true, false) == EntryAction::Cancel);
  assert(ResolveEntry(false, false, false) == EntryAction::Correct);
  assert(ResolveEntry(false, false, true) == EntryAction::Confirm);
  // A camera revision must force absolute re-alignment without retaining a
  // temporary snap preview or adding a stale pointer delta.
  continuous_placement::ViewRevisionState viewState;
  assert(viewState.NeedsAlignment());
  viewState.CompleteAlignmentAttempt(false);
  assert(viewState.NeedsAlignment());
  float rawPosition = 4.0f;
  float displayedPosition = rawPosition + 1.5f;
  viewState.CompleteAlignmentAttempt(true);
  assert(!viewState.NeedsAlignment());
  viewState.Invalidate();
  viewState.Invalidate();
  assert(viewState.NeedsAlignment());
  viewState.CompleteAlignmentAttempt(false);
  assert(viewState.NeedsAlignment());
  viewState.CompleteAlignmentAttempt(true);
  assert(!viewState.NeedsAlignment());
  for (float pointerWorld : {8.0f, 6.0f, 9.5f}) {
    viewState.Invalidate();
    assert(viewState.NeedsAlignment());
    displayedPosition = rawPosition;
    const auto delta = continuous_placement::AbsoluteAlignmentDelta(
        {pointerWorld, 0.0f, 0.0f}, {rawPosition, 0.0f, 0.0f});
    rawPosition += delta[0];
    displayedPosition = rawPosition + 1.5f;
    viewState.MarkAligned();
    assert(!viewState.NeedsAlignment());
    assert(displayedPosition == pointerWorld + 1.5f);
  }

  continuous_placement::ViewRevisionState rollover(
      std::numeric_limits<std::uint64_t>::max());
  rollover.MarkAligned();
  rollover.Invalidate();
  assert(rollover.Revision() == 1);
  assert(rollover.NeedsAlignment());

  // Removing a preview component along the camera direction recovers the same
  // raw projection-plane point through repeated view changes without drift.
  const std::array<float, 3> rawAnchor{2.0f, 3.0f, 4.0f};
  const std::array<float, 3> previewMm{250.0f, -500.0f, 750.0f};
  std::array<float, 3> displayedAnchor{rawAnchor[0] + previewMm[0] / 1000.0f,
                                       rawAnchor[1] + previewMm[1] / 1000.0f,
                                       rawAnchor[2] + previewMm[2] / 1000.0f};
  for (int viewChange = 0; viewChange < 20; ++viewChange) {
    const auto recovered =
        continuous_placement::RawAnchorFromPreview(displayedAnchor, previewMm);
    assert(recovered == rawAnchor);
    displayedAnchor = {recovered[0] + previewMm[0] / 1000.0f,
                       recovered[1] + previewMm[1] / 1000.0f,
                       recovered[2] + previewMm[2] / 1000.0f};
  }

  MvrScene scene;

  Fixture fixture;
  fixture.uuid = "fixture-1";
  fixture.fixtureId = 7;
  fixture.transform.o = {1000.0f, 2000.0f, 3000.0f};
  scene.fixtures[fixture.uuid] = fixture;

  Truss truss;
  truss.uuid = "truss-1";
  truss.transform.o = {4000.0f, 5000.0f, 6000.0f};
  scene.trusses[truss.uuid] = truss;

  Support support;
  support.uuid = "support-1";
  support.capacityKg = 500.0f;
  support.transform.o = {2500.0f, 3500.0f, 4500.0f};
  scene.supports[support.uuid] = support;

  SceneObject object;
  object.uuid = "object-1";
  object.transform.o = {7000.0f, 8000.0f, 9000.0f};
  scene.sceneObjects[object.uuid] = object;

  const auto fixtureClone = continuous_placement::CloneElement(
      scene, ContinuousPlacementType::Fixture, "fixture-1");
  const auto trussClone = continuous_placement::CloneElement(
      scene, ContinuousPlacementType::Truss, "truss-1");
  const auto supportClone = continuous_placement::CloneElement(
      scene, ContinuousPlacementType::Support, "support-1");
  const auto objectClone = continuous_placement::CloneElement(
      scene, ContinuousPlacementType::SceneObject, "object-1");
  for (const auto &clone : {fixtureClone, trussClone, supportClone, objectClone})
    assert(CanonicalizeUuid(clone) == clone && !clone.empty());
  assert(scene.fixtures.at(fixtureClone).fixtureId == 8);
  assert(scene.supports.at(supportClone).capacityKg == 500.0f);

  // A confirmed snapped source remains snapped while its next clone starts
  // from the raw pointer anchor rather than inheriting the old preview.
  for (const auto type :
       {ContinuousPlacementType::Fixture, ContinuousPlacementType::Truss,
        ContinuousPlacementType::Support,
        ContinuousPlacementType::SceneObject}) {
    const std::string source =
        type == ContinuousPlacementType::Fixture ? "fixture-1"
        : type == ContinuousPlacementType::Truss ? "truss-1"
        : type == ContinuousPlacementType::Support ? "support-1"
                                                   : "object-1";
    const auto snapped =
        continuous_placement::PositionMeters(scene, type, source);
    const std::array<float, 3> preview{0.25f, -0.5f, 0.75f};
    const std::array<float, 3> raw{snapped[0] - preview[0],
                                   snapped[1] - preview[1],
                                   snapped[2] - preview[2]};
    const auto clone = continuous_placement::CloneElement(scene, type, source);
    assert(!clone.empty());
    continuous_placement::SetPositionMeters(scene, type, clone, raw);
    assert(continuous_placement::PositionMeters(scene, type, source) ==
           snapped);
    assert(continuous_placement::PositionMeters(scene, type, clone) == raw);
  }

  assert(continuous_placement::PositionMeters(
             scene, ContinuousPlacementType::Fixture, "fixture-1") ==
         (std::array<float, 3>{1.0f, 2.0f, 3.0f}));
  assert(continuous_placement::PositionMeters(
             scene, ContinuousPlacementType::Truss, "truss-1") ==
         (std::array<float, 3>{4.0f, 5.0f, 6.0f}));
  assert(continuous_placement::PositionMeters(
             scene, ContinuousPlacementType::Support, "support-1") ==
         (std::array<float, 3>{2.5f, 3.5f, 4.5f}));
  assert(continuous_placement::PositionMeters(
             scene, ContinuousPlacementType::SceneObject, "object-1") ==
         (std::array<float, 3>{7.0f, 8.0f, 9.0f}));

  continuous_placement::EraseElement(scene, ContinuousPlacementType::Fixture,
                                     fixtureClone);
  continuous_placement::EraseElement(scene, ContinuousPlacementType::Truss,
                                     trussClone);
  continuous_placement::EraseElement(scene, ContinuousPlacementType::Support,
                                     supportClone);
  continuous_placement::EraseElement(
      scene, ContinuousPlacementType::SceneObject, objectClone);
  assert(!continuous_placement::Contains(
      scene, ContinuousPlacementType::Fixture, fixtureClone));
  assert(!continuous_placement::Contains(scene, ContinuousPlacementType::Truss,
                                         trussClone));
  assert(!continuous_placement::Contains(scene, ContinuousPlacementType::Support,
                                         supportClone));
  assert(!continuous_placement::Contains(
      scene, ContinuousPlacementType::SceneObject, objectClone));
  const auto groupId = GenerateUuid();
  const auto owner = GenerateUuid();
  scene.layers.emplace(owner, Layer{owner, "Group layer", {}, {}});
  GroupObject group;
  group.uuid = groupId;
  group.layerUuid = owner;
  group.transform.o = {200.0f, 450.0f, -300.0f};
  group.children.push_back({MvrNodeType::Fixture, "fixture-1"});
  scene.groupObjects.emplace(groupId, group);

  auto &groupedSource = scene.fixtures.at("fixture-1");
  groupedSource.parentGroupUuid = groupId;
  const auto newest = continuous_placement::CloneElement(
      scene, ContinuousPlacementType::Fixture, groupedSource.uuid);
  assert(!newest.empty() && IsValidUuid(newest));
  assert(scene.fixtures.at(newest).layerUuid == owner);
  assert(scene.fixtures.at(newest).parentGroupUuid == groupId);
  assert(scene.groupObjects.at(groupId).children.size() == 2);
  continuous_placement::SetPositionMeters(
      scene, ContinuousPlacementType::Fixture, newest, {2.0f, 3.0f, 4.0f});
  assert(scene.fixtures.at(newest).localTransform.o ==
         (std::array<float, 3>{1800.0f, 2550.0f, 4300.0f}));
  continuous_placement::EraseElement(scene, ContinuousPlacementType::Fixture, newest);
  assert(scene.groupObjects.at(groupId).children.size() == 1);
  assert(scene.fixtures.at("fixture-1").parentGroupUuid == groupId);

}
