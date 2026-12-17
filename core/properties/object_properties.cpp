// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties/object_properties.h"
#include "properties/object_property_values.h"
#include "properties/support_display_order.h"

#include "fixture_patch_service.h"
#include "organization/position_identity.h"
#include "organization/fixture_focus.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace perastage::object_properties {
namespace {
using namespace query;
using scene_identity::ObjectKind;
struct ReadValue {
  Availability availability = Availability::Unavailable;
  PropertyValue value;
  std::string detail;
};
ReadValue Present(PropertyValue value) { return {Availability::Value, std::move(value), {}}; }
ReadValue Number(double x) { return std::isfinite(x) ? Present(x) : ReadValue{Availability::Invalid}; }
ReadValue Text(const std::string &text) { return text.empty() ? ReadValue{Availability::Missing} : Present(text); }

ReadValue ReadFixture(const Fixture &fixture, std::string_view id, const Footprint &footprint) {
  if (id == "fixture.type") return Text(fixture.typeName);
  if (id == "fixture.category") return Text(fixture.category);
  if (id == "fixture.type_color") {
    if (fixture.visualColorState == FixtureProjectColorState::ExplicitEmpty) return Present(std::string{});
    return Text(fixture.visualColorHex.empty() ? fixture.automaticVisualColorHex : fixture.visualColorHex);
  }
  if (id == "electrical.power")
    return fixture.HasPlanningPower() ? Number(fixture.powerConsumptionW) : ReadValue{Availability::Missing};
  if (id == "physical.weight") return Number(fixture.weightKg);
  if (id == "resource.gdtf") return Text(fixture.ModelFileName());
  if (id == "dmx.universe" || id == "dmx.channel") {
    const auto resolved = patch::ResolveFixturePatch(fixture);
    if (!resolved) return {Availability::Invalid, {}, resolved.detail};
    if (resolved.primary.empty()) return {Availability::Unassigned};
    const auto parsed = patch::ParseFixturePatchAddress(resolved.primary);
    return parsed ? Present(std::int64_t(id == "dmx.universe" ? parsed->universe : parsed->channel))
                  : ReadValue{Availability::Invalid};
  }
  if (id == "dmx.footprint" && footprint)
    if (const auto channels = footprint(fixture)) return Present(std::int64_t(*channels));
  return {};
}

ReadValue ReadTruss(const Truss &truss, std::string_view id) {
  if (id == "truss.manufacturer") return Text(truss.manufacturer);
  if (id == "truss.model") return Text(truss.model);
  if (id == "resource.model") return Text(truss.modelFile.empty() ? truss.symbolFile : truss.modelFile);
  if (id == "physical.weight") return Number(truss.weightKg);
  if (id == "physical.length") return truss.lengthMm > 0 ? Number(truss.lengthMm) : ReadValue{Availability::Missing};
  if (id == "physical.width") return truss.widthMm > 0 ? Number(truss.widthMm) : ReadValue{Availability::Missing};
  if (id == "physical.height") return truss.heightMm > 0 ? Number(truss.heightMm) : ReadValue{Availability::Missing};
  if (id == "rigging.load") return Number(truss.hasManualLoadOverride ? truss.manualLoadKg : truss.calculatedLoadKg);
  if (id == "rigging.load_source") return Present(std::string(truss.hasManualLoadOverride ? "Manual" : "Auto"));
  return {};
}

ReadValue ReadSupport(const Support &support, std::string_view id) {
  if (id == "resource.gdtf") return Text(support.gdtfSpec);
  if (id == "hoist.function") return Text(support.hoistFunction);
  if (id == "hoist.motor") return Text(support.motorName);
  if (id == "hoist.dummy_preset") return Text(support.dummyPreset.empty() ? support.dummyProfileId : support.dummyPreset);
  if (id == "physical.weight") return Number(support.weightKg);
  if (id == "rigging.capacity") return Number(support.capacityKg);
  if (id == "rigging.load") return Number(support.loadKg);
  if (id == "rigging.load_source") return Text(support.loadSource);
  if (id == "rigging.capacity_source") return Text(support.capacitySource);
  if (id == "dmx.addresses") {
    if (!support.dmxAddresses || support.dmxAddresses->entries.empty()) return {Availability::Unassigned};
    std::string addresses;
    for (const auto &entry : support.dmxAddresses->entries) {
      if (!addresses.empty()) addresses += ", ";
      addresses += entry.breakId.value_or("0") + " / " + entry.value;
    }
    return Present(std::move(addresses));
  }
  return {};
}

ReadValue ReadProvider(const MvrScene &scene, const ObjectReference &target,
                       std::string_view id, const Footprint &footprint) {
  switch (target.kind) {
  case ObjectKind::Fixture: return ReadFixture(scene.fixtures.at(target.uuid), id, footprint);
  case ObjectKind::Truss: return ReadTruss(scene.trusses.at(target.uuid), id);
  case ObjectKind::Support: return ReadSupport(scene.supports.at(target.uuid), id);
  case ObjectKind::SceneObject: {
    const auto &object = scene.sceneObjects.at(target.uuid);
    if (id == "resource.model") return Text(object.GetPrimaryModel());
    if (object.video) {
      const auto &video = *object.video;
      if (id == "video.record_count")
        return Present(std::int64_t(object.kind == SceneObjectKind::Projector
            ? video.projections.size() : video.sources ? video.sources->size() : 0));
      if (id == "video.function" && video.function) return Present(*video.function);
      if (id == "video.gdtf" && video.gdtfSpec) return Present(*video.gdtfSpec);
      if (id == "video.mode" && video.gdtfMode) return Present(*video.gdtfMode);
      if (id == "video.fixture_id") return Present(object.fixtureIdText);
      if (id == "video.fixture_id_numeric" && video.fixtureIdNumeric)
        return Present(std::int64_t(*video.fixtureIdNumeric));
      if (id == "video.unit_number" && video.unitNumber) return Present(std::int64_t(*video.unitNumber));
      if (id == "video.network_count" && video.addresses)
        return Present(std::int64_t(video.addresses->networks.size()));
      if (id == "video.addresses" && video.addresses) {
        std::string addresses;
        for (const auto &entry : video.addresses->entries) {
          if (!addresses.empty()) addresses += ", ";
          addresses += entry.breakId.value_or("0") + " / " + entry.value;
        }
        return Present(std::move(addresses));
      }
    }
    break;
  }
  case ObjectKind::Group: break;
  }
  return {};
}

ReadValue Position(const MvrScene &scene, const organization::PositionIndex &positions,
                   const ObjectReference &target) {
  using organization::PositionState;
  organization::PositionKey key;
  switch (target.kind) {
  case ObjectKind::Fixture: key = positions.For(scene.fixtures.at(target.uuid)); break;
  case ObjectKind::Truss: key = positions.For(scene.trusses.at(target.uuid)); break;
  case ObjectKind::Support: key = positions.For(scene.supports.at(target.uuid)); break;
  default: return {};
  }
  switch (key.state) {
  case PositionState::Resolved: return Present(ReferenceValue{{OrganizationKind::Position, key.value}, scene.positions.at(key.value)});
  case PositionState::Unassigned: return {Availability::Unassigned};
  case PositionState::MissingReference: return {Availability::Missing, {}, key.value};
  case PositionState::LegacyLabel: return {Availability::Legacy, {}, key.value};
  case PositionState::AmbiguousLabel: return {Availability::Ambiguous, {}, key.value};
  }
  return {};
}

std::string MissingReference(const MvrScene &scene, const ObjectReference &target, OrganizationKind kind) {
  const auto ref = [kind](const auto &row) {
    if (kind == OrganizationKind::Layer) return row.layerUuid;
    if (kind == OrganizationKind::Class) return row.classing;
    return row.parentGroupUuid;
  };
  switch (target.kind) {
  case ObjectKind::Fixture: return ref(scene.fixtures.at(target.uuid));
  case ObjectKind::Truss: return ref(scene.trusses.at(target.uuid));
  case ObjectKind::Support: return ref(scene.supports.at(target.uuid));
  case ObjectKind::SceneObject: return ref(scene.sceneObjects.at(target.uuid));
  case ObjectKind::Group: return ref(scene.groupObjects.at(target.uuid));
  }
  return {};
}

ReadValue Read(const MvrScene &scene, const organization::PositionIndex *positions,
               const ObjectReference &target, const PropertyDescriptor &property,
               const Footprint &footprint) {
  if (property.id == "position.reference") return positions ? Position(scene, *positions, target) : ReadValue{};
  const auto result = ReadProperty(scene, target, property);
  switch (result.status) {
  case PropertyStatus::Value: return Present(result.value);
  case PropertyStatus::Unsupported: return ReadProvider(scene, target, property.id, footprint);
  case PropertyStatus::Missing: {
    auto detail = result.legacyLabel;
    if (property.referenceKind && detail.empty()) detail = MissingReference(scene, target, *property.referenceKind);
    const bool reference = property.referenceKind || property.id == "fixture.focus.reference";
    return {reference && detail.empty() ? Availability::Unassigned : Availability::Missing,
            {}, std::move(detail)};
  }
  default: return {Availability::Invalid};
  }
}

bool Equal(const ReadValue &a, const ReadValue &b) {
  if (a.availability != b.availability || a.detail != b.detail || a.value.index() != b.value.index()) return false;
  return std::visit([&](const auto &value) {
    using T = std::decay_t<decltype(value)>;
    if constexpr (std::is_same_v<T, ReferenceValue>) return value.reference == std::get<T>(b.value).reference;
    else return value == std::get<T>(b.value);
  }, a.value);
}
} // namespace

Projection Inspect(const MvrScene &scene, std::span<const ObjectReference> selection,
                   const scene_access::Index &access, const Footprint &footprint,
                   const organization::FocusLinks *indexedFocusLinks) {
  Projection result;
  std::unordered_set<ObjectReference, scene_access::ReferenceHash> seen;
  bool hasGroup = false;
  for (const auto &ref : selection) {
    const auto *state = access.Find(ref);
    if (!state || !seen.insert(ref).second) continue;
    result.selection.push_back(ref);
    hasGroup |= ref.kind == scene_identity::ObjectKind::Group;
    result.hiddenCount += state->hiddenBy.has_value();
    if (!result.hiddenBy) result.hiddenBy = state->hiddenBy;
    if (auto rejected = access.Validate(std::span(&ref, 1), false, false)) {
      ++result.protectedCount;
      if (!result.rejection) result.rejection = std::move(rejected);
    }
  }
  if (result.selection.empty()) return result;
  std::optional<organization::PositionIndex> positions;
  if (std::ranges::all_of(result.selection, [](const auto &ref) {
        return ref.kind == ObjectKind::Fixture || ref.kind == ObjectKind::Truss || ref.kind == ObjectKind::Support;
      })) positions.emplace(scene);
  std::unordered_map<std::string_view, std::int64_t> supportIds;
  if (std::ranges::all_of(result.selection, [](const auto &ref) { return ref.kind == ObjectKind::Support; })) {
    std::vector<std::pair<std::string_view, const Support *>> sorted;
    sorted.reserve(scene.supports.size());
    for (const auto &[id, row] : scene.supports) sorted.emplace_back(id, &row);
    std::ranges::sort(sorted, [](const auto &a, const auto &b) { return query::SupportDisplayOrder(a, b); });
    for (std::size_t i = 0; i < sorted.size(); ++i) supportIds.emplace(sorted[i].first, i + 1);
  }
  const auto applies = [&](const ObjectReference &ref, std::string_view id) {
    if (ref.kind != ObjectKind::SceneObject) return true;
    const auto kind = scene.sceneObjects.at(ref.uuid).kind;
    if (id == "object.uuid" || id == "video.edit_status") return false;
    if (id == "focus.link_count") return kind == SceneObjectKind::FocusPoint;
    if (id == "video.function") return kind == SceneObjectKind::VideoScreen;
    if (id.starts_with("video.")) return IsVideoDevice(kind);
    if (id == "object.unit_number") return kind == SceneObjectKind::SceneObject;
    return true;
  };
  std::optional<organization::FocusLinks> focusLinks;
  for (const auto &property : query::Properties()) {
    if (std::ranges::any_of(result.selection, [&](const auto &ref) { return !query::AppliesTo(property, ref.kind) || !applies(ref, property.id); })) continue;
    const auto read = [&](const ObjectReference &ref) {
      if (property.id == "support.id") return Present(supportIds.at(ref.uuid));
      if (property.id == "focus.link_count") {
        if (!indexedFocusLinks) {
          focusLinks = organization::IndexFixtureFocus(scene);
          indexedFocusLinks = &*focusLinks;
        }
        const auto links = indexedFocusLinks->find(ref.uuid);
        return Present(std::int64_t(links == indexedFocusLinks->end() ? 0 : links->second.size()));
      }
      return Read(scene, positions ? &*positions : nullptr, ref, property, footprint);
    };
    const auto first = read(result.selection.front());
    const bool assignment = property.id == "class.reference" || property.id == "position.reference" ||
                            property.id == "fixture.focus.reference";
    const bool single = result.selection.size() == 1;
    const bool unprotected = !result.protectedCount && !hasGroup;
    const bool valueNeededForEdit = unprotected &&
        ((property.access == query::Access::Direct && (single || property.multiEdit)) ||
         (single && query::RotationComponent(property.id).has_value()));
    bool mixed = false, readable = first.availability == Availability::Value;
    for (const auto &target : std::span(result.selection).subspan(1)) {
      const auto next = read(target);
      mixed |= !Equal(first, next);
      readable &= next.availability == Availability::Value;
      if (mixed && (!valueNeededForEdit || !readable)) break;
    }
    const bool singleValue = property.id == "fixture.id" || property.id == "object.unit_number" ||
        property.id == "layer.reference" ||
        (result.selection.front().kind == ObjectKind::Fixture && GetFixtureAttribute(property.id));
    const bool editable = unprotected && (assignment || (single && singleValue) ||
                                         (valueNeededForEdit && readable));
    result.fields.push_back({&property, mixed ? Availability::Mixed : first.availability,
        mixed ? query::PropertyValue{} : first.value, mixed ? std::string{} : first.detail, editable});
  }
  return result;
}
std::vector<query::PropertyEdit> StepTransform(
    const MvrScene &scene, std::span<const ObjectReference> targets,
    const query::PropertyDescriptor &descriptor, double delta) {
  const auto axis = query::TranslationAxis(descriptor.id);
  const auto rotation = query::RotationComponent(descriptor.id);
  if (!std::isfinite(delta) || (!axis && (!rotation || targets.size() != 1))) return {};
  std::vector<query::PropertyEdit> edits;
  edits.reserve(targets.size());
  for (const auto &target : targets) {
    const auto value = query::ReadProperty(scene, target, descriptor);
    const auto *number = std::get_if<double>(&value.value);
    if (value.status != query::PropertyStatus::Value || !number) return {};
    auto next = *number + delta;
    if (rotation) {
      if (*rotation == 1) next = std::clamp(next, -90.0, 90.0);
      else next = std::remainder(next, 360.0);
    }
    edits.push_back({target, descriptor.id, next});
  }
  return edits;
}

} // namespace perastage::object_properties
