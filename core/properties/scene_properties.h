// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_object_identity.h"
#include "types.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

struct Fixture;
struct Truss;
struct Support;
struct SceneObject;
class MvrScene;

namespace perastage::query {
enum class OrganizationKind { Layer, Position, Group, Class };
struct OrganizationReference {
  OrganizationKind kind;
  std::string uuid;
  bool operator==(const OrganizationReference &) const = default;
};
using EntityReference = std::variant<scene_identity::ObjectReference, OrganizationReference>;
struct ReferenceValue {
  OrganizationReference reference;
  std::string name;
};
enum class PropertyStatus {
  Value, Missing, NotApplicable, Unsupported, Invalid, EntityNotFound, KindMismatch, UnknownProperty, AccessDenied
};
using PropertyValue = std::variant<std::monostate, bool, std::int64_t, double,
                                   std::string, ReferenceValue>;
struct PropertyResult {
  PropertyStatus status;
  PropertyValue value{};
  // A label retained by a legacy import is not a resolved reference.
  std::string legacyLabel{};
};

enum class Dimension { None, Distance, Angle, Mass, Power };
enum class ValueType { Text, Integer, Number, Boolean, Reference, Color };
enum class Origin : unsigned { Mvr = 1, Gdtf = 2, Project = 4, Computed = 8, Session = 16 };
constexpr Origin operator|(Origin a, Origin b) {
  return static_cast<Origin>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
enum class Access { Direct, ReadOnly, Specialized, Session };
enum class ReadSource { Scene, Provider };
enum class Category { Identity, Organization, Transform, Resource, Patch, Physical, Appearance };

struct PropertyDescriptor {
  std::string_view id;
  const char *label;
  ValueType type;
  Dimension dimension;
  Category category;
  Origin origin;
  Access access;
  unsigned kinds;
  bool optional = false;
  std::optional<OrganizationKind> referenceKind{};
  bool multiEdit = false;
  ReadSource readSource = ReadSource::Scene;
};

std::span<const PropertyDescriptor> Properties();
const PropertyDescriptor *FindProperty(std::string_view id);
PropertyResult ReadProperty(const MvrScene &scene, const EntityReference &entity,
                            std::string_view property);

// Used by callers already iterating authoritative rows. No lookup or allocation.
struct SceneRow {
  std::string_view name;
  const Matrix &worldTransform;
};
SceneRow ProjectRow(const Fixture &entity);
SceneRow ProjectRow(const Truss &entity);
SceneRow ProjectRow(const Support &entity);
SceneRow ProjectRow(const SceneObject &entity);
std::optional<int> TranslationAxis(std::string_view property);
std::optional<int> RotationComponent(std::string_view property);
bool HasFiniteBasis(const Matrix &matrix);
bool AppliesTo(const PropertyDescriptor &property, scene_identity::ObjectKind kind);
PropertyResult ReadProperty(const MvrScene &scene, const EntityReference &entity,
                            const PropertyDescriptor &definition);
PropertyResult ReadProperty(const MvrScene &scene, const scene_identity::ObjectReference &entity,
                            const PropertyDescriptor &definition);
} // namespace perastage::query
