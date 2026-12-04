#pragma once

#include "scene_grouping.h"
#include "mvrscene.h"
#include "truss_attachment_candidates.h"
#include "truss_attachment_paths.h"
#include "truss_screen_snap.h"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace magnet_snap {

constexpr float kDefaultSnapDistanceMm = 250.0f;
constexpr const char *kMagnetEnabledConfigKey = "viewport_magnet_enabled";
constexpr const char *kShowAnchorReferencesConfigKey =
    "viewport_magnet_show_anchor_references";

enum class ObjectType { Fixture, Truss, TrussGroup, SceneObject };
enum class SnapKind { None, TrussToTruss, FixtureToTruss, SceneObjectToObject };

struct SnapSource {
  ObjectType type = ObjectType::SceneObject;
  std::string uuid;
};

// Holds world-space fixture attachment paths for one interaction.
class FixtureTargetCache {
public:
  const std::vector<truss_attachment_paths::Path> &
  Resolve(const MvrScene &scene, const std::string &uuid, const Truss &truss,
          truss_attachment_paths::Resolver &resolver, std::size_t renderRevision);
  void Clear();

private:
  struct Entry {
    Matrix transform;
    std::vector<truss_attachment_paths::Path> paths;
  };

  const MvrScene *m_scene = nullptr;
  const truss_attachment_paths::Resolver *m_resolver = nullptr;
  std::size_t m_renderRevision = 0;
  std::unordered_map<std::string, Entry> m_entries;
};

struct SnapSettings {
  float thresholdMm = kDefaultSnapDistanceMm;
  std::array<float, 3> axisWeights{1.0f, 1.0f, 1.0f};
  truss_attachment::CandidateResolver *candidateResolver = nullptr;
  truss_attachment_paths::Resolver *pathResolver = nullptr;
  FixtureTargetCache *fixtureTargetCache = nullptr;
  std::size_t renderRevision = 0;
  std::function<bool(MvrNodeType, const std::string &)> canAttachTo;
  std::optional<truss_screen_snap::ProjectionSnapshot> trussProjection;
  double trussScreenApertureLogicalPx =
      truss_screen_snap::kDefaultTrussScreenSnapApertureLogicalPx;
  std::optional<truss_screen_snap::ProjectionSnapshot> fixturePathProjection;
  double fixturePathScreenApertureLogicalPx =
      truss_screen_snap::kDefaultFixturePathScreenSnapApertureLogicalPx;
};

struct SnapResult {
  bool snapped = false;
  SnapKind kind = SnapKind::None;
  std::string sourceUuid;
  std::string targetUuid;
  ObjectType sourceType = ObjectType::SceneObject;
  ObjectType targetType = ObjectType::SceneObject;
  std::array<float, 3> translationDeltaMm{0.0f, 0.0f, 0.0f};
  bool needsGrouping = false;
  std::string sourceCandidateId;
  std::string targetCandidateId;
  std::string sourceMemberTrussUuid;
  std::string targetMemberTrussUuid;
  std::string targetAttachmentPathId;
  float targetAttachmentPathParameter = 0.0f;
  truss_attachment_paths::Provenance targetAttachmentProvenance =
      truss_attachment_paths::Provenance::ApproximateBoundsFallback;
  float targetAttachmentConfidence = 0.0f;
};

struct AnchorReference {
  std::array<float, 3> positionMm{0.0f, 0.0f, 0.0f};
  std::optional<std::array<float, 3>> direction;
  std::string attachmentPathId;
};

// Represents one continuous fixture attachment polyline for viewer overlays.
struct AttachmentPathReference {
  std::string attachmentPathId;
  std::vector<std::array<float, 3>> worldPointsMm;
};

// Builds deterministic exterior or conservative aggregate group candidates.
std::vector<truss_attachment::Candidate>
BuildTrussGroupCandidates(const MvrScene &scene, const std::string &groupUuid);

// Builds compatible connector or fixture-path references for an active source.
std::vector<AnchorReference>
BuildAnchorReferences(const MvrScene &scene, const SnapSource &source,
                      truss_attachment::CandidateResolver &resolver,
                      truss_attachment_paths::Resolver *pathResolver = nullptr);

// Resolves the same continuous fixture paths used by fixture snapping.
std::vector<AttachmentPathReference> BuildFixtureAttachmentPathReferences(
    const MvrScene &scene,
    truss_attachment_paths::Resolver *pathResolver = nullptr,
    FixtureTargetCache *cache = nullptr, std::size_t renderRevision = 0,
    const std::function<bool(const std::string &)> &includesTruss = {});

// Converts resolved attachment paths into viewer guidance references.
std::vector<AttachmentPathReference> BuildFixtureAttachmentPathReferences(
    const std::vector<truss_attachment_paths::Path> &paths);

// Finds the best non-destructive Magnet snap candidate for the source object.
std::optional<SnapResult> FindSnap(const MvrScene &scene,
                                   const SnapSource &source,
                                   const SnapSettings &settings = {});

scene_grouping::SceneTransformTarget ResolveSnapTransformTarget(
    const MvrScene &scene, const SnapResult &result,
    const scene_grouping::InteractiveTransformPolicy &policy);

// Applies a translation-only snap result through scene_grouping transform
// helpers.
bool ApplySnapTransform(
    MvrScene &scene, const SnapResult &result,
    const scene_grouping::InteractiveTransformPolicy &policy = {});

bool CanCommitSnap(const MvrScene &scene, const SnapResult &result,
                   const std::function<bool(MvrNodeType, const std::string &)> &canAttach);

// Creates or extends official MVR GroupObjects after a committed snap.
bool ApplyCommittedSnapGrouping(
    MvrScene &scene, const SnapResult &result,
    const std::function<bool(MvrNodeType, const std::string &)> &canAttach = {});

std::optional<scene_grouping::SceneTransformTarget> SnapDetachTarget(const SnapResult &result);

// Removes the snapped source from its direct GroupObject when it is detached.
bool DetachSnapSourceFromGroup(MvrScene &scene, const SnapResult &result);

} // namespace magnet_snap
