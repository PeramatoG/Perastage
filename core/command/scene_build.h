#pragma once
#include "command/command_execution.h"
#include "mvrscene.h"
#include "organization/scene_access.h"
#include "organization/scene_organization.h"

namespace perastage::command::build {
using query::OrganizationKind;
using query::OrganizationReference;
using scene_identity::ObjectKind;
using scene_identity::ObjectReference;

struct Failure {
  std::string code;
};
inline void Require(bool valid, const char *reason) {
  if (!valid)
    throw Failure{reason};
}

struct Asset {
  std::string id, source, filename, rid, manufacturer, model, digest;
  std::vector<std::string> aliases;
  std::string defaultMode;
  struct Mode {
    std::string name;
    int footprint;
    bool unsupportedBreaks;
  };
  std::vector<Mode> modes;
  Fixture fixture;
  Truss stock;
  std::shared_ptr<void> lease;
  std::function<bool()> verify;
};

struct Input {
  std::string operation, kind, uuid, name, layer, classId, position, mode;
  std::vector<ObjectReference> targets;
  std::vector<std::string> names;
  std::optional<std::vector<std::string>> functions;
  std::vector<Matrix> poses;
  std::optional<std::vector<int64_t>> ids;
  float length = 0, diameter = 0, width = 0, height = 0, depth = 100;
  std::optional<float> wall;
  std::vector<Asset> assets;
};

struct Plan {
  MvrScene scene;
  bool changed = false;
  std::string definition;
  std::vector<ObjectReference> affected;
  std::vector<std::string> warnings;
  struct Piece {
    float offset, length;
    bool residual;
    std::string asset;
  };
  std::vector<Piece> segments;
  float span = 0;
  bool generic = false;
};

template <class Scene, class Visitor>
void Visit(Scene &scene, const ObjectReference &ref, Visitor visit) {
  auto find = [&](auto &items) {
    auto it = items.find(ref.uuid);
    Require(it != items.end() && it->second.uuid == ref.uuid, "missing_target");
    visit(it->second);
  };
  switch (ref.kind) {
  case ObjectKind::Fixture:
    return find(scene.fixtures);
  case ObjectKind::Truss:
    return find(scene.trusses);
  case ObjectKind::Support:
    return find(scene.supports);
  case ObjectKind::SceneObject:
    return find(scene.sceneObjects);
  case ObjectKind::Group:
    return find(scene.groupObjects);
  }
  throw Failure{"invalid_kind"};
}

void CheckScope(const MvrScene &, const scene_access::Flags &, OrganizationReference);
void Organize(Plan &, const Input &, const scene_access::Flags &, const scene_access::Index &);
Plan Prepare(const MvrScene &, const Input &, const scene_access::Flags &);
MutationSummary Publish(ExecutionContext &, Plan &&, const std::function<bool()> &current);
} // namespace perastage::command::build
