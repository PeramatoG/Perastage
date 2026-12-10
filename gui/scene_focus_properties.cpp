// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_focus_properties.h"

#include "focus/fixture_pose.h"
#include "properties_panel.h"
#include <wx/intl.h>
#include <wx/numformatter.h>

namespace gui::sceneproperties {
namespace {
wxString PoseStatus(perastage::focus::Status status) {
  using perastage::focus::Status;
  switch (status) {
  case Status::Disabled: return _("Disabled");
  case Status::NoTarget: return _("Unassigned");
  case Status::MissingTarget: return _("Missing Focus Point");
  case Status::Excluded: return _("Excluded by focusing preferences");
  case Status::Aimed: return _("Aimed at the Focus Point");
  case Status::Partial: return _("Aimed with one axis");
  case Status::WholeModel: return _("Whole-model rotation");
  case Status::Unreachable: return _("Target outside movement range");
  case Status::Ambiguous: return _("Ambiguous emission geometry");
  case Status::Invalid: return _("Invalid aiming geometry");
  case Status::Unsupported: return _("No supported articulation");
  }
  return {};
}
} // namespace

void AppendFocusPose(properties::Sheet &sheet, const perastage::focus::Pose &pose,
                     const std::string &targetUuid) {
  properties::Section section{_("Focus orientation"), {}, "focus.orientation", true};
  const auto row = [&](const char *id, const wxString &name, const wxString &value) {
    section.rows.push_back({.id = -1, .label = name, .value = value, .key = id});
  };
  const auto angle = [&](const char *id, const wxString &name, std::optional<float> degrees) {
    if (degrees) row(id, name, wxNumberFormatter::ToString(*degrees, 1) + wxString::FromUTF8("°"));
  };
  row("focus.status", _("Evaluation status"), PoseStatus(pose.status));
  row("focus.target.uuid", _("Focus Point UUID"), wxString::FromUTF8(targetUuid));
  angle("focus.pan", _("Pan"), pose.panDegrees);
  angle("focus.tilt", _("Tilt"), pose.tiltDegrees);
  angle("focus.error", _("Aiming error"), pose.errorDegrees);
  sheet.sections.push_back(std::move(section));
}
} // namespace gui::sceneproperties
