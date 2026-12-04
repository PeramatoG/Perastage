// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "organization/scene_access.h"

#include <functional>
#include <vector>

namespace perastage::query {
struct PropertyEdit {
  scene_identity::ObjectReference target;
  std::string_view property;
  PropertyValue value;
};
struct StandalonePropertyDocument {};
using PropertyEditAccess = std::variant<
    std::reference_wrapper<const scene_access::Index>, StandalonePropertyDocument>;

struct PropertyEditResult {
  PropertyStatus status = PropertyStatus::Value;
  std::optional<std::size_t> rejectedEdit;
  std::vector<scene_identity::ObjectReference> affected;
  bool worldTransformChanged = false;
  bool nameChanged = false;
  std::optional<scene_access::Rejection> accessRejection;
};

// Validates the complete batch before calling the existing transaction owner.
// The callback must not modify scene contents. It is skipped for no-op batches.
PropertyEditResult ApplyPropertyEdits(
    MvrScene &scene, std::span<const PropertyEdit> edits, PropertyEditAccess access,
    const std::function<void()> &beforeChange);
} // namespace perastage::query
