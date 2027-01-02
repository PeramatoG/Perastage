// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "configmanager.h"
#include "fixture_identifier_values.h"
#include "fixture_patch_service.h"
#include "fixturetable/fixture_table_columns.h"
#include "organization/fixture_focus.h"
#include "organization/scene_organization.h"
#include "properties/object_property_values.h"
#include "scene_node_operations.h"
#include "table_transform_edit.h"
#include "patch/break_editor.h"
#include <wx/clrpicker.h>
#include <wx/wx.h>

namespace gui {
// Keep presentation strings as a dirty baseline only. Unedited fields always
// come from the scene, including unrounded transforms and imported identifiers.
class FixtureInstanceFields {
  using C = FixtureTableColumns::Column;
  using Reader = std::function<std::string()>;
  struct Field {
    Reader read;
    std::string initial;
    bool Changed() const { return read() != initial; }
  };
  std::map<C, Field> fields;
  patching::BreakFields patch;
  wxWindow *parent;
  wxFlexGridSizer *grid;
  enum : int { Unit = static_cast<int>(C::Count), Custom, CustomType, Pan, Tilt };

  void Track(C key, wxWindow *control, Reader read) {
    control->SetMinSize(wxSize(parent->FromDIP(90), -1));
    grid->Add(control, 1, wxEXPAND);
    fields.emplace(key, Field{read, read()});
  }
  void Text(C key, const std::string &value) {
    auto *input = new wxTextCtrl(parent, wxID_ANY, wxString::FromUTF8(value));
    Track(key, input, [input] { return input->GetValue().ToStdString(wxConvUTF8); });
  }
  void Link(C key, const std::string &current, std::map<std::string, std::string> names) {
    auto *choice = new wxChoice(parent, wxID_ANY);
    names.try_emplace(current, current);
    names[""] = _("Unassigned").ToStdString(wxConvUTF8);
    std::map<std::string, unsigned> counts;
    for (const auto &[id, name] : names) ++counts[name];
    std::vector<std::string> ids;
    for (const auto &[id, name] : names) {
      auto label = wxString::FromUTF8(name);
      if (label.empty()) label = wxString::FromUTF8(id);
      else if (!id.empty() && id != name && counts[name] > 1)
        label += " [" + wxString::FromUTF8(id) + "]";
      choice->Append(label);
      if (id == current) choice->SetSelection(ids.size());
      ids.push_back(id);
    }
    Track(key, choice, [choice, ids = std::move(ids)] { return ids.at(choice->GetSelection()); });
  }
  bool Changed(C key) const { return fields.at(key).Changed(); }
  std::string Get(C key) const { return fields.at(key).read(); }

public:
  FixtureInstanceFields(wxWindow *host, wxFlexGridSizer *layout, const MvrScene &scene,
                        const Fixture &f, const std::vector<wxString> &labels,
                        wxDataViewListCtrl &table, int row) : parent(host), grid(layout) {
    const auto label = [&](C key) { Label(labels.at(static_cast<int>(key))); };
    const auto ids = fixture_identity::Resolve(f);
    label(C::FixtureIdText);
    Text(C::FixtureIdText, ids.text);
    label(C::FixtureIdNumeric);
    Text(C::FixtureIdNumeric, std::to_string(ids.numeric));
    const auto number = [&](int key, wxString title, int value, bool present) {
      Label(title);
      Text(static_cast<C>(key), present || value ? std::to_string(value) : "");
    };
    number(Unit, _("Unit Number"), f.unitNumber, f.identifierSource && f.identifierSource->unitNumberPresent);
    number(Custom, _("Custom ID"), f.customId, f.identifierSource && f.identifierSource->customIdPresent);
    number(CustomType, _("Custom ID Type"), f.customIdType, f.identifierSource && f.identifierSource->customIdTypePresent);
    label(C::Name);
    Text(C::Name, f.instanceName);
    label(C::Function);
    Text(C::Function, f.function);
    patch.Add(parent, grid, patching::View(scene, f), labels.at(static_cast<int>(C::Universe)),
              labels.at(static_cast<int>(C::Channel)));
    for (auto key : {C::PositionX, C::PositionY, C::PositionZ,
                     C::Roll, C::Pitch, C::Yaw}) {
      label(key);
      wxVariant cell;
      table.GetValue(cell, row, static_cast<int>(key));
      Text(key, cell.GetString().ToStdString(wxConvUTF8));
    }
    const auto flag = [&](int key, wxString title, bool value) {
      Label(title);
      auto *box = new wxCheckBox(parent, wxID_ANY, "");
      box->SetValue(value);
      Track(static_cast<C>(key), box, [box] { return box->GetValue() ? "1" : "0"; });
    };
    flag(Pan, _("Invert pan"), f.dmxInvertPan);
    flag(Tilt, _("Invert tilt"), f.dmxInvertTilt);
    std::map<std::string, std::string> layers, classes, groups, focus, categories;
    for (const auto &[id, item] : scene.layers) layers[id] = item.name;
    for (const auto &[id, item] : scene.classes) classes[id] = item.name.value_or(id);
    for (const auto &[id, item] : scene.groupObjects) groups[id] = item.name;
    for (const auto &[id, item] : scene.sceneObjects)
      if (item.kind == SceneObjectKind::FocusPoint) focus[id] = item.name;
    for (auto name : {"Beam", "Blinder", "Conventional", "FX", "Hoist", "Hybrid", "Laser",
                      "LED", "Smoke", "Spot", "Strobe", "Unknown", "Video", "Wash"})
      categories[name] = name;
    label(C::Layer);
    Link(C::Layer, f.layerUuid, std::move(layers));
    label(C::Class);
    Link(C::Class, f.classing, std::move(classes));
    label(C::HangPosition);
    Link(C::HangPosition, f.position, {scene.positions.begin(), scene.positions.end()});
    label(C::Group);
    Link(C::Group, f.parentGroupUuid, std::move(groups));
    label(C::FocusPoint);
    Link(C::FocusPoint, f.focus, std::move(focus));
    label(C::Category);
    Link(C::Category, f.category, std::move(categories));
    for (auto key : {C::VisualColor, C::MvrColor}) {
      label(key);
      wxVariant cell;
      table.GetValue(cell, row, static_cast<int>(key));
      wxDataViewIconText icon;
      if (cell.GetType() == "wxDataViewIconText") icon << cell;
      wxColour color(cell.GetType() == "wxDataViewIconText" ? icon.GetText() : cell.GetString());
      auto *picker = new wxColourPickerCtrl(parent, wxID_ANY, color.IsOk() ? color : *wxWHITE);
      Track(key, picker, [picker] { return picker->GetColour().GetAsString(wxC2S_HTML_SYNTAX).ToStdString(); });
    }
  }

  void Label(const wxString &title) {
    grid->Add(new wxStaticText(parent, wxID_ANY, title), 0, wxALIGN_CENTER_VERTICAL);
  }
  void PatchMode(const MvrScene &scene, const Fixture &f) { patch.SelectMode(patching::View(scene, f)); }
  void AcceptBaseline(const MvrScene &scene, const Fixture &f) {
    patch.Accept(patching::View(scene, f));
    for (auto &[key, field] : fields) field.initial = field.read();
  }
  bool Dirty() const {
    return patch.Dirty() || std::any_of(fields.begin(), fields.end(), [](const auto &entry) { return entry.second.Changed(); });
  }
  bool VisualChanged() const { return Changed(C::VisualColor); }

  bool Stage(MvrScene &scene, const ConfigManager &config,
             const perastage::scene_identity::ObjectReference &target) const {
    auto &f = scene.fixtures.at(target.uuid);
    if (!Identifiers(f) || !Organization(scene, config, target)) return false;
    f.dmxInvertPan = Get(static_cast<C>(Pan)) == "1";
    f.dmxInvertTilt = Get(static_cast<C>(Tilt)) == "1";
    if (Changed(C::Name)) f.instanceName = Get(C::Name);
    if (Changed(C::Function)) f.function = Get(C::Function);
    if (Changed(C::Category)) {
      f.category = Get(C::Category);
      f.categorySource = "Manual";
      f.categorySourceReason.clear();
    }
    if (VisualChanged()) {
      f.visualColorHex = Get(C::VisualColor);
      f.visualColorState = FixtureProjectColorState::Present;
    }
    if (Changed(C::MvrColor)) f.mvrFixtureColorHex = Get(C::MvrColor);
    if (!patch.Stage(f)) return false;
    return Transform(scene, f, Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system")));
  }

private:
  bool Identifiers(Fixture &f) const {
    const auto unit = static_cast<C>(Unit), custom = static_cast<C>(Custom), type = static_cast<C>(CustomType);
    if (!Changed(C::FixtureIdText) && !Changed(C::FixtureIdNumeric) &&
        !Changed(unit) && !Changed(custom) && !Changed(type)) return true;
    const auto ids = fixture_identity::Resolve(f);
    f.fixtureIdText = Get(C::FixtureIdText);
    f.fixtureIdNumeric = ids.numeric;
    if (Changed(C::FixtureIdNumeric) &&
        (!fixture_identity::ParseInteger(Get(C::FixtureIdNumeric), f.fixtureIdNumeric) || f.fixtureIdNumeric < 0))
      return false;
    if (!f.identifierSource) f.identifierSource.emplace();
    auto &source = *f.identifierSource;
    if (Changed(C::FixtureIdText) || Changed(C::FixtureIdNumeric)) {
      int fallback = 0;
      fixture_identity::ParseInteger(f.fixtureIdText, fallback);
      f.fixtureId = f.fixtureIdNumeric > 0 ? f.fixtureIdNumeric : std::max(0, fallback);
    }
    source.selectionIdAtImport = f.fixtureId;
    const auto assign = [&](C key, int &value, bool &present) {
      if (!Changed(key)) return true;
      present = !Get(key).empty();
      value = 0;
      return !present || fixture_identity::ParseInteger(Get(key), value);
    };
    return assign(unit, f.unitNumber, source.unitNumberPresent) &&
           (!Changed(unit) || f.unitNumber >= 0) &&
           assign(custom, f.customId, source.customIdPresent) &&
           assign(type, f.customIdType, source.customIdTypePresent);
  }

  bool Organization(MvrScene &scene, const ConfigManager &config,
                    const perastage::scene_identity::ObjectReference &target) const {
    using namespace perastage::organization;
    const auto &access = config.GetSceneAccessIndex();
    const auto flags = config.GetSceneAccessFlags();
    const std::span targets(&target, 1);
    const auto before = [] {};
    if (Changed(C::Layer) && !perastage::object_properties::MoveToLayer(
            scene, access, flags, target, Get(C::Layer), before)) return false;
    for (auto key : {C::Class, C::HangPosition, C::Group}) {
      if (!Changed(key)) continue;
      const auto kind = key == C::Class ? OrganizationKind::Class :
                        key == C::Group ? OrganizationKind::Group : OrganizationKind::Position;
      const auto id = Get(key);
      if (flags.locked.contains({kind, id})) return false;
      const auto result = key == C::Group
          ? EditHierarchy(scene, id.empty() ? GroupAction::Remove : GroupAction::Add, targets, id, before)
          : Assign(scene, {kind, id}, targets, before);
      if (result.status != Status::Changed) return false;
    }
    return !Changed(C::FocusPoint) || SetFixtureFocus(scene, access, targets, Get(C::FocusPoint), before);
  }

  bool Transform(MvrScene &scene, const Fixture &f, Units::DistanceUnitSystem units) const {
    constexpr C positions[] = {C::PositionX, C::PositionY, C::PositionZ};
    constexpr C angles[] = {C::Yaw, C::Pitch, C::Roll};
    auto matrix = f.transform;
    auto euler = MatrixUtils::MatrixToEuler(matrix);
    bool rotate = false;
    for (unsigned i = 0; i < 3; ++i) {
      if (Changed(positions[i])) {
        const auto mm = Units::ParseDistanceToMillimeters(Get(positions[i]), units);
        if (!mm || !std::isfinite(*mm) || std::abs(*mm) > std::numeric_limits<float>::max()) return false;
        matrix.o[i] = *mm;
      }
      if (Changed(angles[i])) {
        auto text = wxString::FromUTF8(Get(angles[i])).Trim();
        if (text.EndsWith(wxString::FromUTF8("°"))) text.RemoveLast();
        double angle;
        if (!text.ToDouble(&angle) || !std::isfinite(angle) || std::abs(angle) > std::numeric_limits<float>::max()) return false;
        euler[i] = angle;
        rotate = true;
      }
    }
    if (rotate) matrix = MatrixUtils::ReplaceOrientation(matrix, MatrixUtils::EulerToMatrix(euler[0], euler[1], euler[2]));
    return !TableTransformChanged(f.transform, matrix) ||
           scene_node_operations::ApplyExactWorldTransform(scene, MvrNodeType::Fixture, f.uuid, matrix);
  }
};
} // namespace gui
