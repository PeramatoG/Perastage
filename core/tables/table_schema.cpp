// This file is part of Perastage. License: GPL-3.0-or-later.
#include "tables/table_schema.h"
#include "tables/model_columns.h"
#include "dimensions/DimensionFields.h"

#include <algorithm>
#include <array>
#include <exception>
#include <type_traits>

namespace perastage::tables {
namespace {
constexpr const char *TableLabel(const char *key) { return key; }

template <class Field>
constexpr Column Bind(Field field, const char *id, const char *label, int width,
                      Sort sort = Sort::Default, Suffix suffix = Suffix::None,
                      Role role = Role::Text, Edit edit = Edit::Specialized,
                      Source source = Source::Property, const char *property = nullptr,
                      bool localize = true) {
  constexpr bool isLayer = std::is_same_v<Field, LayerTableColumns::Column>;
  const auto alignment = isLayer && role != Role::Text ? Alignment::Center
                                                       : Alignment::Left;
  return {id, property ? property : id, label, static_cast<int>(field), width,
          sort, suffix, role, edit, source, localize, true, alignment, !isLayer};
}

constexpr Column WithVisibility(Column column, bool visible, bool required = false) {
  column.visible = visible;
  column.required = required;
  return column;
}

template <class Field>
constexpr Column ClassColumn() {
  return WithVisibility(Bind(Field::Class, "class.reference", TableLabel("Class"),
                             120, Sort::NaturalText), false);
}

template <class Field>
constexpr Column GroupColumn() {
  return WithVisibility(Bind(Field::Group, "group.reference", TableLabel("Parent Group"),
                             120, Sort::NaturalText, Suffix::None, Role::Text,
                             Edit::ReadOnly), false);
}

template <class Field, size_t N>
consteval bool Complete(const Column (&columns)[N]) {
  if (static_cast<size_t>(Field::Count) != N)
    return false;
  std::array<bool, N> used{};
  for (const auto &column : columns) {
    if (column.modelIndex < 0 || column.modelIndex >= static_cast<int>(N) ||
        used[column.modelIndex])
      return false;
    used[column.modelIndex] = true;
  }
  return true;
}

using FixtureField = FixtureTableColumns::Column;
constexpr Column kFixture[] = {
    Bind(FixtureField::FixtureId, "fixture.id", TableLabel("Fixture ID"), 90, Sort::Integer),
    Bind(FixtureField::Name, "object.name", TableLabel("Name"),
         150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct),
    Bind(FixtureField::Type, "fixture.type", TableLabel("Type"), 180, Sort::NaturalText),
    Bind(FixtureField::Layer, "layer.name", TableLabel("Layer"),
         100, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "layer.reference"),
    Bind(FixtureField::HangPosition, "position.name", TableLabel("Hang Pos"),
         120, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "position.reference"),
    Bind(FixtureField::Universe, "dmx.universe", TableLabel("Universe"), 80, Sort::Integer),
    Bind(FixtureField::Channel, "dmx.channel", TableLabel("Channel"), 80, Sort::Integer),
    Bind(FixtureField::Mode, "dmx.mode", TableLabel("Mode"), 120, Sort::NaturalText),
    Bind(FixtureField::ChannelCount, "dmx.footprint", TableLabel("Ch Count"),
         80, Sort::Integer, Suffix::None, Role::Text, Edit::ReadOnly),
    Bind(FixtureField::ModelFile, "resource.gdtf", TableLabel("Model file"), 180, Sort::NaturalText),
    Bind(FixtureField::PositionX, "transform.position.x", TableLabel("Pos X"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(FixtureField::PositionY, "transform.position.y", TableLabel("Pos Y"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(FixtureField::PositionZ, "transform.position.z", TableLabel("Pos Z"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(FixtureField::Roll, "transform.rotation.roll", TableLabel("Roll (X)"), 80, Sort::Decimal),
    Bind(FixtureField::Pitch, "transform.rotation.pitch", TableLabel("Pitch (Y)"), 80, Sort::Decimal),
    Bind(FixtureField::Yaw, "transform.rotation.yaw", TableLabel("Yaw (Z)"), 80, Sort::Decimal),
    Bind(FixtureField::Power, "electrical.power", TableLabel("Power (W)"), 100, Sort::Decimal,
         Suffix::None, Role::Text, Edit::ReadOnly),
    Bind(FixtureField::Weight, "physical.weight", TableLabel("Weight"), 100, Sort::Decimal, Suffix::Mass),
    Bind(FixtureField::Category, "fixture.category", TableLabel("Category"), 120),
    Bind(FixtureField::VisualColor, "fixture.type_color", TableLabel("Type Color"),
         90, Sort::Default, Suffix::None, Role::IconText),
    Bind(FixtureField::MvrColor, "fixture.color_filter", TableLabel("Color Filter"),
         90, Sort::Default, Suffix::None, Role::IconText),
    ClassColumn<FixtureField>(),
    GroupColumn<FixtureField>(),
    WithVisibility(Bind(FixtureField::FocusPoint, "fixture.focus.reference", TableLabel("Focus Point"),
                        135, Sort::NaturalText, Suffix::None, Role::Text, Edit::ReadOnly), false),
    WithVisibility(Bind(FixtureField::Function, "fixture.function", TableLabel("Function"),
                        150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct), false),
    WithVisibility(Bind(FixtureField::FixtureIdText, "fixture.id_text", TableLabel("FixtureID"),
                        120, Sort::NaturalText, Suffix::None, Role::Text, Edit::ReadOnly), false),
    WithVisibility(Bind(FixtureField::FixtureIdNumeric, "fixture.id_numeric", TableLabel("FixtureIDNumeric"),
                        145, Sort::Integer, Suffix::None, Role::Text, Edit::ReadOnly), false),
};
static_assert(Complete<FixtureField>(kFixture));

using TrussField = TrussTableColumns::Column;
constexpr Column kTruss[] = {
    Bind(TrussField::Name, "object.name", TableLabel("Name"),
         150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct),
    Bind(TrussField::Layer, "layer.name", TableLabel("Layer"),
         100, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "layer.reference"),
    Bind(TrussField::ModelFile, "resource.model", TableLabel("Model File"), 180, Sort::NaturalText),
    Bind(TrussField::HangPosition, "position.name", TableLabel("Hang Pos"),
         120, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "position.reference"),
    Bind(TrussField::PositionX, "transform.position.x", TableLabel("Pos X"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(TrussField::PositionY, "transform.position.y", TableLabel("Pos Y"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(TrussField::PositionZ, "transform.position.z", TableLabel("Pos Z"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(TrussField::Roll, "transform.rotation.roll", "Roll (X)",
         80, Sort::Decimal, Suffix::None, Role::Text, Edit::Specialized, Source::Property, nullptr,
         false),
    Bind(TrussField::Pitch, "transform.rotation.pitch", "Pitch (Y)",
         80, Sort::Decimal, Suffix::None, Role::Text, Edit::Specialized, Source::Property, nullptr,
         false),
    Bind(TrussField::Yaw, "transform.rotation.yaw", "Yaw (Z)",
         80, Sort::Decimal, Suffix::None, Role::Text, Edit::Specialized, Source::Property, nullptr,
         false),
    Bind(TrussField::Manufacturer, "truss.manufacturer", TableLabel("Manufacturer"),
         120, Sort::NaturalText),
    Bind(TrussField::Model, "truss.model", TableLabel("Model"), 120, Sort::NaturalText),
    Bind(TrussField::Length, "physical.length", TableLabel("Length"), 90, Sort::Decimal, Suffix::Distance),
    Bind(TrussField::Width, "physical.width", TableLabel("Width"), 90, Sort::Decimal, Suffix::Distance),
    Bind(TrussField::Height, "physical.height", TableLabel("Height"), 90, Sort::Decimal, Suffix::Distance),
    Bind(TrussField::Weight, "physical.weight", TableLabel("Weight"), 90, Sort::Decimal, Suffix::Mass),
    Bind(TrussField::Load, "rigging.load", TableLabel("Load"), 90, Sort::Decimal, Suffix::Mass),
    ClassColumn<TrussField>(),
    GroupColumn<TrussField>(),
    WithVisibility(Bind(TrussField::Function, "truss.function", TableLabel("Function"),
                        150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct), false),
};
static_assert(Complete<TrussField>(kTruss));

using SupportField = SupportTableColumns::Column;
constexpr Column kSupport[] = {
    Bind(SupportField::SupportId, "support.id", TableLabel("Support ID"),
         70, Sort::Integer, Suffix::None, Role::Text, Edit::ReadOnly, Source::Ordinal),
    Bind(SupportField::Name, "object.name", TableLabel("Name"),
         150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct),
    Bind(SupportField::Type, "support.type", TableLabel("MVR Function"), 120, Sort::NaturalText,
         Suffix::None, Role::Text, Edit::Direct),
    Bind(SupportField::Function, "hoist.function", TableLabel("Hoist function"), 120, Sort::NaturalText),
    Bind(SupportField::Motor, "hoist.motor", TableLabel("Motor"), 130, Sort::NaturalText),
    Bind(SupportField::DummyPreset, "hoist.dummy_preset", TableLabel("Dummy Preset"),
         150, Sort::NaturalText),
    Bind(SupportField::Layer, "layer.name", TableLabel("Layer"),
         100, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "layer.reference"),
    Bind(SupportField::HangPosition, "position.name", TableLabel("Hang Pos"),
         120, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "position.reference"),
    Bind(SupportField::PositionX, "transform.position.x", TableLabel("Pos X"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SupportField::PositionY, "transform.position.y", TableLabel("Pos Y"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SupportField::PositionZ, "transform.position.z", TableLabel("Pos Z"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SupportField::Roll, "transform.rotation.roll", TableLabel("Roll (X)"), 80, Sort::Decimal),
    Bind(SupportField::Pitch, "transform.rotation.pitch", TableLabel("Pitch (Y)"), 80, Sort::Decimal),
    Bind(SupportField::Yaw, "transform.rotation.yaw", TableLabel("Yaw (Z)"), 80, Sort::Decimal),
    Bind(SupportField::ChainLength, "support.chain_length", TableLabel("Chain Length"),
         110, Sort::Decimal, Suffix::Distance),
    Bind(SupportField::Capacity, "rigging.capacity", TableLabel("Capacity"),
         110, Sort::Decimal, Suffix::Mass),
    Bind(SupportField::Weight, "physical.weight", TableLabel("Weight"), 100, Sort::Decimal, Suffix::Mass),
    Bind(SupportField::Load, "rigging.load", TableLabel("Load"), 100, Sort::Decimal, Suffix::Mass),
    ClassColumn<SupportField>(),
    GroupColumn<SupportField>(),
};
static_assert(Complete<SupportField>(kSupport));

using SceneObjectField = SceneObjectTableColumns::Column;
constexpr Column kSceneObject[] = {
    Bind(SceneObjectField::Name, "object.name", TableLabel("Name"),
         150, Sort::NaturalText, Suffix::None, Role::Text, Edit::Direct),
    Bind(SceneObjectField::Layer, "layer.name", TableLabel("Layer"),
         100, Sort::NaturalText, Suffix::None, Role::Text, Edit::Specialized, Source::Property,
         "layer.reference"),
    Bind(SceneObjectField::ModelFile, "resource.model", TableLabel("Model File"), 180, Sort::NaturalText),
    Bind(SceneObjectField::PositionX, "transform.position.x", TableLabel("Pos X"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SceneObjectField::PositionY, "transform.position.y", TableLabel("Pos Y"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SceneObjectField::PositionZ, "transform.position.z", TableLabel("Pos Z"),
         80, Sort::Decimal, Suffix::Distance, Role::Text, Edit::Direct),
    Bind(SceneObjectField::Roll, "transform.rotation.roll", TableLabel("Roll (X)"), 80, Sort::Decimal),
    Bind(SceneObjectField::Pitch, "transform.rotation.pitch", TableLabel("Pitch (Y)"), 80, Sort::Decimal),
    Bind(SceneObjectField::Yaw, "transform.rotation.yaw", TableLabel("Yaw (Z)"), 80, Sort::Decimal),
    ClassColumn<SceneObjectField>(),
    GroupColumn<SceneObjectField>(),
};
static_assert(Complete<SceneObjectField>(kSceneObject));

using LayerField = LayerTableColumns::Column;
constexpr Column kLayer[] = {
    WithVisibility(Bind(LayerField::Active, "layer.active", TableLabel("Active layer"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
         true, true),
    Bind(LayerField::Visible, "layer.visible", TableLabel("Visible"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    Bind(LayerField::Editable, "layer.editable", TableLabel("Editable"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    WithVisibility(Bind(LayerField::Layer, "layer.name", TableLabel("Layer"), 120),
                   true, true),
    Bind(LayerField::Color, "layer.color", TableLabel("Color"),
         40, Sort::Default, Suffix::None, Role::IconText),
};
static_assert(Complete<LayerField>(kLayer));

using OrganizationField = OrganizationTableColumns::Column;
constexpr Column kClasses[] = {
    Bind(OrganizationField::Visible, "class.visible", TableLabel("Visible"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    Bind(OrganizationField::Editable, "class.editable", TableLabel("Editable"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    WithVisibility(Bind(OrganizationField::Name, "class.name", TableLabel("Name"),
                        130, Sort::NaturalText, Suffix::None, Role::Text, Edit::ReadOnly), true, true),
    Bind(OrganizationField::Members, "class.member_count", TableLabel("Members"),
         62, Sort::Integer, Suffix::None, Role::Text, Edit::ReadOnly),
    WithVisibility(Bind(OrganizationField::Uuid, "class.uuid", TableLabel("UUID"),
                        180, Sort::Default, Suffix::None, Role::Text, Edit::ReadOnly), false),
};
constexpr Column kPositions[] = {
    Bind(OrganizationField::Visible, "position.visible", TableLabel("Visible"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    Bind(OrganizationField::Editable, "position.editable", TableLabel("Editable"),
         36, Sort::Default, Suffix::None, Role::Toggle, Edit::Specialized, Source::Session),
    WithVisibility(Bind(OrganizationField::Name, "position.name", TableLabel("Name"),
                        130, Sort::NaturalText, Suffix::None, Role::Text, Edit::ReadOnly), true, true),
    Bind(OrganizationField::Members, "position.member_count", TableLabel("Members"),
         62, Sort::Integer, Suffix::None, Role::Text, Edit::ReadOnly),
    WithVisibility(Bind(OrganizationField::Uuid, "position.uuid", TableLabel("UUID"),
                        180, Sort::Default, Suffix::None, Role::Text, Edit::ReadOnly), false),
};
static_assert(Complete<OrganizationField>(kClasses));
static_assert(Complete<OrganizationField>(kPositions));
constexpr std::array<std::string_view, 2> kClassesEssential{"class.name", "class.member_count"};
constexpr std::array<std::string_view, 2> kPositionsEssential{"position.name", "position.member_count"};

constexpr Column EntityColumn(int index, const char *id, const char *label, bool visible = false,
                              Suffix suffix = Suffix::None) {
  const std::string_view key(id);
  const bool transform = key.starts_with("transform.");
  const bool count = key == "focus.link_count" || key == "video.record_count";
  const auto sort = transform ? Sort::Decimal : count ? Sort::Integer : Sort::NaturalText;
  const auto edit = key == "object.name" || suffix == Suffix::Distance ? Edit::Direct :
      transform || key == "layer.reference" || key == "class.reference" ||
      key == "video.function" ? Edit::Specialized : Edit::ReadOnly;
  return WithVisibility(Bind(index, id, label, 115, sort, suffix, Role::Text, edit), visible);
}
constexpr Column kFocusPoints[] = {
    EntityColumn(0, "object.name", TableLabel("Name"), true),
    EntityColumn(1, "focus.link_count", TableLabel("Linked fixtures"), true),
    EntityColumn(2, "layer.reference", TableLabel("Layer"), true),
    EntityColumn(3, "class.reference", TableLabel("Class")),
    EntityColumn(4, "group.reference", TableLabel("Parent Group")),
    EntityColumn(5, "transform.position.x", TableLabel("Pos X"), false, Suffix::Distance),
    EntityColumn(6, "transform.position.y", TableLabel("Pos Y"), false, Suffix::Distance),
    EntityColumn(7, "transform.position.z", TableLabel("Pos Z"), false, Suffix::Distance),
    EntityColumn(8, "transform.rotation.roll", TableLabel("Roll (X)")),
    EntityColumn(9, "transform.rotation.pitch", TableLabel("Pitch (Y)")),
    EntityColumn(10, "transform.rotation.yaw", TableLabel("Yaw (Z)")),
    EntityColumn(11, "resource.model", TableLabel("Model File")),
    EntityColumn(12, "object.uuid", TableLabel("UUID")),
};
constexpr Column kVideoDevices[] = {
    EntityColumn(0, "object.name", TableLabel("Name"), true),
    EntityColumn(1, "object.standard_type", TableLabel("Type"), true),
    EntityColumn(2, "layer.reference", TableLabel("Layer"), true),
    EntityColumn(3, "class.reference", TableLabel("Class")),
    EntityColumn(4, "group.reference", TableLabel("Parent Group")),
    EntityColumn(5, "transform.position.x", TableLabel("Pos X"), false, Suffix::Distance),
    EntityColumn(6, "transform.position.y", TableLabel("Pos Y"), false, Suffix::Distance),
    EntityColumn(7, "transform.position.z", TableLabel("Pos Z"), false, Suffix::Distance),
    EntityColumn(8, "transform.rotation.roll", TableLabel("Roll (X)")),
    EntityColumn(9, "transform.rotation.pitch", TableLabel("Pitch (Y)")),
    EntityColumn(10, "transform.rotation.yaw", TableLabel("Yaw (Z)")),
    EntityColumn(11, "resource.model", TableLabel("Model File")),
    EntityColumn(12, "object.uuid", TableLabel("UUID")),
    EntityColumn(13, "video.record_count", TableLabel("Sources / Projections")),
    EntityColumn(14, "video.gdtf", TableLabel("GDTF")),
    EntityColumn(15, "video.mode", TableLabel("Mode")),
    EntityColumn(16, "video.addresses", TableLabel("Addresses (Break / Address)")),
    EntityColumn(17, "video.edit_status", TableLabel("Status"), true),
    EntityColumn(18, "video.function", TableLabel("Function")),
};
constexpr std::array<std::string_view, 2> kFocusEssential{"object.name", "focus.link_count"};
constexpr std::array<std::string_view, 3> kVideoEssential{"object.name", "object.standard_type", "video.edit_status"};

constexpr Column DimensionColumn(dimensions::fields::Field field, const char *id,
                                 const char *label, bool visible, bool numeric) {
  using namespace dimensions::fields;
  const auto edit = numeric || field == Name ? Edit::Direct :
      field == Uuid ? Edit::ReadOnly : Edit::Specialized;
  return WithVisibility(Bind(field, id, label, 110, numeric ? Sort::Decimal : Sort::NaturalText,
                             field == Distance ? Suffix::Distance : Suffix::None,
                             field == Visible ? Role::Toggle : Role::Text, edit, Source::Session), visible);
}
using F = dimensions::fields::Field;
constexpr Column kDimensions[] = {
  DimensionColumn(F::Name, "dimension.name", TableLabel("Name"), true, false),
  DimensionColumn(F::Layer, "dimension.layer", TableLabel("Layer"), true, false),
  DimensionColumn(F::Kind, "dimension.type", TableLabel("Type"), true, false),
  DimensionColumn(F::Plane, "dimension.plane", TableLabel("Plane"), false, false),
  DimensionColumn(F::Distance, "dimension.distance", TableLabel("Measured distance"), true, true),
  DimensionColumn(F::AX, "dimension.ax", TableLabel("First point X"), false, true),
  DimensionColumn(F::AY, "dimension.ay", TableLabel("First point Y"), false, true),
  DimensionColumn(F::AZ, "dimension.az", TableLabel("First point Z"), false, true),
  DimensionColumn(F::BX, "dimension.bx", TableLabel("Second point X"), false, true),
  DimensionColumn(F::BY, "dimension.by", TableLabel("Second point Y"), false, true),
  DimensionColumn(F::BZ, "dimension.bz", TableLabel("Second point Z"), false, true),
  DimensionColumn(F::Offset, "dimension.offset", TableLabel("Line offset"), false, true),
  DimensionColumn(F::Units, "dimension.units", TableLabel("Units"), false, false),
  DimensionColumn(F::Precision, "dimension.precision", TableLabel("Decimal places"), false, true),
  DimensionColumn(F::Visible, "dimension.visible", TableLabel("Visible"), false, false),
  DimensionColumn(F::Font, "dimension.font", TableLabel("Font family"), false, false),
  DimensionColumn(F::TextSize, "dimension.size", TableLabel("Text size (pt)"), false, true),
  DimensionColumn(F::TextColor, "dimension.text_color", TableLabel("Text color"), false, false),
  DimensionColumn(F::LineWidth, "dimension.width", TableLabel("Line width (pt)"), false, true),
  DimensionColumn(F::LineColor, "dimension.line_color", TableLabel("Line color"), true, false),
  DimensionColumn(F::Alignment, "dimension.alignment", TableLabel("Text alignment"), false, false),
  DimensionColumn(F::Uuid, "dimension.uuid", TableLabel("UUID"), false, false),
};
static_assert(Complete<F>(kDimensions));

constexpr Schema kTables[] = {
    {Id::Fixtures, "fixtures", TableLabel("Fixtures"), Row::Fixture, kFixture, true},
    {Id::Trusses, "trusses", TableLabel("Trusses"), Row::Truss, kTruss, true},
    {Id::Supports, "supports", TableLabel("Supports"), Row::Support, kSupport, true},
    {Id::SceneObjects, "scene_objects", TableLabel("Objects"), Row::SceneObject, kSceneObject, true},
    {Id::Layers, "layers", TableLabel("Layers"), Row::Layer, kLayer, false},
    {Id::Classes, "classes", TableLabel("Classes"), Row::Class, kClasses, false, kClassesEssential},
    {Id::Positions, "positions", TableLabel("Hang Positions"), Row::Position, kPositions, false, kPositionsEssential},
    {Id::FocusPoints, "focus_points", TableLabel("Focus Points"), Row::SceneObject, kFocusPoints, true, kFocusEssential},
    {Id::VideoDevices, "video_devices", TableLabel("Video"), Row::SceneObject, kVideoDevices, true, kVideoEssential},
    {Id::Dimensions, "dimensions", TableLabel("Dimensions"), Row::Dimension, kDimensions, true},
};
} // namespace

std::span<const Schema> Registry() { return kTables; }

const Schema *FindSchema(std::string_view id) {
  for (const auto &schema : Registry())
    if (id == schema.key)
      return &schema;
  return nullptr;
}

const Schema &GetSchema(Id id) {
  for (const auto &schema : Registry())
    if (id == schema.id)
      return schema;
  std::terminate();
}

const Column *FindColumn(const Schema &schema, std::string_view id) {
  for (const auto &column : schema.columns)
    if (id == column.id)
      return &column;
  return nullptr;
}

const Column *FindModelColumn(const Schema &schema, int index) {
  for (const auto &column : schema.columns)
    if (index == column.modelIndex)
      return &column;
  return nullptr;
}

std::vector<PresentedColumn> ResolvePresentation(
    const Schema &schema, std::span<const ColumnPreference> preferences) {
  std::vector<PresentedColumn> result;
  result.reserve(schema.columns.size());
  const auto append = [&](const Column &column, const ColumnPreference *pref) {
    if (std::any_of(result.begin(), result.end(), [&](const auto &entry) {
          return entry.column == &column;
        }))
      return;
    const int width = pref && pref->width && *pref->width > 0
                          ? std::clamp(*pref->width, kMinWidth, kMaxWidth)
                          : column.width;
    result.push_back({&column, width,
                      column.required || (pref ? pref->visible.value_or(column.visible) : column.visible)});
  };
  for (const auto &pref : preferences)
    if (const auto *column = FindColumn(schema, pref.id))
      append(*column, &pref);
  for (const auto &column : schema.columns)
    append(column, nullptr);
  if (!result.empty() && std::none_of(result.begin(), result.end(),
                                      [](const auto &entry) { return entry.visible; })) {
    if (!preferences.empty())
      return ResolvePresentation(schema);
    result.front().visible = true;
  }
  return result;
}
} // namespace perastage::tables
