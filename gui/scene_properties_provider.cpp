// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_properties_provider.h"
#include "properties/screen_geometry.h"

#include "filesystem_path_utils.h"
#include "gdtfloader.h"
#include "layer_identity.h"
#include "mvrscene.h"
#include "organization/definition_identity.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <wx/intl.h>
#include <wx/numformatter.h>

namespace gui::sceneproperties {
namespace {
using namespace perastage;
using namespace query;
using object_properties::Availability;
using scene_identity::ObjectKind;

wxString KindLabel(ObjectKind kind, bool focus = false) {
  switch (kind) {
  case ObjectKind::Fixture: return _("Fixture");
  case ObjectKind::Truss: return _("Truss");
  case ObjectKind::Support: return _("Support");
  case ObjectKind::SceneObject: return focus ? _("Focus Point") : _("Object");
  case ObjectKind::Group: return _("Group object");
  }
  return {};
}

wxString ScopeName(const MvrScene &scene, const OrganizationReference &scope) {
  std::string name;
  wxString kind;
  switch (scope.kind) {
  case OrganizationKind::Layer:
    kind = _("Layer");
    if (const auto *layer = layerdomain::FindLayer(scene, scope.uuid)) name = layer->name;
    break;
  case OrganizationKind::Class:
    kind = _("Class");
    if (auto it = scene.classes.find(scope.uuid); it != scene.classes.end()) name = it->second.name.value_or("");
    break;
  case OrganizationKind::Position:
    kind = _("Hang Position");
    if (auto it = scene.positions.find(scope.uuid); it != scene.positions.end()) name = it->second;
    break;
  case OrganizationKind::Group:
    kind = _("Group object");
    if (auto it = scene.groupObjects.find(scope.uuid); it != scene.groupObjects.end()) name = it->second.name;
    break;
  }
  return wxString::Format("%s / %s [%s]", kind, wxString::FromUTF8(name), wxString::FromUTF8(scope.uuid));
}

wxString Protection(const MvrScene &scene, const scene_access::Rejection &rejection) {
  if (rejection.scope) return wxString::Format(_("Locked by %s"), ScopeName(scene, *rejection.scope));
  switch (rejection.reason) {
  case scene_access::Denial::Provisional: return _("Placement has not been confirmed.");
  case scene_access::Denial::UnresolvedOwnership: return _("Unresolved scene ownership");
  case scene_access::Denial::RetainedDescendant: return _("Contains retained MVR elements");
  default: return _("The selection contains protected scene elements.");
  }
}

wxString AvailabilityLabel(Availability availability) {
  switch (availability) {
  case Availability::Value: return {};
  case Availability::Mixed: return _("Mixed values");
  case Availability::Unassigned: return _("Unassigned");
  case Availability::Missing: return _("Missing value or reference");
  case Availability::Legacy: return _("Legacy label");
  case Availability::Ambiguous: return _("Ambiguous reference");
  case Availability::Invalid: return _("Invalid value");
  case Availability::Unavailable: return _("Provider data unavailable");
  }
  return {};
}

wxString WithUnit(const wxString &title, Dimension dimension, DisplayUnits units) {
  wxString suffix;
  switch (dimension) {
  case Dimension::Distance: suffix = wxString::FromUTF8(Units::DistanceUnitSuffix(units.distance)); break;
  case Dimension::Mass: suffix = wxString::FromUTF8(Units::WeightUnitSuffix(units.weight)); break;
  case Dimension::Angle: suffix = wxString::FromUTF8("\xC2\xB0"); break;
  default: return title;
  }
  return wxString::Format("%s (%s)", title, suffix);
}

double DisplayNumber(double canonical, Dimension dimension, DisplayUnits units) {
  if (dimension == Dimension::Distance) return Units::DistanceMillimetersToDisplay(canonical, units.distance);
  if (dimension == Dimension::Mass) return Units::WeightKilogramsToDisplay(canonical, units.weight);
  return canonical;
}
int Precision(Dimension dimension) { return dimension == Dimension::Angle ? 2 : 3; }

properties::ReferenceChoice Choices(const MvrScene &scene, const scene_access::Flags &flags,
                                    OrganizationKind kind) {
  std::vector<std::pair<std::string, std::string>> definitions;
  organization::DefinitionIdentityLabels labels;
  const auto add = [&](const std::string &uuid, const std::string &name) {
    definitions.emplace_back(name, uuid);
    labels.Add(uuid, name);
  };
  if (kind == OrganizationKind::Class) {
    for (const auto &[uuid, item] : scene.classes) add(uuid, item.name.value_or(""));
  } else if (kind == OrganizationKind::Layer) {
    for (const auto &[uuid, layer] : scene.layers) add(uuid, layer.name);
  } else {
    for (const auto &[uuid, name] : scene.positions) add(uuid, name);
  }
  std::ranges::sort(definitions);
  properties::ReferenceChoice options;
  if (kind != OrganizationKind::Layer) options.options.push_back({_("Unassigned"), std::string{}});
  std::map<wxString, std::size_t> layerLabels;
  for (const auto &[name, uuid] : definitions) {
    const bool locked = flags.locked.contains({kind, uuid});
    auto label = name.empty() ? _("Unnamed") : wxString::FromUTF8(name);
    if (kind == OrganizationKind::Layer) {
      auto &number = layerLabels[label];
      ++number;
      if (labels.NameIsDuplicate(name) || number > 1) label = wxString::Format("%s (%zu)", label, number);
    } else if (name.empty() || labels.NameIsDuplicate(name) || label == _("Unassigned")) {
      label += " [" + wxString::FromUTF8(labels.Disambiguator(uuid)) + "]";
    }
    if (locked) label = wxString::Format(_("%s (locked)"), label);
    options.options.push_back({label, locked ? std::nullopt : std::optional(uuid)});
  }
  return options;
}

properties::ReferenceChoice FocusChoices(const MvrScene &scene) {
  std::vector<std::pair<std::string, std::string>> definitions;
  organization::DefinitionIdentityLabels labels;
  for (const auto &[uuid, object] : scene.sceneObjects) {
    if (object.kind != SceneObjectKind::FocusPoint) continue;
    definitions.emplace_back(object.name, uuid);
    labels.Add(uuid, object.name);
  }
  std::ranges::sort(definitions);
  properties::ReferenceChoice choice;
  choice.options.push_back({_("None"), std::string{}});
  for (const auto &[name, uuid] : definitions) {
    auto label = name.empty() ? _("Unnamed") : wxString::FromUTF8(name);
    if (name.empty() || labels.NameIsDuplicate(name) || label == _("None"))
      label += " [" + wxString::FromUTF8(labels.Disambiguator(uuid)) + "]";
    choice.options.push_back({label, uuid});
  }
  return choice;
}

wxString OriginInfo(Origin origin) {
  wxString result;
  const auto append = [&](Origin source, const wxString &name) {
    if ((static_cast<unsigned>(source) & static_cast<unsigned>(origin)) == 0) return;
    if (!result.empty()) result += ", ";
    result += name;
  };
  append(Origin::Mvr, "MVR");
  append(Origin::Gdtf, "GDTF");
  append(Origin::Project, _("Project metadata"));
  append(Origin::Computed, _("Computed"));
  return result;
}

std::size_t Section(Category category) {
  switch (category) {
  case Category::Identity: return 0;
  case Category::Organization: return 1;
  case Category::Transform: return 2;
  case Category::Patch:
  case Category::Resource: return 3;
  case Category::Physical: return 4;
  case Category::Appearance: return 5;
  }
  return 0;
}
} // namespace

properties::ReferenceChoice LayerChoices(const MvrScene &scene, const perastage::scene_access::Flags &flags) {
  return Choices(scene, flags, perastage::query::OrganizationKind::Layer);
}

properties::Sheet Build(const MvrScene &scene, const Projection &projection,
                        const scene_access::Flags &flags, DisplayUnits units) {
  properties::Sheet sheet;
  if (projection.selection.empty()) {
    sheet.title = _("No objects selected");
    return sheet;
  }
  std::array<properties::Section, 7> sections{{
      {_("General"), {}, "general"}, {_("Organization"), {}, "organization"},
      {_("Transform (World)"), {}, "transform"}, {_("DMX and GDTF"), {}, "resource", true},
      {_("Physical and Rigging"), {}, "physical", true}, {_("Appearance"), {}, "appearance", true},
      {_("Advanced MVR"), {}, "advanced", true}}};
  const auto &first = projection.selection.front();
  const bool single = projection.selection.size() == 1;
  const bool focus = single && first.kind == ObjectKind::SceneObject &&
      scene.sceneObjects.at(first.uuid).kind == SceneObjectKind::FocusPoint;
  if (single) {
    const auto name = query::ReadProperty(scene, first, "object.name");
    sheet.title = KindLabel(first.kind, focus);
    if (first.kind == ObjectKind::SceneObject) {
      const auto kind = scene.sceneObjects.at(first.uuid).kind;
      if (kind == SceneObjectKind::VideoScreen) sheet.title = _("Video Screen");
      if (kind == SceneObjectKind::Projector) sheet.title = _("Projector");
    }
    if (const auto *text = std::get_if<std::string>(&name.value); text && !text->empty())
      sheet.title += " / " + wxString::FromUTF8(*text);
    sections[6].rows.push_back({-2, _("UUID"), wxString::FromUTF8(first.uuid), false,
                                false, {}, "object.uuid"});
  } else {
    sheet.title = wxString::Format(_("%zu objects selected"), projection.selection.size());
    std::array<std::size_t, 5> counts{};
    for (const auto &ref : projection.selection) ++counts[static_cast<std::size_t>(ref.kind)];
    for (std::size_t i = 0; i < counts.size(); ++i) {
      if (!counts[i]) continue;
      if (!sheet.summary.empty()) sheet.summary += ", ";
      sheet.summary += wxString::Format("%s %zu", KindLabel(static_cast<ObjectKind>(i)), counts[i]);
    }
  }
  const wxString reason = projection.rejection ? Protection(scene, *projection.rejection) : wxString{};
  if (!reason.empty()) {
    if (!sheet.summary.empty()) sheet.summary += " / ";
    if (!single) sheet.summary += wxString::Format(_("%zu protected"), projection.protectedCount) + " / ";
    sheet.summary += reason;
  }
  if (projection.hiddenCount) {
    if (!sheet.summary.empty()) sheet.summary += " / ";
    sheet.summary += wxString::Format(_("%zu hidden"), projection.hiddenCount);
    if (projection.hiddenBy)
      sheet.summary += " / " + wxString::Format(_("Hidden by %s"), ScopeName(scene, *projection.hiddenBy));
  }
  const auto registry = query::Properties();
  std::optional<properties::Row> fixtureMode;
  std::vector<properties::Row> identifiers;
  for (const auto &field : projection.fields) {
    const auto &descriptor = *field.descriptor;
    const auto label = [&] {
      if (descriptor.id == "rigging.load_source") return _("Load source");
      if (descriptor.id == "rigging.capacity_source") return _("Capacity source");
      if (descriptor.id == "dmx.addresses") return _("Addresses (Break / Address)");
      if (descriptor.id == "object.unit_number") return _("Unit Number");
      return wxGetTranslation(wxString::FromUTF8(descriptor.label));
    }();
    properties::Row row{static_cast<int>(field.descriptor - registry.data()),
        WithUnit(label, descriptor.dimension, units), wxString{}, field.editable,
        false, {.decimals = Precision(descriptor.dimension)}, std::string(descriptor.id)};
    if (const auto axis = TranslationAxis(descriptor.id)) {
      constexpr const char *labels[] = {"X", "Y", "Z"};
      row.compactGroup = WithUnit(_("Position"), Dimension::Distance, units);
      row.compactLabel = wxString::FromUTF8(labels[*axis]);
    } else if (const auto rotation = RotationComponent(descriptor.id)) {
      row.compactGroup = WithUnit(_("Rotation"), Dimension::Angle, units);
      const wxString labels[] = {_("Yaw"), _("Pitch"), _("Roll")};
      row.compactLabel = labels[*rotation];
    }
    const bool identifier = descriptor.id == "fixture.id" || descriptor.id == "object.unit_number";
    if (identifier && single) {
      row.compactGroup = _("Identifiers");
      row.compactLabel = label;
    }
    const bool patchAddress = descriptor.id == "dmx.universe" || descriptor.id == "dmx.channel";
    if (patchAddress || descriptor.id == "dmx.footprint") {
      row.compactGroup = _("DMX address");
      row.compactLabel = label;
      row.stepper = patchAddress;
      row.editable = single && patchAddress && !projection.protectedCount &&
          (field.availability == Availability::Value || field.availability == Availability::Unassigned);
    }
    if (!row.editable) row.reason = (reason.empty() ? _("Read only") : reason) + "\n";
    row.reason += OriginInfo(descriptor.origin);
    if (descriptor.id == "electrical.power")
      row.reason += "\n" + _("Use GDTF definition in Edit Fixture to correct input power.");
    if (row.editable && !descriptor.referenceKind)
      row.reason += "\n" + _("Press Enter to apply or Esc to cancel.");
    if (row.editable && row.stepper && !row.compactGroup.empty())
      row.reason += "\n" + _("Use the arrows to step the committed value.");
    const auto status = AvailabilityLabel(field.availability);
    row.hint = status;
    if (!field.detail.empty()) row.hint += " / " + wxString::FromUTF8(field.detail);
    if (const auto *number = std::get_if<double>(&field.value)) {
      row.value = DisplayNumber(*number, descriptor.dimension, units);
    } else if (const auto *integer = std::get_if<std::int64_t>(&field.value)) {
      row.value = *integer;
    } else if (const auto *string = std::get_if<std::string>(&field.value)) {
      row.value = wxString::FromUTF8(*string);
      if (descriptor.type == ValueType::Color && !string->empty()) {
        const wxColour color(wxString::FromUTF8(string->starts_with('#') ? *string : "#" + *string));
        if (color.IsOk()) row.swatch = color;
      }
      if (string->empty()) row.hint = _("Empty text");
    } else if (const auto *reference = std::get_if<ReferenceValue>(&field.value)) {
      row.value = wxString::FromUTF8(descriptor.id == "layer.reference" ? reference->name
          : reference->name + " [" + reference->reference.uuid + "]");
    } else if (!row.editable && row.compactGroup.empty()) {
      row.value = row.hint;
    }
    if (descriptor.type == ValueType::Color && row.editable) {
      row.value = row.swatch.value_or(*wxBLACK);
      row.swatch.reset();
    }
    if (descriptor.id == "fixture.focus.reference") {
      const auto *uuid = std::get_if<std::string>(&field.value);
      if (uuid) row.value = wxString::FromUTF8(scene.sceneObjects.at(*uuid).name);
      if (field.editable) {
        auto choice = FocusChoices(scene);
        choice.placeholder = row.hint;
        if (uuid) choice.selected = *uuid;
        if (field.availability == Availability::Unassigned) choice.selected = std::string{};
        row.value = std::move(choice);
      }
    }
    if (field.editable && descriptor.referenceKind) {
      auto choices = Choices(scene, flags, *descriptor.referenceKind);
      choices.placeholder = status.empty() ? _("Select assignment") : row.hint;
      if (const auto *ref = std::get_if<ReferenceValue>(&field.value)) choices.selected = ref->reference.uuid;
      if (field.availability == Availability::Unassigned) choices.selected = std::string{};
      row.value = std::move(choices);
    }
    if (descriptor.id == "dmx.mode" && single && first.kind == ObjectKind::Fixture && !projection.protectedCount) {
      const auto &fixture = scene.fixtures.at(first.uuid);
      if (!fixture.gdtfSpec.empty()) {
        const auto path = PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec, PathUtils::PathFromUtf8(scene.basePath));
        const auto modes = ReadGdtfModeChoices(PathUtils::PathToUtf8(path));
        properties::ReferenceChoice choice;
        choice.placeholder = fixture.gdtfMode.empty() ? _("Select mode") : wxString::FromUTF8(fixture.gdtfMode);
        if (!fixture.gdtfMode.empty()) choice.selected = fixture.gdtfMode;
        for (const auto &mode : modes)
          if (!mode.empty() && std::ranges::count(modes, mode) == 1)
            choice.options.push_back({wxString::FromUTF8(mode), mode});
        if (!choice.options.empty()) {
          row.value = std::move(choice);
          row.editable = true;
          row.reason = OriginInfo(descriptor.origin);
        }
      }
    }
    if (identifier && single)
      identifiers.push_back(std::move(row));
    else if (descriptor.id == "dmx.mode" && single && first.kind == ObjectKind::Fixture)
      fixtureMode = std::move(row);
    else
      sections[descriptor.id == "object.unit_number" ? 6 : Section(descriptor.category)].rows.push_back(std::move(row));
  }
  if (single && first.kind == ObjectKind::SceneObject) {
    const auto &object = scene.sceneObjects.at(first.uuid);
    if (const auto sizes = screen::Measure(object)) {
      // Keep screen dimensions above the collapsible property sections.
      auto &geometry = sheet.sections.emplace_back(properties::Section{_("Geometry"), {}});
      sheet.startAtTopOnSelection = true;
      const std::array labels{_("Width"), _("Height"), _("Depth")};
      for (int i = 0; i < 3; ++i) {
        properties::Row row{kScreenWidth - i, WithUnit(labels[i], Dimension::Distance, units),
          Units::DistanceMillimetersToDisplay((*sizes)[i] * 1000, units.distance),
          !projection.protectedCount};
        row.number.geometryUnits = units.distance;
        row.number.decimals = Units::GeometryDecimals(units.distance);
        row.number.minimum = Units::DistanceMillimetersToDisplay(10, units.distance);
        row.number.maximum = Units::DistanceMillimetersToDisplay(1000000, units.distance);
        row.number.increment = 0.01;
        geometry.rows.push_back(std::move(row));
      }
    } else if (object.kind == SceneObjectKind::VideoScreen) {
      sheet.sections.push_back({_("Geometry"), {{kScreenWidth, _("Video Screen"), _("Provider data unavailable"), false}}});
    }
  }
  auto &general = sections[0].rows;
  general.insert(general.end(), std::make_move_iterator(identifiers.begin()),
                 std::make_move_iterator(identifiers.end()));
  if (fixtureMode) sections[3].rows.insert(sections[3].rows.begin(), std::move(*fixtureMode));
  if (single && first.kind == ObjectKind::SceneObject && scene.sceneObjects.at(first.uuid).video)
    sections[3].rows.push_back({kEditVideoSources, _("Edit video sources"),
        properties::Action{"edit"}, !projection.protectedCount, false, {}, "video.sources.edit"});
  for (auto &section : sections)
    if (!section.rows.empty()) sheet.sections.push_back(std::move(section));
  return sheet;
}

std::optional<perastage::query::PropertyValue> ParseEdit(
    const perastage::object_properties::Field &field, const wxString &text, DisplayUnits units) {
  if (!field.editable) return {};
  if (field.descriptor->type == ValueType::Text) return PropertyValue{std::string(text.ToUTF8())};
  if (field.descriptor->type != ValueType::Number || text.empty()) return {};
  const auto dimension = field.descriptor->dimension;
  double display;
  if (!wxNumberFormatter::FromString(text, &display)) {
    if (dimension != Dimension::Distance) return {};
    const auto parsed = Units::ParseDistanceToMillimeters(std::string(text.ToUTF8()), units.distance);
    if (!parsed) return {};
    display = Units::DistanceMillimetersToDisplay(*parsed, units.distance);
  }
  if (!std::isfinite(display)) return {};
  if (const auto *canonical = std::get_if<double>(&field.value)) {
    double rounded;
    const auto formatted = wxNumberFormatter::ToString(DisplayNumber(*canonical, dimension, units),
                                                        Precision(dimension), wxNumberFormatter::Style_None);
    if (wxNumberFormatter::FromString(formatted, &rounded) && display == rounded) return PropertyValue{*canonical};
  }
  if (dimension == Dimension::Distance) display = Units::DistanceDisplayToMillimeters(display, units.distance);
  if (dimension == Dimension::Mass) display = Units::WeightDisplayToKilograms(display, units.weight);
  return PropertyValue{display};
}

perastage::object_properties::Footprint CachedFootprints(const MvrScene &scene) {
  return [base = scene.basePath, cache = std::map<std::pair<std::string, std::string>, int>{}]
      (const Fixture &fixture) mutable -> std::optional<int> {
    if (fixture.gdtfSpec.empty() || fixture.gdtfMode.empty()) return {};
    auto [entry, added] = cache.try_emplace({fixture.gdtfSpec, fixture.gdtfMode}, -1);
    if (added) {
      const auto path = PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec, PathUtils::PathFromUtf8(base));
      entry->second = FindCachedGdtfModeChannelCount(PathUtils::PathToUtf8(path), fixture.gdtfMode);
    }
    return entry->second < 0 ? std::nullopt : std::optional(entry->second);
  };
}
} // namespace gui::sceneproperties
