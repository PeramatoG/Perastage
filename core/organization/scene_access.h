// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "properties/scene_properties.h"
#include "organization/scene_access_visibility.h"

#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <variant>

enum class MvrNodeType;
namespace scene_grouping { struct SceneTransformTarget; }

namespace perastage::scene_access {

using query::OrganizationKind;
using query::OrganizationReference;
using scene_identity::ObjectReference;

struct ReferenceHash {
  template <typename Reference>
  std::size_t operator()(const Reference &reference) const {
    return std::hash<std::string>{}(reference.uuid) ^
           static_cast<std::size_t>(reference.kind);
  }
};

using Scopes = std::unordered_set<OrganizationReference, ReferenceHash>;

struct Flags {
  Scopes hidden;
  Scopes locked;
  bool operator==(const Flags &) const = default;
};

struct ObjectAccess {
  std::optional<OrganizationReference> hiddenBy;
  std::optional<OrganizationReference> lockedBy;
  bool unresolvedOwnership = false;
  bool retainedDescendants = false;
  bool provisional = false;
};

enum class Denial { MissingTarget, UnresolvedOwnership, Locked, Hidden, RetainedDescendant, Provisional };
struct Rejection {
  Denial reason;
  std::optional<ObjectReference> target;
  std::optional<OrganizationReference> scope;
};

bool ScopeExists(const MvrScene &scene, const OrganizationReference &scope);
enum class Action { Show, Hide, Lock, Unlock };
enum class ChangeResult { Changed, Unchanged, InvalidScope, InvalidMetadata };
struct EntireScene {};
using ScopeSelection = std::variant<OrganizationReference, OrganizationKind, EntireScene>;
ChangeResult SetScopes(const MvrScene &scene, Flags &flags,
                       std::span<const OrganizationReference> scopes, Action action);
ChangeResult SetDimension(const MvrScene &scene, Flags &flags,
                          OrganizationKind kind, Action action);
ChangeResult SetEntireScene(const MvrScene &scene, Flags &flags,
                            std::unordered_set<std::string> &hiddenFixtureTypes,
                            Action action);

class Index {
public:
  Index(const MvrScene &scene, const Flags &flags,
        std::span<const scene_grouping::SceneTransformTarget> provisional = {});
  const ObjectAccess *Find(const ObjectReference &target) const;
  bool IsVisibleForGesture(MvrNodeType type, const std::string &uuid) const;
  bool CanAttachTo(MvrNodeType type, const std::string &uuid) const;
  const HiddenObjects &Hidden() const { return hidden_; }
  bool HasLocks() const { return hasLocks_; }
  bool HasRestrictions() const { return hasRestrictions_; }
  std::optional<Rejection> ValidateTransform(
      std::span<const scene_grouping::SceneTransformTarget> targets, bool viewportGesture) const;

  std::optional<Rejection> ValidateNodes(
      std::span<const scene_grouping::SceneTransformTarget> targets,
      bool includeDescendants, bool viewportGesture) const;

  // A group operation can modify descendants even if the group itself is editable.
  std::optional<Rejection> Validate(std::span<const ObjectReference> targets,
                                    bool includeDescendants,
                                    bool viewportGesture) const;

private:
  struct Entry {
    ObjectAccess access;
    ObjectAccess descendants;
  };
  std::unordered_map<ObjectReference, Entry, ReferenceHash> objects_;
  HiddenObjects hidden_;
  bool hasLocks_ = false;
  bool hasRestrictions_ = false;
};

} // namespace perastage::scene_access
