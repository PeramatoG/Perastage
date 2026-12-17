// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "organization/scene_access.h"
#include <functional>
#include <vector>

namespace perastage::object_properties {
enum class FixtureAttribute { TypeColor, ColorFilter, Power, Weight };

std::optional<FixtureAttribute> GetFixtureAttribute(std::string_view property);
std::vector<scene_identity::ObjectReference> FixtureAttributeTargets(
    const MvrScene &scene, const scene_identity::ObjectReference &source, FixtureAttribute attribute);
bool ApplyFixtureAttribute(MvrScene &scene, const scene_access::Index &access,
    std::span<const scene_identity::ObjectReference> targets, FixtureAttribute attribute,
    const query::PropertyValue &value, const std::function<void()> &beforeChange);
bool EditFixtureId(MvrScene &scene, const scene_access::Index &access,
    const scene_identity::ObjectReference &target, int value,
    const std::function<void()> &beforeChange);
bool EditUnitNumber(MvrScene &scene, const scene_access::Index &access,
    const scene_identity::ObjectReference &target, int value,
    const std::function<void()> &beforeChange);
bool MoveBatchToLayer(MvrScene &scene, const scene_access::Index &access,
    const scene_access::Flags &flags, std::span<const scene_identity::ObjectReference> targets,
    const std::string &layer, const std::function<void()> &beforeChange);
bool MoveToLayer(MvrScene &scene, const scene_access::Index &access,
    const scene_access::Flags &flags, const scene_identity::ObjectReference &target,
    const std::string &layer, const std::function<void()> &beforeChange);
} // namespace perastage::object_properties
