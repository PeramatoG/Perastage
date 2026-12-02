// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "properties/scene_properties.h"
#include "organization/position_identity.h"
#include "scene_grouping.h"

#include <functional>
#include <vector>

namespace perastage::organization {

using query::OrganizationKind;
using query::OrganizationReference;
using scene_identity::ObjectReference;

enum class Membership { Definition, Unassigned, Missing, Legacy, Ambiguous };
struct Definition {
  OrganizationReference reference;
  std::optional<std::string> name;
  Membership membership = Membership::Definition;
  bool duplicateName = false;
  std::vector<ObjectReference> members;
  std::size_t retainedMembers = 0;
  std::string disambiguator;
};

struct MembershipIndex {
  std::vector<Definition> classes, positions;
};

MembershipIndex BuildMembership(const MvrScene &scene);
std::vector<ObjectReference> SelectedObjects(const scene_grouping::ObjectSelection &selection);
scene_grouping::ObjectSelection MakeSelection(std::span<const ObjectReference> objects);

enum class Status { Changed, Unchanged, InvalidName, InvalidTarget, Retained, Referenced,
                    Unsupported, Hierarchy, DifferentLayer };
struct EditResult {
  Status status;
  std::string uuid{};
};
using BeforeChange = std::function<void()>;

EditResult Create(MvrScene &scene, OrganizationKind kind, const std::string &name,
                  const BeforeChange &before);
EditResult Rename(MvrScene &scene, const OrganizationReference &reference,
                  const std::string &name, const BeforeChange &before);
EditResult EraseUnused(MvrScene &scene, const OrganizationReference &reference,
                       const BeforeChange &before);
EditResult Assign(MvrScene &scene, const OrganizationReference &reference,
                  std::span<const ObjectReference> targets, const BeforeChange &before);

EditResult CreateAndAssign(MvrScene &scene, OrganizationKind kind, const std::string &name,
                           std::span<const ObjectReference> targets, const BeforeChange &before);

enum class GroupAction { Create, Add, Remove, Ungroup };
EditResult EditHierarchy(MvrScene &scene, GroupAction action,
                         std::span<const ObjectReference> targets,
                         const std::string &groupUuid, const BeforeChange &before);

} // namespace perastage::organization
