// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "properties/scene_property_edits.h"
#include "organization/fixture_focus.h"

#include <functional>
#include <vector>

namespace perastage::object_properties {
using scene_identity::ObjectReference;
using Footprint = std::function<std::optional<int>(const Fixture &)>;

enum class Availability { Value, Mixed, Unassigned, Missing, Legacy, Ambiguous, Invalid, Unavailable };
struct Field {
  const query::PropertyDescriptor *descriptor;
  Availability availability;
  query::PropertyValue value;
  std::string detail;
  bool editable;
};
struct Projection {
  std::vector<ObjectReference> selection;
  std::vector<Field> fields;
  std::size_t protectedCount = 0;
  std::size_t hiddenCount = 0;
  std::optional<scene_access::Rejection> rejection;
  std::optional<query::OrganizationReference> hiddenBy;
};

Projection Inspect(const MvrScene &scene, std::span<const ObjectReference> selection,
                   const scene_access::Index &access, const Footprint &footprint = {},
                   const organization::FocusLinks *focusLinks = nullptr);
std::vector<query::PropertyEdit> StepTransform(
    const MvrScene &scene, std::span<const ObjectReference> targets,
    const query::PropertyDescriptor &descriptor, double delta);
} // namespace perastage::object_properties
