// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_properties_provider.h"
#include "layout_text_properties.h"
#include "document_font_choice.h"
#include "support/legacy_layout_text_fixture.h"
#include "typography/font_reference.h"

#include <cassert>
#include <wx/app.h>
#include <wx/bmpbuttn.h>
#include <wx/clrpicker.h>
#include <wx/choice.h>
#include <wx/frame.h>
#include <wx/spinbutt.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>

namespace {
using namespace gui::layoutproperties;
using gui::properties::Row;
using gui::properties::Sheet;
using K = layouts::LayoutElementKind;

const Row &FindRow(const Sheet &sheet, Property id) {
  for (const auto &section : sheet.sections)
    for (const auto &row : section.rows)
      if (row.id == id) return row;
  std::abort();
}

void TestModelAndTypography() {
  layouts::LayoutDefinition page;
  page.name = "Plan";
  page.view2dViews.resize(1);
  page.legendViews.resize(1);
  page.eventTables.resize(1);
  page.textViews.resize(1);
  page.imageViews.resize(1);
  for (auto ref : {K::View2D, K::Legend, K::EventTable, K::Text, K::Image}) {
    const layouts::LayoutElementRef element{ref, 0};
    const auto snapshot = Build(&page, {page.name, {element}, 12});
    assert(snapshot.generation == 12 && FindRow(snapshot, X).editable);
    assert(std::holds_alternative<gui::properties::Action>(FindRow(snapshot, Advanced).value));
    assert(snapshot.sections[0].label == "Transform");
    assert(snapshot.sections[1].label == "Stacking order");
    const auto &stacking = FindRow(snapshot, StackPosition);
    assert(stacking.editable && stacking.number.minimum == 1 &&
           stacking.number.maximum == 5 && stacking.number.increment == 1);
    assert(std::get<double>(stacking.value) == static_cast<int>(ref));
    if (ref == K::View2D)
      assert(snapshot.sections.back().rows.back().id == Advanced);
    assert(snapshot.sections[2].label == "Appearance");
    assert(FindRow(snapshot, Frame).editable);
    assert(FindRow(snapshot, X).number.decimals == 1 && FindRow(snapshot, X).number.increment == 0.5);
    assert(FindRow(snapshot, Width).number.characters < FindRow(snapshot, X).number.characters);
    assert(FindRow(snapshot, OutlineWidth).editable == (ref != K::Image));
    if (ref == K::Legend || ref == K::EventTable)
      assert(FindRow(snapshot, Font).editable &&
             std::holds_alternative<gui::properties::Font>(FindRow(snapshot, Font).value));
    const bool hasBackground = std::any_of(snapshot.sections[2].rows.begin(),
        snapshot.sections[2].rows.end(), [](const auto &row) { return row.id == BackgroundColor; });
    assert(hasBackground == (ref == K::Legend || ref == K::EventTable || ref == K::Text));
  }
  {
    auto &options = page.legendViews.front().options;
    const Context context{page.name, {{K::Legend, 0}}, 12};
    options.source = layouts::LegendSource::Custom;
    const auto custom = Build(&page, context);
    assert(FindRow(custom, Content).editable && FindRow(custom, Total).editable);
    assert(std::get<gui::properties::Choice>(FindRow(custom, Population).value).selected == 1);
    options.source = layouts::LegendSource::Viewport;
    options.viewport.id = 42;
    const auto missing = Build(&page, context);
    const auto &choice = std::get<gui::properties::Choice>(FindRow(missing, Population).value);
    assert(choice.options.at(choice.selected) == "Source viewport is missing");
    options = {};
  }
  auto &text = page.textViews.front();
  text.text = "Producción\n第二行";
  text.frame = {72, 14, 220, 100};
  page.imageViews.front().frame.y = 14;
  auto sheet = Build(&page, {page.name, {}, 12});
  assert(FindRow(sheet, Name).editable && FindRow(sheet, Paper).editable);
  assert(Build(nullptr, {}).sections.empty());
  assert(FindRow(Build(&page, {page.name, {{K::Image, 99}}, 12}), Name).editable);
  sheet = Build(&page, {page.name, {{K::Text, 0}}, 12});
  assert(std::get<double>(FindRow(sheet, X).value) == 25.4);
  assert(FindRow(sheet, Size).editable && text.richText.empty());
  sheet = Build(&page, {page.name, {{K::Text, 0}, {K::Image, 0}}, 12});
  assert(!FindRow(sheet, X).editable && std::get<wxString>(FindRow(sheet, X).value) == "Mixed");
  assert(std::get<double>(FindRow(sheet, Y).value) == 14 * (25.4 / 72));

  assert(layouttext::ApplyTypography(text, layouttext::SizeEdit{18}));
  assert(layouttext::ApplyTypography(text, layouttext::BoldEdit{true}));
  assert(layouttext::ApplyTypography(text, layouttext::ItalicEdit{true}));
  assert(layouttext::ApplyTypography(text, layouttext::FontEdit{"Source Sans 3"}));
  assert(layouttext::ApplyTypography(text, *wxWHITE));
  assert(layouttext::ApplyTypography(text, LayoutTextExportData::Alignment::Center));
  const auto font = layouttext::InspectTypography(text);
  assert(font.editable && font.content == "Producción\n第二行");
  assert(font.font == "Source Sans 3" && font.size == 18 && font.bold == true && font.italic == true);
  assert(font.color == *wxWHITE && text.useRichTextColors);
  assert(font.alignment == LayoutTextExportData::Alignment::Center);
  const auto xml = text.richText;
  assert(layouttext::ApplyTypography(text, layouttext::SizeEdit{18}) && xml == text.richText);
  assert(!layouttext::ApplyTypography(text, layouttext::SizeEdit{0}) && xml == text.richText);
  const auto printable = layouttext::BuildLayoutTextExportData(text);
  assert(printable.lines.size() == 2 && printable.lines.front().runs.front().fontSize == 18);
  assert((printable.lines.front().runs.front().color == std::array<uint8_t, 3>{255, 255, 255}));
  text.solidBackground = false;
  const auto raster = layouttext::RenderTextImage(text, {440, 200}, {220, 100}, 2);
  assert(raster.IsOk() && raster.HasAlpha());
  bool hasWhiteInk = false;
  for (int y = 0; y < raster.GetHeight(); ++y)
    for (int x = 0; x < raster.GetWidth(); ++x)
      hasWhiteInk |= raster.GetAlpha(x, y) > 224 && raster.GetRed(x, y) == 255 &&
          raster.GetGreen(x, y) == 255 && raster.GetBlue(x, y) == 255;
  assert(hasWhiteInk && raster.GetAlpha(0, 0) == 0);
  typography::FontReference installed{"Test installed family"};
  installed.postScriptNames[0] = "TestInstalled-Regular";
  installed.fingerprints[0] = "test-exact-regular";
  const auto reference = typography::EncodeFontReference(installed);
  assert(layouttext::ApplyTypography(text, layouttext::FontEdit{reference}));
  assert(layouttext::ApplyTypography(text, wxColour(28, 70, 178)));
  const auto external = layouttext::InspectTypography(text);
  assert(external.font == reference && external.color == wxColour(28, 70, 178));
  assert(text.useRichTextColors);

  text.richText = kLegacyLayoutText;
  text.useRichTextColors = false;
  const auto legacy = layouttext::InspectTypography(text);
  assert(!legacy.editable && !legacy.bold && legacy.color == *wxBLACK);
  assert(!layouttext::ApplyTypography(text, layouttext::BoldEdit{true}) &&
         text.richText == kLegacyLayoutText);
  sheet = Build(&page, {page.name, {{K::Text, 0}}, 12});
  assert(!FindRow(sheet, Bold).editable && FindRow(sheet, Background).editable);
  assert(text.richText == kLegacyLayoutText);
}

void TestDistanceUnits() {
  layouts::LayoutDefinition page;
  page.name = "Units";
  layouts::Layout2DViewDefinition view;
  view.id = 1;
  view.scaleMode = layouts::ViewportScaleMode::Fixed;
  view.physicalScale = layouts::PhysicalViewport{50, 0.9144, -0.3048};
  layouts::SetViewportFrame(view, {-36.25, 72, 144, 36});
  page.view2dViews.push_back(view);
  Context imperial{page.name, {}, 1, Units::DistanceUnitSystem::Imperial};
  const auto document = Build(&page, imperial);
  const auto &spacing = FindRow(document, GridStep);
  assert(spacing.editable && spacing.label == "Grid spacing (in)");
  assert(std::abs(std::get<double>(spacing.value) - 2.0 / 25.4) < 1e-9);
  page.gridStepMm = 5;
  const auto metricDocument = Build(&page, Context{page.name});
  const auto &mm = FindRow(metricDocument, GridStep);
  assert(mm.label == "Grid spacing (mm)" && std::get<double>(mm.value) == 5);
  assert(mm.number.minimum == 0.5 && mm.number.maximum == 50);
  const auto &paper = document.sections.front().rows;
  assert(paper[3].label == "Width (in)" &&
         std::abs(std::get<double>(paper[3].value) - 210.0 / 25.4) < 1e-9);
  assert(paper[4].label == "Height (in)" &&
         std::abs(std::get<double>(paper[4].value) - 297.0 / 25.4) < 1e-9);

  imperial.selection = {{K::View2D, view.id}};
  const auto sheet = Build(&page, imperial);
  const auto &x = FindRow(sheet, X);
  assert(x.label == "X (in)" && x.number.decimals == 3 && x.number.increment == 0.02);
  assert(std::abs(std::get<double>(x.value) + 36.25 / 72.0) < 1e-9);
  assert(FindRow(sheet, Width).label == "Width (in)");
  assert(std::get<double>(FindRow(sheet, Width).value) == 2.0);
  assert(FindRow(sheet, OutlineWidth).label == "Outline width (pt)");
  const auto &viewport = sheet.sections.back().rows;
  assert(viewport[3].label == "Center horizontal (ft)" &&
         std::abs(std::get<double>(viewport[3].value) - 3.0) < 1e-9);
  assert(viewport[4].label == "Center vertical (ft)" &&
         std::abs(std::get<double>(viewport[4].value) + 1.0) < 1e-9);

  auto metric = imperial;
  metric.units = Units::DistanceUnitSystem::Metric;
  assert(metric != imperial);
  const auto metricSheet = Build(&page, metric);
  assert(FindRow(metricSheet, X).label == "X (mm)");
  assert(FindRow(metricSheet, Width).number.increment == 0.5);
  assert(std::abs(std::get<double>(FindRow(metricSheet, Width).value) - 50.8) < 1e-9);
  assert(ResolveViewportFrame(page.view2dViews.front()).x == -36.25);
}

void TestPropertyControls() {
  using namespace gui::properties;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Properties test");
  unsigned generation = 1;
  unsigned commits = 0;
  double coordinate = 8.04;
  auto *panel = new Panel(frame, [&] {
    return Sheet{generation, "Text box", {{"Transform", {
        {0, "Coordinate", coordinate, true, false, kMillimeterFormat},
        {1, "First", Action{"pencil"}},
        {2, "Last", Action{"bring-to-front"}},
        {3, "Color", wxColour(55, 77, 99), true},
        {4, "Font", gui::properties::Font{"", false, false}, true},
    }}}};
  }, [&](int id, const Value &value) {
    if (id != 0 || !std::holds_alternative<double>(value)) return false;
    coordinate = std::get<double>(value);
    ++commits;
    ++generation;
    return true;
  });
  frame->SetClientSize(320, 420);
  frame->Show();
  panel->RequestRefresh();
  const auto flush = [] { wxTheApp->ProcessPendingEvents(); wxYield(); };
  const auto control = [&] {
    auto *input = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName("Coordinate", panel));
    assert(input);
    return input;
  };
  const auto enter = [](wxTextCtrl *input) {
    wxCommandEvent e(wxEVT_TEXT_ENTER, input->GetId());
    input->ProcessWindowEvent(e);
  };
  flush();
  const auto assertCompactControls = [&] {
    auto *first = wxWindow::FindWindowByName("First", panel);
    auto *last = wxWindow::FindWindowByName("Last", panel);
    auto *color = wxWindow::FindWindowByName("Color", panel);
    assert(dynamic_cast<wxBitmapButton *>(first) && dynamic_cast<wxBitmapButton *>(last));
    assert(first->GetSize() == panel->FromDIP(wxSize(30, 30)));
    assert(last->GetSize() == first->GetSize());
    assert(dynamic_cast<wxColourPickerCtrl *>(color) && color->GetSize().x == panel->FromDIP(66));
    assert(dynamic_cast<gui::DocumentFontChoice *>(wxWindow::FindWindowByName("Font", panel)));
  };
  assertCompactControls();
  frame->SetClientSize(520, 420);
  flush();
  assertCompactControls();
  enter(control());
  assert(commits == 0);
  auto *input = control();
  input->ChangeValue("8.00");
  enter(input);
  assert(coordinate == 8.04 && commits == 0 && input->GetValue() == "8.0");
  input->ChangeValue("15");
  wxKeyEvent escape(wxEVT_CHAR_HOOK);
  escape.m_keyCode = WXK_ESCAPE;
  input->ProcessWindowEvent(escape);
  assert(input->GetValue() == "8.0" && commits == 0);
  input->ChangeValue("invalid");
  enter(input);
  flush();
  assert(control()->GetValue() == "8.0" && commits == 0);
  control()->ChangeValue("12");
  enter(control());
  flush();
  assert(control()->GetValue() == "12.0" && commits == 1);
  wxSpinButton *arrows = nullptr;
  for (auto *child : control()->GetParent()->GetChildren())
    if (auto *spin = dynamic_cast<wxSpinButton *>(child)) arrows = spin;
  assert(arrows && arrows->GetSize().y == control()->GetSize().y);
  wxSpinEvent increment(wxEVT_SPIN_UP, arrows->GetId());
  arrows->ProcessWindowEvent(increment);
  flush();
  assert(coordinate == 12.5 && control()->GetValue() == "12.5" && commits == 2);
  wxKeyEvent down(wxEVT_CHAR_HOOK);
  down.m_keyCode = WXK_DOWN;
  control()->ProcessWindowEvent(down);
  flush();
  assert(coordinate == 12.0 && control()->GetValue() == "12.0" && commits == 3);
  frame->Destroy();
  flush();
}
void TestKeyedSceneControls() {
  using namespace gui::properties;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Scene properties");
  int commits = 0;
  int generation = 1;
  wxString name = "Original";
  std::optional<std::string> target;
  std::int64_t identifier = 9007199254740993LL;
  wxColour swatchColor(34, 86, 190);
  wxColour editableColor(20, 40, 60);
  auto *panel = new Panel(frame, [&] {
    return Sheet{static_cast<std::size_t>(generation), "Scene", {{"General", {
      {1, "Name", name, true, false, {}, "object.name"},
      {2, "Fixture ID", identifier, false, false, {}, "fixture.id"},
      {3, "Class", ReferenceChoice{{{"Same", "class-a"}, {"Same", "class-b"},
                        {"Locked", std::nullopt}}, target, "Mixed values"},
                        true, false, {}, "class.reference"},
      {4, "Disabled action", Action{}, false, false, {}, "disabled"},
      {5, "Color", wxString("#2256BE"), false, false, {}, "color", {}, {}, {}, {}, true, swatchColor},
      {6, "Position", ReferenceChoice{{{"Unassigned", std::string{}}, {"Rail", "rail"}},
                                      std::string{}, "Unassigned"}, true, false, {}, "position.reference"},
      {7, "Editable color", editableColor, true, false, {}, "editable.color"},
    }, "general"}}};
  }, [&](int id, const Value &value) {
    ++commits;
    if (id == 1) name = std::get<wxString>(value);
    if (id == 3) target = std::get<ReferenceSelection>(value).id;
    if (id == 7) editableColor = std::get<wxColour>(value);
    return true;
  }, [](const std::string &, bool) {});
  frame->SetClientSize(300, 360);
  frame->Show();
  const auto flush = [] { wxTheApp->ProcessPendingEvents(); wxYield(); };
  panel->RequestRefresh();
  flush();
  auto *input = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName("object.name", panel));
  auto *id = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName("fixture.id", panel));
  auto *choice = dynamic_cast<wxChoice *>(wxWindow::FindWindowByName("class.reference", panel));
  assert(input && choice && id && !id->IsEditable());
  assert(id->GetValue() == "9007199254740993" && choice->GetSelection() == 0);
  assert(input->GetBackgroundColour() != id->GetBackgroundColour());
  auto *position = dynamic_cast<wxChoice *>(wxWindow::FindWindowByName("position.reference", panel));
  assert(position && position->GetCount() == 2 && position->GetStringSelection() == "Unassigned");
  auto *swatch = wxWindow::FindWindowByName("color.swatch", panel);
  assert(swatch && swatch->GetBackgroundColour() == swatchColor);
  swatchColor = wxColour(14, 50, 25);
  auto *action = wxWindow::FindWindowByLabel("Disabled action", panel);
  assert(action && !action->IsEnabled());
  input->ChangeValue("Draft");
  ++identifier;
  panel->RequestRefresh();
  flush();
  assert(wxWindow::FindWindowByName("object.name", panel) == input && input->GetValue() == "Draft");
  assert(id->GetValue() == "9007199254740994");
  assert(swatch->GetBackgroundColour() == swatchColor);
  wxCommandEvent select(wxEVT_CHOICE, choice->GetId());
  select.SetInt(3);
  choice->ProcessWindowEvent(select);
  assert(commits == 0);
  select.SetInt(2);
  choice->ProcessWindowEvent(select);
  flush();
  assert(commits == 1 && target == "class-b");
  choice = dynamic_cast<wxChoice *>(wxWindow::FindWindowByName("class.reference", panel));
  assert(choice && choice->GetCount() == 3 && choice->GetSelection() == 1);
  input = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName("object.name", panel));
  assert(input);
  wxKeyEvent escape(wxEVT_CHAR_HOOK);
  escape.m_keyCode = WXK_ESCAPE;
  input->ProcessWindowEvent(escape);
  assert(input->GetValue() == "Original");
  input->ChangeValue("Changed");
  wxCommandEvent enter(wxEVT_TEXT_ENTER, input->GetId());
  input->ProcessWindowEvent(enter);
  flush();
  assert(commits == 2 && name == "Changed");
  ++generation;
  name = "Next object";
  panel->RequestRefresh();
  flush();
  auto *next = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName("object.name", panel));
  assert(next && next->GetValue() == "Next object" && commits == 2);
  auto *picker = dynamic_cast<wxColourPickerCtrl *>(wxWindow::FindWindowByName("editable.color", panel));
  assert(picker && picker->GetColour() == editableColor);
  const wxColour nextColor(80, 90, 100);
  wxColourPickerEvent recolor(picker, picker->GetId(), nextColor);
  picker->ProcessWindowEvent(recolor);
  flush();
  assert(editableColor == nextColor && picker->GetColour() == nextColor);
  frame->Destroy();
  flush();
}
// Derived rows share the read-only sentinel ID but have independent keys.
void TestSelectionTransitions() {
  using namespace gui::properties;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Property transitions");
  std::size_t generation = 1;
  bool selected = true;
  wxString target = "First";
  auto *panel = new Panel(frame, [&] {
    if (!selected) return Sheet{generation, "Empty"};
    return Sheet{generation, "Scene", {{"Pose", {
      {-1, "Status", wxString("Aimed"), false, false, {}, "focus.status"},
      {-1, "Target", target, false, false, {}, "focus.target.uuid"},
      {3, "Count", std::int64_t{42}}
    }, "pose"}}};
  }, [](int, const Value &) { return false; }, [](const std::string &, bool) {});
  frame->Show();
  const auto refresh = [&] {
    panel->RequestRefresh();
    panel->RequestRefresh();
    wxTheApp->ProcessPendingEvents();
    wxYield();
    assert(!panel->IsFrozen());
  };
  refresh();
  for (int pass = 0; pass < 4; ++pass) {
    target = wxString::Format("Object %d", pass);
    refresh();
    const auto text = [&](const char *key) {
      auto *input = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName(key, panel));
      assert(input);
      return input->GetValue();
    };
    assert(text("focus.status") == "Aimed");
    assert(text("focus.target.uuid") == target);
    selected = false;
    ++generation;
    refresh();
    assert(!wxWindow::FindWindowByName("focus.status", panel));
    selected = true;
    ++generation;
    refresh();
  }
  frame->Destroy();
  wxYield();
}

void TestCompactTransformControls() {
  using namespace gui::properties;
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Compact transform");
  int steps = 0;
  bool editable = true;
  double value = 2.0;
  auto *panel = new Panel(frame, [&] {
    return Sheet{1, "Scene", {{"Transform", {
      {1, "Pos X (m)", value, editable, false, {}, "position.x", {}, {}, "Position (m)", "X"},
      {2, "Pos Y (m)", wxString{}, editable, false, {}, "position.y", "Mixed", {}, "Position (m)", "Y"},
      {3, "Pos Z (m)", 0.0, editable, false, {}, "position.z", {}, {}, "Position (m)", "Z"},
      {4, "Roll (X)", 0.0, editable, false, {}, "rotation.roll", {}, {}, "Rotation", "Roll"},
      {5, "Pitch (Y)", 0.0, editable, false, {}, "rotation.pitch", {}, {}, "Rotation", "Pitch"},
      {6, "Yaw (Z)", 0.0, editable, false, {}, "rotation.yaw", {}, {}, "Rotation", "Yaw"},
    }, "transform"}, {"DMX", {
      {7, "Universe", std::int64_t{2}, true, false, {}, "dmx.universe", {}, {}, "DMX address", "Universe"},
      {8, "Channel", std::int64_t{44}, true, false, {}, "dmx.channel", {}, {}, "DMX address", "Channel"},
      {9, "Ch Count", std::int64_t{64}, false, false, {}, "dmx.footprint", {}, {}, "DMX address", "Ch Count", false},
    }, "dmx"}}};
  }, [&](int id, const Value &edit) {
    const auto *step = std::get_if<NumberStep>(&edit);
    if (!step || (id != 1 && id != 2)) return false;
    if (id == 1) value += step->direction * 0.001;
    steps += step->direction;
    return true;
  }, [](const std::string &, bool) {});
  auto *layout = new wxBoxSizer(wxVERTICAL);
  layout->Add(panel, 1, wxEXPAND);
  frame->SetSizer(layout);
  frame->SetClientSize(frame->FromDIP(wxSize(310, 400)));
  frame->Show();
  const auto flush = [] { wxTheApp->ProcessPendingEvents(); wxYield(); };
  panel->RequestRefresh();
  flush();
  const auto input = [&](const char *key) {
    return dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName(key, panel));
  };
  const auto arrows = [&](const char *key) {
    return dynamic_cast<wxSpinButton *>(wxWindow::FindWindowByName(key, panel));
  };
  auto *x = input("position.x");
  auto *y = input("position.y");
  auto *z = input("position.z");
  auto *spinX = arrows("position.x.step");
  auto *spinY = arrows("position.y.step");
  assert(x && y && z && spinX && spinY && arrows("rotation.roll.step"));
  assert(x->GetScreenPosition().y == y->GetScreenPosition().y &&
         x->GetScreenPosition().y == z->GetScreenPosition().y);
  assert(x->GetSize().y == spinX->GetSize().y && y->GetValue().empty());
  auto *roll = input("rotation.roll");
  auto *pitch = input("rotation.pitch");
  auto *yaw = input("rotation.yaw");
  assert(roll && pitch && yaw && roll->GetScreenPosition().y > x->GetScreenPosition().y);
  assert(roll->GetScreenPosition().y == pitch->GetScreenPosition().y &&
         roll->GetScreenPosition().y == yaw->GetScreenPosition().y);
  const auto *universe = input("dmx.universe");
  const auto *channel = input("dmx.channel");
  const auto *footprint = input("dmx.footprint");
  assert(universe && channel && footprint && arrows("dmx.universe.step") &&
         arrows("dmx.channel.step") && !arrows("dmx.footprint.step"));
  assert(universe->GetScreenPosition().y == channel->GetScreenPosition().y &&
         universe->GetScreenPosition().y == footprint->GetScreenPosition().y && !footprint->IsEditable());
  const auto resizeAndWait = [&](wxSize size, bool sameRow) {
    frame->SetClientSize(frame->FromDIP(size));
    for (int attempt = 0; attempt < 100; ++attempt) {
      flush();
      if ((x->GetScreenPosition().y == z->GetScreenPosition().y) == sameRow) return true;
      // GTK can deliver the final allocation after the first event-loop flush.
      wxMilliSleep(10);
    }
    return false;
  };
  assert(resizeAndWait(wxSize(150, 430), false));
  assert(resizeAndWait(wxSize(310, 400), true));
  wxSpinEvent up(wxEVT_SPIN_UP, spinX->GetId());
  spinX->ProcessWindowEvent(up);
  flush();
  assert(steps == 1 && x->GetValue() == "2.001");
  wxSpinEvent mixed(wxEVT_SPIN_UP, spinY->GetId());
  spinY->ProcessWindowEvent(mixed);
  assert(steps == 2 && y->GetValue().empty());
  wxKeyEvent down(wxEVT_CHAR_HOOK);
  down.m_keyCode = WXK_DOWN;
  x->ProcessWindowEvent(down);
  flush();
  assert(steps == 1 && x->GetValue() == "2.000");
  editable = false;
  panel->RequestRefresh();
  flush();
  assert(arrows("position.x.step") == spinX && !spinX->IsEnabled() && !x->IsEditable());
  spinX->ProcessWindowEvent(up);
  assert(steps == 1);
  frame->Destroy();
  flush();
}
} // namespace

void TestLayoutProperties() {
  TestModelAndTypography();
  TestDistanceUnits();
  TestPropertyControls();
  TestKeyedSceneControls();
  TestSelectionTransitions();
  TestCompactTransformControls();
}
