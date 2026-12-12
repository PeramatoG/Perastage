// This file is part of Perastage. License: GPL-3.0-or-later.
#include "viewer2dpanel.h"

#include "configmanager.h"
#include "mainwindow.h"
#include "ui_render_size.h"
#include "layout_view_projection.h"
#include "uuidutils.h"
#include "viewer2d_coordinate_math.h"
#include "../viewer_common/dimension_overlay.h"

#include <wx/choicdlg.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/button.h>
#include <wx/utils.h>
#include <wx/clrpicker.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

namespace {

using dimensions::Kind;
using dimensions::LinearDimension;
using dimensions::Point;
using dimensions::Stage;

wxArrayString KindLabels() {
  wxArrayString choices;
  choices.Add(_("Horizontal"));
  choices.Add(_("Vertical"));
  choices.Add(_("Aligned"));
  return choices;
}

double ScreenDistance(Point point, dimensions::Segment line) {
  const double dx = line.second[0] - line.first[0];
  const double dy = line.second[1] - line.first[1];
  const double norm = dx * dx + dy * dy;
  const double x = point[0] - line.first[0], y = point[1] - line.first[1];
  const double t = norm > 0 ? std::clamp((x * dx + y * dy) / norm, 0.0, 1.0) : 0;
  return std::hypot(x - t * dx, y - t * dy);
}

void EditDimension(wxWindow &owner, const LinearDimension &original) {
  auto &config = ConfigManager::Get();
  const auto epoch = config.GetSceneEpoch();
  const auto revision = config.CaptureDirtyState().revision;
  const auto expected = config.GetValue(dimensions::kProjectKey);
  auto document = dimensions::Read(expected);
  const auto index = std::ranges::find(document.records, original.id, &LinearDimension::id);
  if (!document.supported || index == document.records.end() || *index != original) return;

  wxDialog dialog(&owner, wxID_ANY, _("Dimension Properties"));
  auto *root = new wxBoxSizer(wxVERTICAL);
  auto *grid = new wxFlexGridSizer(2, 6, 8);
  grid->AddGrowableCol(1);
  const auto add = [&](const wxString &name, wxWindow *control) {
    grid->Add(new wxStaticText(&dialog, wxID_ANY, name), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(control, 1, wxEXPAND);
  };
  auto *kind = new wxChoice(&dialog, wxID_ANY, wxDefaultPosition, wxDefaultSize, KindLabels());
  kind->SetSelection(static_cast<int>(original.kind));
  add(_("Type"), kind);
  wxArrayString planes;
  for (const auto *name : {"XY", "XZ", "YZ"}) planes.Add(wxString::FromUTF8(name));
  auto *plane = new wxChoice(&dialog, wxID_ANY, wxDefaultPosition, wxDefaultSize, planes);
  plane->SetSelection(static_cast<int>(original.plane));
  add(_("Plane"), plane);
  const auto number = [&](const wxString &name, double value, double minimum, double maximum,
                          int digits, double step) {
    auto *control = new wxSpinCtrlDouble(&dialog, wxID_ANY, {}, wxDefaultPosition, wxDefaultSize,
                                       wxSP_ARROW_KEYS, minimum, maximum, value, step);
    control->SetDigits(digits);
    add(name, control);
    return control;
  };
  const wxString names[] = {_("X (m)"), _("Y (m)"), _("Z (m)")};
  std::array<wxSpinCtrlDouble *, 6> endpoint{};
  for (int i = 0; i < 6; ++i) {
    const auto &point = i < 3 ? original.first : original.second;
    endpoint[i] = number(wxString::Format(_("%s (%s)"),
        i < 3 ? _("First point") : _("Second point"), names[i % 3]),
        point[i % 3], -dimensions::kCoordinateLimit, dimensions::kCoordinateLimit, 6, 0.01);
  }
  auto *offset = number(_("Line offset (m)"), original.offset, -dimensions::kCoordinateLimit,
                         dimensions::kCoordinateLimit, 6, 0.01);
  wxArrayString units;
  units.Add(_("Project units"));
  units.Add(_("Metric"));
  units.Add(_("Imperial"));
  auto *unit = new wxChoice(&dialog, wxID_ANY, wxDefaultPosition, wxDefaultSize, units);
  unit->SetSelection(static_cast<int>(original.units));
  add(_("Units"), unit);
  auto *precision = number(_("Decimal places"), original.precision, 0, 6, 0, 1);
  auto *size = number(_("Text size (pt)"), original.textSize, 3, 72, 1, 0.5);
  auto *width = number(_("Line width (pt)"), original.lineWidth, 0.1, 10, 2, 0.1);
  const auto color = [&](const wxString &name, dimensions::Color value) {
    auto *picker = new wxColourPickerCtrl(&dialog, wxID_ANY, wxColour(value[0], value[1], value[2]));
    add(name, picker);
    return picker;
  };
  auto *textColor = color(_("Text color"), original.textColor);
  auto *lineColor = color(_("Line color"), original.lineColor);
  auto *distance = new wxStaticText(&dialog, wxID_ANY, {});
  add(_("Measured distance"), distance);
  auto *visible = new wxCheckBox(&dialog, wxID_ANY, _("Visible"));
  visible->SetValue(original.visible);
  root->Add(grid, 1, wxEXPAND | wxALL, 10);
  root->Add(visible, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
  auto *buttons = new wxStdDialogButtonSizer;
  auto *ok = new wxButton(&dialog, wxID_OK);
  auto *remove = new wxButton(&dialog, wxID_DELETE, _("Delete"));
  buttons->AddButton(ok);
  buttons->AddButton(new wxButton(&dialog, wxID_CANCEL));
  buttons->Add(remove, 0, wxALIGN_CENTER_VERTICAL);
  buttons->Realize();
  root->Add(buttons, 0, wxEXPAND | wxALL, 8);
  dialog.SetSizerAndFit(root);
  remove->Bind(wxEVT_BUTTON, [&dialog](wxCommandEvent &) { dialog.EndModal(wxID_DELETE); });

  const auto defaultUnits = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto read = [&] {
    auto value = original;
    value.kind = static_cast<Kind>(kind->GetSelection());
    value.plane = static_cast<dimensions::Plane>(plane->GetSelection());
    const auto applyNumber = [](wxSpinCtrlDouble &control, double previous) {
      double displayed = 0;
      const auto initial = wxString::Format("%.*f", control.GetDigits(), previous);
      if (control.GetTextValue() == initial) return previous;
      return control.GetTextValue().ToDouble(&displayed) ? displayed : control.GetValue();
    };
    for (int axis = 0; axis < 3; ++axis) {
      value.first[axis] = applyNumber(*endpoint[axis], original.first[axis]);
      value.second[axis] = applyNumber(*endpoint[3 + axis], original.second[axis]);
    }
    value.offset = applyNumber(*offset, original.offset);
    value.units = static_cast<dimensions::Units>(unit->GetSelection());
    value.precision = static_cast<int>(precision->GetValue());
    value.textSize = applyNumber(*size, original.textSize);
    value.lineWidth = applyNumber(*width, original.lineWidth);
    const auto rgb = [](wxColour c) { return dimensions::Color{c.Red(), c.Green(), c.Blue()}; };
    value.textColor = rgb(textColor->GetColour());
    value.lineColor = rgb(lineColor->GetColour());
    value.visible = visible->GetValue();
    return value;
  };
  const auto refresh = [&] {
    const auto value = read();
    const auto measured = dimensions::Measure(value);
    distance->SetLabel(measured ? wxString::FromUTF8(dimensions::Format(
        measured->metres, value.units, value.precision, defaultUnits)) : wxString{});
    ok->Enable(dimensions::Valid(value));
  };
  dialog.Bind(wxEVT_CHOICE, [&](wxCommandEvent &e) { refresh(); e.Skip(); });
  dialog.Bind(wxEVT_TEXT, [&](wxCommandEvent &e) { refresh(); e.Skip(); });
  refresh();
  const int result = dialog.ShowModal();
  if (config.GetSceneEpoch() != epoch || config.CaptureDirtyState().revision != revision) return;
  if (result == wxID_DELETE) document.records.erase(index);
  else if (result == wxID_OK) {
    auto value = read();
    if (!dimensions::Valid(value) || value == *index) return;
    *index = std::move(value);
  } else return;
  config.CommitDimensionMutation(expected, dimensions::Write(document),
      result == wxID_DELETE ? "Delete dimension" : "Edit dimension");
}

} // namespace

void Viewer2DPanel::SetShowDimensions(bool show) {
  if (m_showDimensions == show) return;
  m_showDimensions = show;
  if (!show) ClearDimensionGesture();
  RequestRepaint();
}

void Viewer2DPanel::ClearDimensionGesture(bool disable) {
  m_dimensionGesture.Cancel();
  if (disable && m_dimensionKind) {
    m_dimensionKind.reset();
    SetCursor(wxCursor(wxCURSOR_ARROW));
    if (auto *window = MainWindow::Instance())
      window->SyncViewportToolToggleState(m_measureToolState.enabled, m_measureToolState.mode);
  }
  RequestRepaint();
}

void Viewer2DPanel::ChooseDimensionTool() {
  if (!viewer_common::DimensionPlane(static_cast<int>(m_view))) return;
  if (m_placementSession.IsActive() || m_linePointSelectionSession.IsActive()) return;
  auto &config = ConfigManager::Get();
  const auto plane = static_cast<dimensions::Plane>(m_view);
  auto choices = KindLabels();
  const auto &records = viewer_common::DimensionSnapshot(config).records;
  const bool hasDimensions = std::ranges::any_of(records, [&](const auto &d) { return d.plane == plane; });
  const bool hasMeasurement = m_measureToolState.hasCommittedTarget;
  const int editChoice = hasDimensions ? static_cast<int>(choices.size()) : wxNOT_FOUND;
  if (hasDimensions) choices.Add(_("Edit an existing dimension"));
  const int convertChoice = hasMeasurement ? static_cast<int>(choices.size()) : wxNOT_FOUND;
  if (hasMeasurement) choices.Add(_("Create Dimension from Measurement"));
  const auto measurement = m_measureToolState;
  const auto epoch = config.GetSceneEpoch();
  wxSingleChoiceDialog dialog(this, _("Choose a dimension type"), _("Dimension Tool"), choices);
  if (dialog.ShowModal() != wxID_OK || config.GetSceneEpoch() != epoch) return;
  if (dialog.GetSelection() == editChoice) {
    wxArrayString names;
    std::vector<LinearDimension> available;
    const auto system = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
    for (const auto &d : viewer_common::DimensionSnapshot(config).records) {
      if (d.plane != plane) continue;
      available.push_back(d);
      names.Add(wxString::Format(_("%s (%s)"), KindLabels()[static_cast<int>(d.kind)],
          wxString::FromUTF8(dimensions::Format(dimensions::Measure(d)->metres, d.units, d.precision, system))));
    }
    wxSingleChoiceDialog existing(this, _("Choose a dimension"), _("Dimension Tool"), names);
    if (existing.ShowModal() == wxID_OK && config.GetSceneEpoch() == epoch)
      EditDimension(*this, available[existing.GetSelection()]);
    return;
  }
  SetMeasureToolEnabled(false);
  SetShowDimensions(true);
  m_dimensionKind = dialog.GetSelection() == convertChoice ? Kind::Aligned : static_cast<Kind>(dialog.GetSelection());
  if (dialog.GetSelection() == convertChoice) {
    const auto world = [](const std::array<float, 3> &p) -> dimensions::World {
      return {p[0], p[1], p[2]};
    };
    m_dimensionGesture.Begin(Kind::Aligned, plane, world(measurement.anchorMeasureWorld));
    if (!m_dimensionGesture.SetSecondPoint(world(measurement.committedTargetMeasureWorld)))
      m_dimensionGesture.Cancel();
  }
  m_dimensionEpoch = ConfigManager::Get().GetSceneEpoch();
  SetCursor(wxCursor(wxCURSOR_CROSS));
  SetFocus();
}

bool Viewer2DPanel::DimensionActive() {
  if (m_dimensionKind && m_dimensionEpoch != ConfigManager::Get().GetSceneEpoch())
    ClearDimensionGesture();
  return m_dimensionKind.has_value() && viewer_common::DimensionPlane(static_cast<int>(m_view)).has_value();
}

bool Viewer2DPanel::HandleDimensionPointer(const wxPoint &position, bool click) {
  if (!DimensionActive()) return false;
  const auto size = ResolveRenderSize(this);
  const auto logical = GetClientSize();
  if (!size.IsValid() || logical.x <= 0 || logical.y <= 0) return true;
  const Point pixel{position.x * static_cast<double>(size.width) / logical.x,
                    position.y * static_cast<double>(size.height) / logical.y};
  const viewer2d::CoordinateTransform camera{size.width, size.height, m_zoom, m_offsetX, m_offsetY, m_view};
  const auto bounds = viewer2d::ResolveLayoutProjectionBounds(camera, std::nullopt);
  if (!bounds) return true;
  auto &config = ConfigManager::Get();
  const auto plane = static_cast<dimensions::Plane>(m_view);
  dimensions::World p = dimensions::AtDepth(
      {std::lerp(bounds->left, bounds->right, pixel[0] / size.width),
       std::lerp(bounds->top, bounds->bottom, pixel[1] / size.height)}, plane, 0);
  const Stage stage = m_dimensionGesture.CurrentStage();
  if (click && stage != Stage::Offset && wxGetKeyState(WXK_CONTROL)) {
    const wxPoint hit(static_cast<int>(std::lround(pixel[0])), static_cast<int>(std::lround(pixel[1])));
    if (const auto snapped = DimensionSnapPoint(hit, size.width, size.height))
      std::copy(snapped->begin(), snapped->end(), p.begin());
  }
  if (stage == Stage::FirstPoint) {
    if (!click) return true;
    const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
    const double scale = viewer2d::kPixelsPerMeter * m_zoom;
    const double dpi = std::max(1.0, GetContentScaleFactor());
    const auto screen = [&](Point point) {
      return Point{size.width / 2.0 + point[0] * scale + m_offsetX * m_zoom,
                   size.height / 2.0 - point[1] * scale - m_offsetY * m_zoom};
    };
    const Point target{static_cast<double>(pixel[0]), static_cast<double>(pixel[1])};
    if (!wxGetKeyState(WXK_SHIFT)) {
      const auto &items = viewer_common::DimensionPlans(
          viewer_common::DimensionSnapshot(config), plane, scale / dpi, units);
      for (const auto &item : items) {
        const auto &plan = item.plan;
        const auto text = screen(plan.textAnchor);
        if ((std::abs(text[0] - target[0]) <= plan.textHalfExtent[0] * scale &&
             std::abs(text[1] - target[1]) <= plan.textHalfExtent[1] * scale) ||
            std::ranges::any_of(plan.segments, [&](const auto &line) {
              return ScreenDistance(target, {screen(line.first), screen(line.second)}) <= 5 * dpi;
            })) {
          EditDimension(*this, item.dimension);
          RequestRepaint();
          return true;
        }
      }
    }
    m_dimensionGesture.Begin(*m_dimensionKind, plane, p);
  } else if (stage == Stage::SecondPoint && click) {
    m_dimensionGesture.SetSecondPoint(p);
  } else {
    m_dimensionGesture.PreviewAt(p);
    if (click) {
      if (auto confirmed = m_dimensionGesture.Confirm()) {
        const auto expected = config.GetValue(dimensions::kProjectKey);
        auto document = dimensions::Read(expected);
        if (document.supported && document.records.size() < dimensions::kMaxDimensions) {
          confirmed->id = GenerateUuid();
          document.records.push_back(std::move(*confirmed));
          config.CommitDimensionMutation(expected, dimensions::Write(document), "Create dimension");
        }
      }
    }
  }
  RequestRepaint();
  return true;
}

void Viewer2DPanel::DrawDimensions(int width, int height, bool interactive) {
  const auto plane = viewer_common::DimensionPlane(static_cast<int>(m_view));
  if (!m_showDimensions || !plane) return;
  const auto &config = ConfigManager::Get();
  const auto &document = viewer_common::DimensionSnapshot(config);
  const bool hasPreview = interactive && DimensionActive() && m_dimensionGesture.CurrentStage() != Stage::FirstPoint;
  if (document.records.empty() && !hasPreview) return;
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto mapping = m_renderOverrides ? m_renderOverrides->physicalViewport : std::nullopt;
  const double ppm = mapping ? std::min(width / mapping->width, height / mapping->height) :
                               viewer2d::kPixelsPerMeter * m_zoom;
  const double pointPixels = m_renderOverrides && m_renderOverrides->dimensionPointPixels ?
      *m_renderOverrides->dimensionPointPixels : std::max(1.0, GetContentScaleFactor());
  if (ppm <= 0 || pointPixels <= 0) return;
  const auto &items = viewer_common::DimensionPlans(
      document, plane, ppm / pointPixels, units);
  std::vector<viewer_common::DimensionOverlayItem> preview;
  if (hasPreview)
    viewer_common::AppendDimensionOverlay(preview, m_dimensionGesture.Draft(), ppm / pointPixels, units);
  const auto project = [&](const LinearDimension &, Point p) -> std::optional<Point> {
        if (mapping)
          return Point{(width - mapping->width * ppm) / 2 + (p[0] - mapping->minX) * ppm,
                       (height - mapping->height * ppm) / 2 + (mapping->minY + mapping->height - p[1]) * ppm};
        return Point{width / 2.0 + p[0] * ppm + m_offsetX * m_zoom,
                     height / 2.0 - p[1] * ppm - m_offsetY * m_zoom};
  };
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, items, width, height, pointPixels, project);
  viewer_common::DrawDimensionOverlay<OverlayTextLabel>(m_controller, preview, width, height, pointPixels, project);
}
