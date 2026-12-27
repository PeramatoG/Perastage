// Native smoke against the built application objects; see run_viewport_regression_smoke.py.
#include <GL/glew.h>
#include <nanovg.h>
#define NANOVG_GL2
#include <nanovg_gl.h>
#include "nanovg_canvas_text.h"
#include "support/fixture_label_display_probe.h"
#include "../viewer_common/gl_framebuffer_capture_target.h"
#include "../viewer3d/render/opengl_state_guard.h"
#include <wx/wx.h>
#include "fixture_label_preview.h"
#include <wx/apptrait.h>
#include <wx/stdpaths.h>
#include <wx/aui/aui.h>
#include "configmanager.h"
#include "access_toggle_renderer.h"
#include "columnutils.h"
#include "columnselectiondialog.h"
#include "../gui/consolepanel.h"
#include "fixture_label_editor.h"
#include "fixturetablepanel.h"
#include "layer_identity.h"
#include "layer_service.h"
#include "layerpanel.h"
#include "mainwindow.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "scene_navigator_tabs.h"
#include "summarypanel.h"
#include "sceneobjecttablepanel.h"
#include "scene_entity_table.h"
#include "supporttablepanel.h"
#include "tableprinter.h"
#include "tables/model_columns.h"
#include "trusstablepanel.h"
#include "units/units.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include "startup_profile.h"
#include "support/layout_label_capture_probe.h"
#include "support/layout_label_selection_probe.h"
#include "support/layout_text_editor_font_probe.h"
#include "support/table_presentation_probe.h"
#include "support/scene_file_drop_probe.h"
#include "scene_properties_provider.h"
#include "support/fixture_label_composition_parity_probe.h"
#include <cmath>
#include <cstdlib>
#include <wx/bmpbuttn.h>
#include <wx/dcscreen.h>
#include <wx/dcmemory.h>
#include <wx/notebook.h>
#include <wx/numformatter.h>
#include <wx/textdlg.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
std::filesystem::path scratch;
constexpr const char *fixtureUuid = "11111111-1111-4111-8111-111111111111";
void Require(bool condition, const char *message) {
  if (!condition) throw std::runtime_error(message);
}
class SmokePaths : public wxStandardPaths {
public:
  wxString GetUserDataDir() const override { return scratch.string(); }
};
class SmokeTraits : public wxGUIAppTraits {
  SmokePaths paths_;
public:
  wxStandardPaths &GetStandardPaths() override { return paths_; }
};

// Measure a straight contour through the real display adapter, avoiding glyph hinting.
void CheckScreenOutlineRaster() {
  viewer3d::render::OpenGLStateGuard state;
  GLfloat clear[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
  glcapture::FramebufferCaptureTarget target;
  Require(target.Initialize(512,512),"Outline probe framebuffer failed");
  std::unique_ptr<NVGcontext,decltype(&nvgDeleteGL2)> vg(
      nvgCreateGL2(NVG_ANTIALIAS | NVG_STENCIL_STROKES),nvgDeleteGL2);
  Require(vg!=nullptr,"Outline probe NanoVG context failed");
  auto shape=std::make_shared<typography::GlyphOutline>();
  using Kind=typography::GlyphPathElement::Kind;
  shape->path={{Kind::Move,0,0},{Kind::Line,1,0},{Kind::Line,1,1},
               {Kind::Line,0,1},{Kind::Close}};
  TextCommand text; text.style.fontSize=2; text.style.glyphOutline=shape;
  text.style.outlineColor={.25f,.5f,.75f,1};
  const float reference=typography::kFixtureLabelOutlineReferenceMetres;
  for(double dpi : {1.,1.5,2.}) for(double zoom : {.25,.5,1.,2.,4.}) {
    for(float radius : {reference,2*reference,0.f}) {
      text.style.outlineWidth=radius;
      target.BindForRendering(); glViewport(0,0,512,512);
      glDisable(GL_SCISSOR_TEST); glClearColor(0,0,0,1);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
      nvgBeginFrame(vg.get(),512/dpi,512/dpi,dpi);
      viewer2d::DrawCanvasText(vg.get(),text,64/dpi,448/dpi,25*zoom,
                              typography::TextInkPass::Outline,dpi);
      nvgEndFrame(vg.get()); target.BindForReading();
      const int row=511-static_cast<int>(std::lround(448-25*zoom*dpi));
      std::array<unsigned char,17*4> pixels{};
      glReadPixels(56,row,17,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
      int width=0;
      for(size_t i=0;i<pixels.size();i+=4) if(pixels[i+2]>80) {
        ++width;
        Require(std::abs(2*static_cast<int>(pixels[i])-pixels[i+1])<=3 &&
                std::abs(3*static_cast<int>(pixels[i+1])-2*pixels[i+2])<=4,
                "Display outline changed its authored color");
      }
      const int expected=radius==0?0:radius==reference?2:4;
      Require(width==expected,"Rendered outline width changed with zoom or DPI");
    }
  }
  glClearColor(clear[0],clear[1],clear[2],clear[3]);
  std::cout<<"Outline raster probe passed: 5 zooms, 3 pixel ratios, default/custom/disabled"<<std::endl;
}

// The 3D paint must leave another canvas's OpenGL state alone, even after
// the 3D context has already been initialized.
void CheckViewer3DPaintContext(Viewer3DPanel &panel) {
  panel.Refresh(false);
  panel.Update();
  wxGLContext otherContext(&panel);
  Require(otherContext.IsOK(), "Could not create a second OpenGL context");
  constexpr std::array<GLfloat, 4> probe = {0.25f, 0.5f, 0.75f, 1.0f};
  bool paintObserved = false;
  bool boundOtherContext = false;
  wxEvtHandler observer;
  observer.Bind(wxEVT_PAINT, [&](wxPaintEvent &event) {
    paintObserved = true;
    boundOtherContext = panel.SetCurrent(otherContext);
    if (boundOtherContext)
      glClearColor(probe[0], probe[1], probe[2], probe[3]);
    event.Skip();
  });
  panel.PushEventHandler(&observer);
  panel.Refresh(false);
  for (int attempt = 0; attempt < 10 && !paintObserved; ++attempt) {
    wxMilliSleep(16);
    panel.Update();
    wxYield();
  }
  panel.PopEventHandler();
  Require(paintObserved && boundOtherContext, "3D paint context probe did not run");
  Require(panel.SetCurrent(otherContext), "Could not read the second OpenGL context");
  std::array<GLfloat, 4> actual{};
  glGetFloatv(GL_COLOR_CLEAR_VALUE, actual.data());
  Require(actual == probe, "3D paint modified another OpenGL context");
}

template <class Column>
void ActivateTextCell(wxDataViewListCtrl &table, Column field, const wxString &value) {
  auto *column = ColumnUtils::FindModelColumn(table, static_cast<int>(field));
  wxDataViewItemArray items;
  table.GetSelections(items);
  Require(column && !items.empty(), "Could not activate a scene property cell");

  auto accepted = std::make_shared<bool>(false);
  wxTheApp->CallAfter([accepted, value] {
    for (auto *window : wxTopLevelWindows) {
      auto *dialog = dynamic_cast<wxTextEntryDialog *>(window);
      if (dialog && dialog->IsModal()) {
        dialog->SetValue(value);
        *accepted = true;
        dialog->EndModal(wxID_OK);
        break;
      }
    }
  });
  wxDataViewEvent event(wxEVT_DATAVIEW_ITEM_ACTIVATED, &table, column, items[0]);
  table.GetEventHandler()->ProcessEvent(event);
  Require(*accepted, "Scene property editor did not present its input dialog");
}

void CheckLayerAccessColumns(ConfigManager &cfg) {
  namespace access = perastage::scene_access;
  using Field = LayerTableColumns::Column;
  const auto layer = layerdomain::CreateLayer(cfg, "Layer state icon regression");
  Require(layer.status == layerdomain::LayerStatus::Success, "Could not create Layer Access fixture");
  auto *panel = LayerPanel::Instance();
  Require(panel != nullptr, "Navigator Layers panel is missing");
  panel->ReloadLayers();
  wxDataViewListCtrl *table = nullptr;
  for (auto *child : panel->GetChildren()) {
    if ((table = wxDynamicCast(child, wxDataViewListCtrl)))
      break;
  }
  Require(table != nullptr, "Layers table is missing");
  const auto visible = static_cast<int>(Field::Visible);
  const auto editable = static_cast<int>(Field::Editable);
  const auto name = static_cast<int>(Field::Layer);
  int row = 0;
  while (row < static_cast<int>(table->GetItemCount()) &&
         table->GetTextValue(row, name) != "Layer state icon regression")
    ++row;
  Require(row < static_cast<int>(table->GetItemCount()), "The new layer was not populated");
  const auto item = table->RowToItem(row);
  auto activate = [&](int model) {
    auto *column = ColumnUtils::FindModelColumn(*table, model);
    auto *renderer = column ? dynamic_cast<gui::AccessToggleRenderer *>(column->GetRenderer()) : nullptr;
    Require(renderer && renderer->ActivateCell(wxRect(), table->GetModel(), item, model, nullptr),
            "Layer icon could not be activated");
  };
  const access::OrganizationReference scope{access::OrganizationKind::Layer, layer.layerUuid};
  activate(editable);
  Require(cfg.GetSceneAccessFlags().locked.contains(scope) &&
              cfg.IsLayerVisible(layer.layerUuid) && !table->GetToggleValue(row, editable),
          "Locking the layer changed visibility or failed to protect it");
  wxDataViewItemAttr attr;
  Require(table->GetModel()->GetAttr(item, name, attr) && attr.HasColour(),
          "Locked layer name is not muted");
  activate(visible);
  Require(!cfg.IsLayerVisible(layer.layerUuid) && cfg.GetSceneAccessFlags().locked.contains(scope),
          "Hiding the layer changed editability");
  activate(editable);
  Require(!cfg.IsLayerVisible(layer.layerUuid) && !cfg.GetSceneAccessFlags().locked.contains(scope),
          "Unlocking the layer changed visibility");
  activate(visible);
  attr = wxDataViewItemAttr();
  Require(!table->GetModel()->GetAttr(item, name, attr) || !attr.HasColour(),
          "Layer name stayed muted after showing and unlocking it");
  Require(layerdomain::DeleteLayer(cfg, layer.layerUuid).status == layerdomain::LayerStatus::Success,
          "Could not remove Layer Access fixture");
  panel->ReloadLayers();
}

void CheckGroupAccessIcons(ConfigManager &cfg) {
  namespace access = perastage::scene_access;
  auto *notebook = wxDynamicCast(LayerPanel::Instance()->GetParent(), wxNotebook);
  Require(notebook != nullptr, "Scene Navigator notebook is missing");
  gui::organization::GroupTab *groups = nullptr;
  for (std::size_t page = 0; page < notebook->GetPageCount(); ++page) {
    groups = dynamic_cast<gui::organization::GroupTab *>(notebook->GetPage(page));
    if (groups)
      break;
  }
  Require(groups != nullptr, "Navigator Groups tab is missing");
  GroupObject group;
  group.uuid = "89888888-8888-4888-8888-888888888888";
  group.name = "Group access icon regression";
  group.layerUuid = layerdomain::DefaultLayerUuid();
  cfg.GetScene().groupObjects.emplace(group.uuid, group);
  cfg.MarkDirty();
  groups->Reload();

  wxTreeCtrl *tree = nullptr;
  std::vector<wxBitmapButton *> buttons;
  for (auto *child : groups->GetChildren()) {
    if (auto *candidate = wxDynamicCast(child, wxTreeCtrl))
      tree = candidate;
    if (auto *button = wxDynamicCast(child, wxBitmapButton))
      buttons.push_back(button);
  }
  Require(tree && buttons.size() >= 2 && buttons[0]->GetBitmapLabel().IsOk() &&
              buttons[1]->GetBitmapLabel().IsOk(), "Group access icons are missing");
  wxTreeItemIdValue cookie;
  auto item = tree->GetFirstChild(tree->GetRootItem(), cookie);
  while (item.IsOk() && !tree->GetItemText(item).StartsWith(wxString::FromUTF8(group.name)))
    item = tree->GetNextChild(tree->GetRootItem(), cookie);
  Require(item.IsOk(), "Group access test item was not populated");
  tree->SelectItem(item);
  groups->UpdateActions();
  const access::OrganizationReference target{access::OrganizationKind::Group, group.uuid};
  const auto click = [&](wxBitmapButton &button) {
    Require(button.IsEnabled(), "Group access icon is disabled for a real group");
    wxCommandEvent event(wxEVT_BUTTON, button.GetId());
    button.GetEventHandler()->ProcessEvent(event);
  };
  click(*buttons[0]);
  Require(cfg.GetSceneAccessFlags().hidden.contains(target) &&
              !cfg.GetSceneAccessFlags().locked.contains(target), "Eye icon changed the wrong flag");
  click(*buttons[1]);
  Require(cfg.GetSceneAccessFlags().hidden.contains(target) &&
              cfg.GetSceneAccessFlags().locked.contains(target), "Lock icon changed the wrong flag");
  click(*buttons[0]);
  click(*buttons[1]);
  Require(!cfg.GetSceneAccessFlags().hidden.contains(target) &&
              !cfg.GetSceneAccessFlags().locked.contains(target), "Group access flags were not restored");
  cfg.GetScene().groupObjects.erase(group.uuid);
  cfg.MarkDirty();
  groups->Reload();
}

void CheckStandardEntityPlacementCancellation(MainWindow &window, ConfigManager &config) {
  const auto before = config.GetScene().sceneObjects.size();
  for (const auto kind : {SceneObjectKind::FocusPoint, SceneObjectKind::VideoScreen,
                         SceneObjectKind::Projector}) {
    window.AddStandardSceneObject(kind);
    Require(config.GetScene().sceneObjects.size() == before + 1,
            "The supported standard scene object was not staged");
    Require(std::ranges::any_of(config.GetScene().sceneObjects, [=](const auto &row) {
      return row.second.kind == kind;
    }), "The staged object has the wrong MVR subtype");
    if (kind == SceneObjectKind::VideoScreen) {
      const auto &objects = config.GetScene().sceneObjects;
      const auto screen = std::ranges::find_if(objects, [](const auto &row) {
        return row.second.kind == SceneObjectKind::VideoScreen &&
               row.second.GetPrimaryModel() == "primitive:cube";
      });
      Require(screen != objects.end(), "Missing primitive screen");
      gui::sceneproperties::Projection projection;
      projection.selection.push_back({perastage::scene_identity::ObjectKind::SceneObject, screen->first});
      const auto sheet = gui::sceneproperties::Build(config.GetScene(), projection, {}, {});
      Require(sheet.startAtTopOnSelection && !sheet.sections.empty() &&
              sheet.sections.front().key.empty() && sheet.sections.front().rows.size() == 3,
              "Screen dimensions must appear first without a collapsed pane");
      int expected = gui::sceneproperties::kScreenWidth;
      for (const auto &row : sheet.sections.front().rows)
        Require(row.id == expected-- && row.editable && std::holds_alternative<double>(row.value),
                "Missing editable screen size");
    }
    config.CancelScenePreview();
    Require(config.GetScene().sceneObjects.size() == before,
            "Cancelling standard scene-object placement left a provisional node");
  }
}

void CheckFocusPointViewport(MainWindow &window, ConfigManager &config, bool in2D) {
  wxCommandEvent view(wxEVT_MENU, in2D ? ID_View_Layout_2D : ID_View_Layout_Default);
  window.ProcessWindowEvent(view);
  auto *focus = wxWindow::FindWindowByName("focus_points", &window);
  auto *video = wxWindow::FindWindowByName("video_devices", &window);
  auto *book = focus ? dynamic_cast<wxNotebook *>(focus->GetParent()) : nullptr;
  Require(book && video, "The scene entity tabs are missing");
  const auto icons = [](wxWindow &page) {
    std::vector<wxBitmapButton *> buttons;
    for (auto *child : page.GetChildren())
      if (auto *button = dynamic_cast<wxBitmapButton *>(child); button && button->GetToolTip())
        buttons.push_back(button);
    return buttons;
  };
  const auto focusIcons = icons(*focus);
  const auto videoIcons = icons(*video);
  Require(focusIcons.size() == 4 && videoIcons.size() == 4, "Expected icon actions on both scene entity tabs");
  for (const auto &buttons : {focusIcons, videoIcons})
    for (const auto *button : buttons)
      Require(button->GetMinSize() == button->FromDIP(wxSize(30, 30)),
              "Scene entity actions must use the shared square button size");
  book->SetSelection(book->FindPage(focus));
  auto *viewer2D = Viewer2DPanel::Instance();
  auto *viewer3D = Viewer3DPanel::Instance();
  wxWindow *canvas = in2D ? static_cast<wxWindow *>(viewer2D) : viewer3D;
  Require(canvas && canvas->IsShownOnScreen(), "The active viewport is unavailable");
  if (in2D) viewer2D->SetLeftDragSelectionMovementEnabled(true);
  else viewer3D->SetLeftDragSelectionMovementEnabled(true);
  const auto paint = [&] {
    wxTheApp->ProcessPendingEvents();
    canvas->Refresh();
    canvas->Update();
  };
  const auto mouse = [&](auto type, const wxPoint &point, bool control = false) {
    wxMouseEvent event(type);
    event.SetPosition(point);
    event.m_leftDown = type != wxEVT_LEFT_UP;
    event.SetControlDown(control);
    canvas->ProcessWindowEvent(event);
  };
  const auto size = canvas->GetClientSize();
  const wxPoint point(size.x * 2 / 3, size.y * 2 / 3);
  const auto count = config.GetScene().sceneObjects.size();
  paint();
  wxCommandEvent add(wxEVT_BUTTON, focusIcons.front()->GetId());
  focusIcons.front()->ProcessWindowEvent(add);
  const auto placed = std::ranges::find_if(config.GetScene().sceneObjects, [](const auto &entry) {
    return entry.second.kind == SceneObjectKind::FocusPoint;
  });
  Require(placed != config.GetScene().sceneObjects.end(), "Add did not start focus-point placement");
  const auto uuid = placed->first;
  mouse(wxEVT_LEFT_DOWN, point);
  mouse(wxEVT_LEFT_UP, point);
  config.CancelScenePreview();
  Require(config.GetScene().sceneObjects.size() == count + 1 &&
              config.GetScene().sceneObjects.contains(uuid), "Focus point placement did not commit");
  paint();

  config.SetSceneSelection({});
  mouse(wxEVT_LEFT_DOWN, point);
  mouse(wxEVT_LEFT_UP, point);
  Require(config.GetSelectedSceneObjects() == std::vector{uuid},
          "Clicking the focus marker must select it in the active tab");
  paint();
  const auto before = config.GetScene().sceneObjects.at(uuid).transform.o;
  mouse(wxEVT_LEFT_DOWN, point);
  // Allow the viewport drag activation delay before releasing at the new point.
  wxMilliSleep(170);
  mouse(wxEVT_LEFT_UP, point + wxPoint(30, 20));
  const auto after = config.GetScene().sceneObjects.at(uuid).transform.o;
  Require(after != before, "Dragging the focus marker did not change its position");

  config.SetSceneSelection({});
  paint();
  mouse(wxEVT_LEFT_DOWN, {3, 3}, true);
  mouse(wxEVT_MOTION, {size.x - 3, size.y - 3}, true);
  mouse(wxEVT_LEFT_UP, {size.x - 3, size.y - 3}, true);
  Require(config.GetSelectedSceneObjects() == std::vector{uuid},
          "A focus rectangle must select the point and exclude ordinary objects");
  config.SetSceneSelection({});
  config.GetScene().sceneObjects.erase(uuid);
  config.MarkDirty();
  window.RefreshAfterToolSceneUpdate();
}

void CheckSceneObjectProperties(MainWindow &window, ConfigManager &config) {
  auto *manager = wxAuiManager::GetManager(&window);
  Require(manager != nullptr, "Scene properties need a managed frame");
  const auto menu = [&window](int id) {
    wxCommandEvent event(wxEVT_MENU, id);
    window.GetEventHandler()->ProcessEvent(event);
    wxTheApp->ProcessPendingEvents();
  };
  const auto text = [manager] {
    return dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName(
        "object.name", manager->GetPane("ObjectProperties").window));
  };
  const auto enter = [](wxTextCtrl &input, const wxString &name) {
    input.ChangeValue(name);
    wxCommandEvent submit(wxEVT_TEXT_ENTER, input.GetId());
    input.ProcessWindowEvent(submit);
  };
  menu(ID_View_Layout_2D);
  auto &properties = manager->GetPane("ObjectProperties");
  Require(properties.IsOk() && properties.IsFloatable() && !properties.IsShown(),
          "Scene properties must be available and hidden by default");
  config.SetSceneSelection({.fixtures = {fixtureUuid}});
  const std::string original = config.GetScene().fixtures.at(fixtureUuid).instanceName;
  menu(ID_View_ToggleObjectProperties);
  Require(properties.IsShown() && text() && text()->GetValue() == wxString::FromUTF8(original),
          "Scene properties did not read the selected fixture");
  const auto propertyText = [&](const char *key) {
    auto *input = dynamic_cast<wxTextCtrl *>(wxWindow::FindWindowByName(key, properties.window));
    Require(input != nullptr, "Expected Object Properties text control is missing");
    return input->GetValue();
  };
  const auto format = [](double value) {
    return wxNumberFormatter::ToString(value, 3, wxNumberFormatter::Style_None);
  };
  using Units::DistanceUnitSystem;
  using Units::WeightUnitSystem;
  const auto originalDistanceUnits = config.GetValue("ui_distance_unit_system").value_or("metric");
  const auto originalWeightUnits = config.GetValue("ui_weight_unit_system").value_or("metric");
  auto &fixture = config.GetScene().fixtures.at(fixtureUuid);
  const auto originalX = fixture.transform.o[0];
  const auto originalWeight = fixture.weightKg;
  fixture.transform.o[0] = 1000.0f;
  fixture.weightKg = 10.0f;
  const double positionX = fixture.transform.o[0];
  const double weight = fixture.weightKg;
  config.SetValue("ui_distance_unit_system", "imperial");
  config.SetValue("ui_weight_unit_system", "imperial");
  wxTheApp->ProcessPendingEvents();
  Require(propertyText("transform.position.x") ==
              format(Units::DistanceMillimetersToDisplay(positionX, DistanceUnitSystem::Imperial)) &&
          propertyText("physical.weight") ==
              format(Units::WeightKilogramsToDisplay(weight, WeightUnitSystem::Imperial)),
          "Open Object Properties did not refresh its imperial distance and weight values");
  config.SetValue("ui_distance_unit_system", "metric");
  config.SetValue("ui_weight_unit_system", "metric");
  wxTheApp->ProcessPendingEvents();
  Require(propertyText("transform.position.x") ==
              format(Units::DistanceMillimetersToDisplay(positionX, DistanceUnitSystem::Metric)) &&
          propertyText("physical.weight") ==
              format(Units::WeightKilogramsToDisplay(weight, WeightUnitSystem::Metric)) &&
          fixture.transform.o[0] == positionX && fixture.weightKg == weight,
          "Switching back to metric changed the authored scene or left stale values");
  fixture.transform.o[0] = originalX;
  fixture.weightKg = originalWeight;
  config.SetValue("ui_distance_unit_system", originalDistanceUnits);
  config.SetValue("ui_weight_unit_system", originalWeightUnits);
  wxTheApp->ProcessPendingEvents();
  enter(*text(), "Properties smoke fixture");
  wxTheApp->ProcessPendingEvents();
  Require(config.GetScene().fixtures.at(fixtureUuid).instanceName == "Properties smoke fixture",
          "Scene properties did not commit the fixture name");
  config.SetSceneSelection({});
  enter(*text(), "Stale editor");
  wxTheApp->ProcessPendingEvents();
  Require(config.GetScene().fixtures.at(fixtureUuid).instanceName == "Properties smoke fixture",
          "A stale scene property control changed the previous selection");
  menu(ID_Edit_Undo);
  Require(config.GetScene().fixtures.at(fixtureUuid).instanceName == original,
          "Scene properties did not restore the authored name on Undo");
  menu(ID_View_Layout_Mode);
  Require(!properties.IsShown() && manager->GetPane("LayoutProperties").IsShown(),
          "Scene and Layout properties shared workspace visibility");
  menu(ID_View_Layout_Default);
  Require(properties.IsShown(), "Scene properties visibility did not survive a workspace switch");
  menu(ID_View_ToggleObjectProperties);
  Require(!properties.IsShown(), "Scene properties could not be hidden");
}

void CheckFixtureOrderAndSummary(ConfigManager &cfg) {
  using FixtureColumn = FixtureTableColumns::Column;
  auto *panel = FixtureTablePanel::Instance();
  auto *notebook = wxDynamicCast(panel->GetParent(), wxNotebook);
  notebook->SetSelection(0);

  auto &scene = cfg.GetScene();
  auto fixture = scene.fixtures.at(fixtureUuid);
  fixture.uuid = "11111111-1111-4111-8111-111111111117";
  fixture.fixtureId = 2;
  fixture.instanceName = "First selected";
  scene.fixtures.emplace(fixture.uuid, fixture);
  cfg.SetSelectedFixtures({fixture.uuid});
  cfg.SetSelectedFixtures({fixture.uuid, fixtureUuid});
  panel->ReloadData();
  Require(panel->GetTableCtrl() != nullptr, "Fixtures table is missing");
  ActivateTextCell(*panel->GetTableCtrl(), FixtureColumn::PositionX, "-4 t 4");
  Require(scene.fixtures.at(fixture.uuid).transform.o[0] == -4000.0f &&
              scene.fixtures.at(fixtureUuid).transform.o[0] == 4000.0f,
          "Fixture range ignored selection chronology");

  const auto layer = layerdomain::CreateLayer(cfg, "Summary regression");
  Require(layer.status == layerdomain::LayerStatus::Success, "Could not create fixture test layer");
  scene.fixtures.at(fixture.uuid).layerUuid = layer.layerUuid;
  Require(layerdomain::DeleteLayer(cfg, layer.layerUuid).status == layerdomain::LayerStatus::Success,
          "Could not delete the fixture test layer");
  panel->ReloadData();

  auto *summary = SummaryPanel::Instance();
  summary->RefreshForActiveSceneTable();
  SupportTablePanel::Instance()->ReloadData();
  wxDataViewListCtrl *summaryTable = nullptr;
  for (auto *child : summary->GetChildren()) {
    if ((summaryTable = wxDynamicCast(child, wxDataViewListCtrl)))
      break;
  }
  Require(summaryTable && summaryTable->GetItemCount() > 0 &&
              scene.fixtures.contains(fixtureUuid) && !scene.fixtures.contains(fixture.uuid),
          "Reloading inactive Supports replaced the active fixture Summary");
  const auto type = scene.fixtures.at(fixtureUuid).typeName;
  const auto hiddenBefore = cfg.GetHiddenFixtureTypes();
  auto *visible = summaryTable->GetColumn(0);
  auto *toggle = dynamic_cast<gui::AccessToggleRenderer *>(visible->GetRenderer());
  Require(toggle != nullptr, "Summary does not use the shared visibility icon");
  const auto item = summaryTable->RowToItem(0);
  Require(toggle->ActivateCell({}, summaryTable->GetModel(), item, visible->GetModelColumn(), nullptr),
          "Summary visibility icon activation was not handled");
  Require(cfg.GetHiddenFixtureTypes().contains(type) != hiddenBefore.contains(type),
          "Summary visibility icon did not toggle the fixture type");
  Require(toggle->ActivateCell({}, summaryTable->GetModel(), item, visible->GetModelColumn(), nullptr),
          "Summary visibility icon could not be toggled again");
  Require(cfg.GetHiddenFixtureTypes() == hiddenBefore,
          "Summary visibility icon did not restore the fixture type filter");
}

void CheckSupportTableAndSummary(ConfigManager &cfg) {
  Support generic;
  generic.uuid = "11111111-1111-4111-8111-111111111112";
  generic.name = "Test support";
  generic.function.clear();
  Support hoist = generic;
  hoist.uuid = "11111111-1111-4111-8111-111111111113";
  hoist.name = "Test hoist";
  hoist.function = "Hoist";
  auto &supports = cfg.GetScene().supports;
  supports.emplace(generic.uuid, generic);
  supports.emplace(hoist.uuid, hoist);

  auto *panel = SupportTablePanel::Instance();
  Require(panel != nullptr, "Supports panel is missing");
  auto *notebook = wxDynamicCast(panel->GetParent(), wxNotebook);
  Require(notebook && notebook->GetPageCount() > 2 &&
              notebook->GetPage(2) == panel &&
              notebook->GetPageText(2) == wxGetTranslation("Supports"),
          "Supports tab lost its existing position or label");
  cfg.SetSelectedSupports({generic.uuid});
  panel->ReloadData();
  Require(panel->GetTableCtrl()->GetItemCount() == supports.size(),
          "Supports table omitted a scene support");
  Require(panel->GetSelectedUuids() == std::vector<std::string>{generic.uuid},
          "Support table reload failed to restore the authoritative selection");

  auto *summary = SummaryPanel::Instance();
  Require(summary != nullptr, "Support summary is missing");
  notebook->SetSelection(2);
  summary->RefreshForActiveSceneTable();
  wxDataViewListCtrl *summaryTable = nullptr;
  for (auto *child : summary->GetChildren()) {
    if ((summaryTable = wxDynamicCast(child, wxDataViewListCtrl)))
      break;
  }
  Require(summaryTable && summaryTable->GetItemCount() == 2,
          "Support summary combined distinct function groups");
  Require(summaryTable->GetTextValue(0, 0) == "1" &&
              summaryTable->GetTextValue(0, 1) ==
                  wxGetTranslation("Unspecified support function") &&
              summaryTable->GetTextValue(1, 0) == "1" &&
              summaryTable->GetTextValue(1, 1) == "Hoist",
          "Support summary misreported an unspecified or authored function");

  const auto originalPreferences = cfg.GetSupportPrintColumns();
  const std::vector<std::string> legacyPreferences{"hoist.id", "type"};
  cfg.SetSupportPrintColumns(legacyPreferences);
  bool cancelled = false;
  wxTheApp->CallAfter([&] {
    for (auto *window : wxTopLevelWindows) {
      auto *dialog = dynamic_cast<ColumnSelectionDialog *>(window);
      if (dialog && dialog->IsModal()) {
        cancelled = true;
        dialog->EndModal(wxID_CANCEL);
        break;
      }
    }
  });
  TablePrinter::ExportCSV(wxGetTopLevelParent(panel), panel->GetTableCtrl(),
                          TablePrinter::TableType::Supports, cfg,
                          panel->GetModelColumnTitles());
  Require(cancelled && cfg.GetSupportPrintColumns() == legacyPreferences,
          "Cancelling Support export rewrote the saved column preferences");
  cfg.SetSupportPrintColumns(originalPreferences);

  auto &fixturelessSupport = cfg.GetScene().supports.at(generic.uuid);
  fixturelessSupport.transform.o = {123.456f, 7.f, 8.f};
  panel->ReloadData();
  panel->SelectByUuid({generic.uuid, hoist.uuid}, false);
  auto &table = *panel->GetTableCtrl();
  using Column = SupportTableColumns::Column;
  ActivateTextCell(table, Column::Name, "Typed Support");
  Require(cfg.GetScene().supports.at(generic.uuid).name == "Typed Support" &&
              cfg.GetScene().supports.at(hoist.uuid).name == "Typed Support",
          "Bulk Support name edit missed its UUID targets");
  ActivateTextCell(table, Column::PositionX, "++0.001");
  const auto world = cfg.GetScene().supports.at(generic.uuid).transform.o;
  Require(std::abs(world[0] - 124.456f) < 0.001f && world[1] == 7.f && world[2] == 8.f,
          "Relative Support position edit lost precision or touched other axes");
  Require(cfg.IsDirty() && cfg.CanUndo(), "Typed edit was not published to project history");
  cfg.Undo();
  Require(cfg.GetScene().supports.at(generic.uuid).transform.o[0] == 123.456f,
          "Undo did not restore the exact Support position");
  cfg.Redo();
  Require(cfg.GetScene().supports.at(generic.uuid).transform.o == world,
          "Redo did not restore the typed edit");
}

void CheckOtherSceneTableEdits(ConfigManager &cfg) {
  const std::string trussUuid = "11111111-1111-4111-8111-111111111114";
  const std::string objectUuid = "11111111-1111-4111-8111-111111111115";
  auto &scene = cfg.GetScene();
  scene.trusses[trussUuid].uuid = trussUuid;
  scene.sceneObjects[objectUuid].uuid = objectUuid;
  const std::array original{123.456f, 7.f, 8.f};
  scene.fixtures.at(fixtureUuid).transform.o = original;
  scene.trusses.at(trussUuid).transform.o = original;
  scene.sceneObjects.at(objectUuid).transform.o = original;

  cfg.SetSceneSelection({.fixtures = {fixtureUuid}, .trusses = {trussUuid},
                         .sceneObjects = {objectUuid}});

  const auto edit = [&]<class Column>(auto &panel, const std::string &uuid,
                                       Column name, Column x, const wxString &value) {
    panel.ReloadData();
    Require(panel.GetSelectedUuids() == std::vector<std::string>{uuid},
            "Scene table reload failed to restore the authoritative selection");
    auto &table = *panel.GetTableCtrl();
    ActivateTextCell(table, name, value);
    ActivateTextCell(table, x, "++0.001");
    const auto settled = cfg.CaptureDirtyState().revision;
    ActivateTextCell(table, x, "++0");
    Require(cfg.CaptureDirtyState().revision == settled, "Zero delta created history");
  };
  using FixtureColumn = FixtureTableColumns::Column;
  using TrussColumn = TrussTableColumns::Column;
  using ObjectColumn = SceneObjectTableColumns::Column;
  edit(*FixtureTablePanel::Instance(), fixtureUuid, FixtureColumn::Name,
       FixtureColumn::PositionX, "Typed Fixture");
  edit(*TrussTablePanel::Instance(), trussUuid, TrussColumn::Name,
       TrussColumn::PositionX, "Typed Truss");
  edit(*SceneObjectTablePanel::Instance(), objectUuid, ObjectColumn::Name,
       ObjectColumn::PositionX, "Typed Object");
  auto shifted = original;
  shifted[0] += 1.f;
  const auto &fixture = scene.fixtures.at(fixtureUuid);
  const auto &truss = scene.trusses.at(trussUuid);
  const auto &object = scene.sceneObjects.at(objectUuid);
  Require(fixture.instanceName == "Typed Fixture" && fixture.transform.o == shifted,
          "Fixture name or exact translation was not applied");
  Require(truss.name == "Typed Truss" && truss.transform.o == shifted,
          "Truss name or exact translation was not applied");
  Require(object.name == "Typed Object" && object.transform.o == shifted,
          "Scene Object name or exact translation was not applied");

  wxString log;
  for (auto *child : ConsolePanel::Instance()->GetChildren()) {
    if (auto *field = dynamic_cast<wxTextCtrl *>(child); field && !field->IsEditable()) {
      log = field->GetValue();
      break;
    }
  }
  Require(log.Contains("Updated fixture Typed Fixture") && log.Contains("Updated truss Typed Truss"),
          "Typed edits lost the existing console feedback");
}
}
class ViewportSmoke : public wxApp {
  MainWindow *frame_ = nullptr;
  FixtureLabelEditor *editor_ = nullptr;
  wxTimer timer_;
  int stage_ = 0, ticks_ = 0, paints_ = 0, resumePaints_ = 0;
  int outcome_ = 1;
  float zoom_ = 0;
  std::string labels_, firstApply_, secondApply_, selectedFamily_;
  std::vector<unsigned char> selectedPixels_;
  std::vector<std::pair<float,float>> idPositions_;
  std::vector<std::pair<float,float>> RenderedIdPositions() {
    std::vector<std::pair<float,float>> positions;
    Viewer2DPanel::Instance()->CaptureFrameNow([&](CommandBuffer buffer,Viewer2DViewState){
      for (size_t i=0; i+2<buffer.commands.size(); ++i) {
        const auto *a=std::get_if<TextCommand>(&buffer.commands[i]);
        const auto *b=std::get_if<TextCommand>(&buffer.commands[i+1]);
        const auto *c=std::get_if<TextCommand>(&buffer.commands[i+2]);
        if (a && b && c && a->text=="I" && b->text=="D" && c->text==":")
          positions.emplace_back(a->x,a->y);
      }
    });
    return positions;
  }
  std::shared_ptr<startup::Metrics> metrics_ = std::make_shared<startup::Metrics>();
  void Menu(int id) {
    wxCommandEvent event(wxEVT_MENU, id);
    frame_->GetEventHandler()->ProcessEvent(event);
  }
  std::vector<unsigned char> Pixels() {
    std::vector<unsigned char> pixels; int width, height;
    Require(Viewer2DPanel::Instance()->RenderToRGBA(pixels, width, height, wxSize(600,600)),
            "2D framebuffer capture failed");
    return pixels;
  }
  void Bold() {
    auto *check = dynamic_cast<wxCheckBox *>(wxWindow::FindWindowByLabel("Bold", editor_));
    Require(check, "Editor Bold property missing");
    check->SetValue(!check->GetValue());
    wxCommandEvent event(wxEVT_CHECKBOX, check->GetId());
    event.SetEventObject(check);
    check->GetEventHandler()->ProcessEvent(event);
  }
  void Select(const std::vector<std::string> &ids) {
    auto *table = FixtureTablePanel::Instance();
    table->SelectByUuid(ids, false);
    auto *control = table->GetTableCtrl();
    wxDataViewEvent event(wxEVT_DATAVIEW_SELECTION_CHANGED, control, control->GetSelection());
    event.SetEventObject(control); control->GetEventHandler()->ProcessEvent(event);
  }
  void Button(int id) {
    wxCommandEvent event(wxEVT_BUTTON,id);
    editor_->GetEventHandler()->ProcessEvent(event);
  }
  FixtureLabelPreview *Preview() {
    for(auto *child:editor_->GetChildren())
      if(auto *preview=dynamic_cast<FixtureLabelPreview *>(child))return preview;
    throw std::runtime_error("Label preview missing");
  }
  void Pointer(FixtureLabelPreview &preview,wxEventType type,wxPoint point) {
    wxMouseEvent event(type);event.SetPosition(point);event.m_leftDown=type!=wxEVT_LEFT_UP;
    preview.GetEventHandler()->ProcessEvent(event);
  }
  void Choice(const char *name,int selection) {
    auto *choice=dynamic_cast<wxChoice *>(editor_->FindWindowByName(name,editor_));
    Require(choice,"Named editor choice missing");choice->SetSelection(selection);
    wxCommandEvent event(wxEVT_CHOICE,choice->GetId());event.SetEventObject(choice);
    choice->GetEventHandler()->ProcessEvent(event);
  }
  void CheckPreviewEditing() {
    auto *preview=Preview();preview->Update();
    CheckFixtureLabelRasterMetrics(); CheckFixtureLabelRasterRegistration(); CheckFixtureLabelInkBalance(); CheckScreenOutlineRaster(); preview->Refresh(false); preview->Update();
    auto &cfg=ConfigManager::Get();const auto before=cfg.CaptureDirtyState();
    const auto bounds=preview->GetComposition().fields[0]->bounds;
    const auto otherFields=preview->GetComposition().fields;
    Choice("fixtureLabelPreviewBackground",1);preview->Update();
    float clear[4];glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    Require(std::abs(clear[0]-.1f)<1e-5f,"Dark preview did not render");
    Require(preview->GetComposition().fields[0]->bounds==bounds,"Background changed text geometry");
    Choice("fixtureLabelPreviewBackground",0);preview->Update();glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    Require(clear[0]==1 && cfg.CaptureDirtyState().revision==before.revision,"Preview background mutated the project");
    auto *automatic = dynamic_cast<wxCheckBox *>(editor_->FindWindowByName("fixtureLabelAutoZoom",editor_));
    Require(automatic && automatic->GetValue(), "Automatic preview framing must start enabled");
    const auto initial = preview->GetPreviewTransform();
    wxMouseEvent wheel(wxEVT_MOUSEWHEEL);
    wheel.m_wheelDelta = 120;
    wheel.m_wheelRotation = -120;
    wheel.SetPosition(wxPoint(80,90));
    preview->GetEventHandler()->ProcessEvent(wheel);
    preview->Update();
    const auto zoomed = preview->GetPreviewTransform();
    Pointer(*preview,wxEVT_MIDDLE_DOWN,{80,90});
    Pointer(*preview,wxEVT_MIDDLE_UP,{85,97});
    const auto transform=preview->GetPreviewTransform();
    Require(std::abs(transform.centerX-zoomed.centerX-5)<1e-6 &&
            std::abs(transform.centerY-zoomed.centerY-7)<1e-6, "Preview pan lost the final sample");
    Require(!automatic->GetValue() && transform.scale < initial.scale, "Manual preview zoom failed");
    auto *initialX=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOffsetX",editor_));
    Require(initialX,"Initial offset control missing");
    // Compare against the stored precision, not the already rounded control text.
    const double originalX=preview->ResolveEditingStyle(
        viewer2d::LoadFixtureLabelOverrides(cfg),fixtureUuid,0,0).x;
    const auto centre=transform.ToScreen((bounds.minX+bounds.maxX)/2,(bounds.minY+bounds.maxY)/2);
    const wxPoint start(std::lround(centre.x),std::lround(centre.y));
    Pointer(*preview,wxEVT_LEFT_DOWN,start);Pointer(*preview,wxEVT_LEFT_UP,start);
    Button(wxID_APPLY);
    Require(cfg.CaptureDirtyState().revision==before.revision,"Click without movement created history");
    // The first unrelated edit must adopt the baseline already shown in preview.
    auto *rotation = dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelRotation",editor_));
    Require(rotation, "Missing rotation control");
    for (double angle : {405.,0.}) {
      rotation->SetValue(angle);
      wxCommandEvent enter(wxEVT_TEXT_ENTER,rotation->GetId());
      enter.SetEventObject(rotation);
      rotation->GetEventHandler()->ProcessEvent(enter);
      Require(rotation->GetValue() == viewer2d::NormalizeDegrees(angle), "Enter did not normalize degrees");
      Require(editor_->IsModal() && preview->GetComposition().fields[0]->rotation.Active() == (angle != 0),
              "Enter did not commit rotation to the open draft");
    }
    const auto originalText=preview->GetComposition().text;
    auto *outlineWidth=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOutlineWidth",editor_));
    auto *offsetY=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOffsetY",editor_));
    Require(outlineWidth && offsetY,"Editor presentation controls missing");
    const double originalWidth=outlineWidth->GetValue(),originalY=offsetY->GetValue();
    for (double width : {originalWidth+.001,originalWidth}) {
      outlineWidth->SetValue(width);
      wxCommandEvent edit(wxEVT_TEXT,outlineWidth->GetId());edit.SetEventObject(outlineWidth);
      outlineWidth->GetEventHandler()->ProcessEvent(edit);
      preview->Update();
      Require(preview->GetPreviewTransform().scale==transform.scale,"Outline edit changed preview framing");
      const auto &updated=preview->GetComposition().text;
      Require(updated.size()==originalText.size(),"Outline edit changed glyph count");
      for(size_t i=0;i<updated.size();++i)
        Require(updated[i].x==originalText[i].x && updated[i].y==originalText[i].y,
                "First outline edit moved a label baseline");
      Require(offsetY->GetValue()==originalY,"Outline edit changed the numeric offset");
    }
    Pointer(*preview,wxEVT_LEFT_DOWN,start);Pointer(*preview,wxEVT_MOTION,start+wxPoint(20,-10));
    Require(preview->IsDragging(),"Preview did not begin a label drag");
    wxKeyEvent escape(wxEVT_CHAR_HOOK); escape.m_keyCode=WXK_ESCAPE;
    preview->GetEventHandler()->ProcessEvent(escape);
    Require(editor_->IsShown(),"Escape closed the editor during a drag");
    Require(!preview->IsDragging() && !wxWindow::GetCapture(),"Cancel left mouse capture active");
    Require(preview->GetComposition().fields[0]->bounds==bounds,"Cancelled drag changed draft geometry");
    Pointer(*preview,wxEVT_LEFT_DOWN,start);Pointer(*preview,wxEVT_MOTION,start+wxPoint(20,-10));
    preview->Update();
    Require(preview->GetPreviewTransform().scale==transform.scale,"Drag changed the preview scale");
    const auto moved=preview->GetComposition().fields[0]->bounds;
    Require(std::abs(moved.minX-bounds.minX-20/transform.scale)<1e-5,"Drag X conversion failed");
    Require(std::abs(moved.minY-bounds.minY-10/transform.scale)<1e-5,"Drag Y conversion failed");
    Pointer(*preview,wxEVT_LEFT_UP,start+wxPoint(20,-10));
    for(int field=1;field<3;++field)
      if(otherFields[field])Require(preview->GetComposition().fields[field]->bounds==otherFields[field]->bounds,
                                  "Dragging one field reflowed another legacy field");
    auto *x=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOffsetX",editor_));
    auto *y=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOffsetY",editor_));
    Require(x && y,"Offset controls missing");
    Require(std::abs(x->GetValue()-originalX-20/transform.scale)<.0006,"Drag did not synchronize numeric X");
    const double committedX=x->GetValue(),committedY=y->GetValue();
    Pointer(*preview,wxEVT_LEFT_DOWN,start+wxPoint(20,-10));
    Pointer(*preview,wxEVT_MOTION,start+wxPoint(30,-20));
    preview->ReleaseMouse();wxMouseCaptureLostEvent loss(preview->GetId());
    preview->GetEventHandler()->ProcessEvent(loss);
    Require(!preview->IsDragging() && !wxWindow::GetCapture(),"Capture loss left an active drag");
    Require(x->GetValue()==committedX && y->GetValue()==committedY,"Capture loss retained draft movement");
    Require(!wxWindow::GetCapture() && cfg.CaptureDirtyState().revision==before.revision,"Drag committed before Apply");
    Choice("fixtureLabelView",1);Choice("fixtureLabelView",2);Choice("fixtureLabelView",3);Choice("fixtureLabelView",0);
    preview->Update();
    Require(preview->GetPreviewTransform().scale == transform.scale, "Manual zoom lost on view change");
    automatic->SetValue(true);
    wxCommandEvent enable(wxEVT_CHECKBOX,automatic->GetId());
    enable.SetEventObject(automatic);
    automatic->GetEventHandler()->ProcessEvent(enable);
    preview->Update();
    Require(preview->GetComposition().fields[0]->bounds==moved,"View change lost the dragged draft offset");
    Bold();
  }
  void ApplyAndObservePaint() {
    struct Probe { bool called=false; CommandBuffer commands; };
    const auto probe=std::make_shared<Probe>();
    auto *panel=Viewer2DPanel::Instance();
    const auto before=panel->GetViewState();
    panel->CaptureFrameAsync([probe](CommandBuffer commands,Viewer2DViewState){probe->called=true;probe->commands=std::move(commands);});
    Button(wxID_APPLY);
    Require(probe->called,"Apply did not render while its modal owner was disabled");
    const auto *width=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOutlineWidth",editor_));
    Require(width,"Outline width control missing");
    bool outline=false;
    for(const auto &command:probe->commands.commands)
      if(const auto *text=std::get_if<TextCommand>(&command))
        outline|=text->style.IsComposedGlyph() &&
            text->style.glyphOutline && std::abs(text->style.outlineWidth-width->GetValue())<1e-6;
    Require(outline,"Natural viewport paint omitted the configured text outline");
    const auto after=panel->GetViewState();
    Require(before.zoom==after.zoom && before.offsetPixelsX==after.offsetPixelsX &&
            before.offsetPixelsY==after.offsetPixelsY && before.view==after.view,"Apply changed the camera");
  }
  void CloseEditor() {
    if(editor_->IsModal())editor_->EndModal(wxID_CANCEL);else editor_->Hide();
    editor_->Destroy();editor_=nullptr;
  }
  void SnapshotEditor(bool wide=false) {
    const char *path=std::getenv("PERASTAGE_SMOKE_SCREENSHOT");
    if(!path)return;
    Preview()->Update();
    const auto size=editor_->GetSize();
    const auto position=editor_->GetScreenPosition();
    wxBitmap bitmap(size);wxMemoryDC target(bitmap);wxScreenDC screen;
    target.Blit(0,0,size.x,size.y,&screen,position.x,position.y);
    target.SelectObject(wxNullBitmap);
    std::string file=std::string(path)+(wide?".wide.png":"");
    if(std::filesystem::exists(file))file+=".reload.png";
    Require(bitmap.SaveFile(wxString::FromUTF8(file),wxBITMAP_TYPE_PNG),"Editor screenshot failed");
  }
public:
  wxAppTraits *CreateTraits() override { return new SmokeTraits; }
  bool OnInit() override {
    scratch = std::filesystem::absolute(argv[1].ToStdString());
    std::filesystem::create_directories(scratch);
    SetAppName("Perastage"); wxInitAllImageHandlers();
    auto &cfg = ConfigManager::Get();
    if (argc >= 3) {
      using namespace perastage::tables;
      const auto settings = ReadPresentationSettings(cfg.GetValue(kPresentationPreferenceKey).value_or(""));
      Require(settings.tables.contains("fixtures") &&
                  settings.tables.at("fixtures").activePreset == "geometry",
              "A restart lost the personal table presentation");
    }
    if (argc < 3) {
      cfg.SetValue("layout_view_mode", "2d_layout_view");
      cfg.SetFloat("view2d_zoom", 8);
      Fixture fixture; fixture.uuid = fixtureUuid; fixture.instanceName = "LITE BEYE 10R4";
      fixture.fixtureId = 1; fixture.address = "1.001"; fixture.typeName = "Smoke";
      cfg.GetScene().fixtures.emplace(fixture.uuid, fixture);
      Require(cfg.SaveProject((scratch/"scene.pstg").string()), "Synthetic PSTG save failed");
    }
    frame_ = new MainWindow("2D viewport regression smoke", nullptr, metrics_);
    SetTopWindow(frame_);
    frame_->LoadStartupProjectFromPath((scratch/"scene.pstg").string());
    timer_.SetOwner(this); Bind(wxEVT_TIMER, &ViewportSmoke::Tick, this); timer_.Start(100);
    return true;
  }
  int OnRun() override { wxApp::OnRun(); return outcome_; }
  void Tick(wxTimerEvent &) {
    try {
      Require(++ticks_ < 600, "GUI smoke timed out");
      auto &cfg = ConfigManager::Get();
      auto *panel = Viewer2DPanel::Instance();
      if (frame_->IsStartupInitializationPending() || !panel || panel->HasPendingResourceLoading()) return;
      auto *manager = wxAuiManager::GetManager(frame_);
      Require(manager && manager->GetPane("2DViewport").IsShown() && panel->IsShownOnScreen(),
              "Actual 2D viewport is not visible");
      if(!editor_ || !editor_->IsModal())
        Require(panel->IsEnabled() && frame_->IsEnabled(), "Viewport remains disabled after loading");
      else Require(panel->IsThisEnabled(),"Modal editor disabled viewport presentation locally");
      if(stage_==5 && (!Preview()->IsShownOnScreen() || Preview()->GetPreviewTransform().scale<=0))return;
      std::cout << "Viewport smoke stage " << stage_ << std::endl;
      switch (stage_++) {
      case 0: {
        Require(metrics_->viewer2DConstructions == 1 && metrics_->viewer3DConstructions == 0,
                "Saved 2D startup broke lazy viewport creation");
        panel->Bind(wxEVT_PAINT, [this](wxPaintEvent &e) { ++paints_; e.Skip(); });
        zoom_ = panel->GetViewState().zoom;
        wxMouseEvent wheel(wxEVT_MOUSEWHEEL); wheel.m_wheelRotation = 120; wheel.m_wheelDelta = 120;
        panel->GetEventHandler()->ProcessEvent(wheel);
        Require(panel->GetViewState().zoom > zoom_, "Wheel zoom failed immediately after startup");
        break;
      }
      case 1:
        // Consume a queued paint while project-loading interaction is locked.
        panel->Disable(); panel->SetView(panel->GetView()); panel->Update();
        resumePaints_ = paints_; panel->Enable(); break;
      case 2:
        Require(paints_ > resumePaints_, "Re-enabling did not present the consumed load-time paint");
        Require(frame_->LoadProjectFromPath((scratch/"scene.pstg").string(), true), "Open while in 2D failed");
        break;
      case 3: {
        wxMouseEvent wheel(wxEVT_MOUSEWHEEL); wheel.m_wheelRotation = 120; wheel.m_wheelDelta = 120;
        const float before = panel->GetViewState().zoom;
        panel->GetEventHandler()->ProcessEvent(wheel);
        Require(panel->GetViewState().zoom > before, "Wheel zoom failed after project open");
        Select({fixtureUuid});
        Require(cfg.GetSelectedFixtures() == std::vector<std::string>{fixtureUuid}, "Table selection failed");
        selectedPixels_ = Pixels();
        cfg.SetSelectedFixtures({}); panel->UpdateScene(false);
        Require(Pixels() != selectedPixels_, "Viewport does not display selection outlines");
        Select({fixtureUuid});
        Require(Pixels() == selectedPixels_, "Table re-selection after scene/history synchronization is stale");
        Select({});
        const wxSize size = panel->GetClientSize();
        wxMouseEvent down(wxEVT_LEFT_DOWN); down.SetPosition({size.x/2,size.y/2}); down.m_leftDown = true;
        panel->GetEventHandler()->ProcessEvent(down);
        wxMouseEvent up(wxEVT_LEFT_UP); up.SetPosition(down.GetPosition());
        panel->GetEventHandler()->ProcessEvent(up);
        Require(!cfg.GetSelectedFixtures().empty(), "Picking a fixture from 2D failed");
        break;
      }
      case 4:
        Menu(ID_View_Layout_Default);
        Require(Viewer3DPanel::Instance() && Viewer3DPanel::Instance()->IsShownOnScreen(),
                "Actual 3D viewport is not visible");
        timer_.Stop();
        CheckViewer3DPaintContext(*Viewer3DPanel::Instance());
        timer_.Start(100);
        Menu(ID_View_Layout_2D);
        Menu(ID_View_Layout_Default); Menu(ID_View_Layout_2D);
        Require(Viewer3DPanel::Instance() && !Viewer3DPanel::Instance()->IsShownOnScreen(), "Mode switching failed");
        editor_ = new FixtureLabelEditor(frame_, cfg, 0);
        CallAfter([dialog=editor_]{dialog->ShowModal();}); break;
      case 5: {
        labels_ = cfg.GetValue("label_fixture_overrides").value_or("");
        idPositions_=RenderedIdPositions();
        Require(!idPositions_.empty(),"Synthetic canonical ID label missing");
        CheckPreviewEditing();
        const auto previousFace = Preview()->GetComposition().text.front().style.fontResource;
        const auto catalog = typography::GetFontCatalog(ProjectUtils::GetResourceRoot());
        const auto previousResource = catalog->FindResource(previousFace);
        Require(bool(previousResource), "The initial preview face is unavailable");
        selectedFamily_ = previousResource->family == "Source Sans 3" ? "Noto Serif" : "Source Sans 3";
        if (const auto *external = std::getenv("PERASTAGE_SMOKE_INSTALLED_FONT");
            external && *external && previousResource->family != external) selectedFamily_ = external;
        auto *picker = dynamic_cast<gui::DocumentFontChoice *>(
            editor_->FindWindowByName("fixtureLabelFontFamily", editor_));
        Require(picker, "Fixture label font picker missing");
        const auto reference = picker->GetReference();
        picker->Popup();
        font_picker_probe::Filter(*picker, wxString::FromUTF8(selectedFamily_));
        Require(Preview()->GetComposition().text.front().style.fontResource != previousFace &&
                picker->GetReference() == reference &&
                cfg.GetValue("label_fixture_overrides").value_or("") == labels_,
                "Browsing did not preview the face independently of the draft and project");
        font_picker_probe::Press(*picker, WXK_ESCAPE);
        Require(Preview()->GetComposition().text.front().style.fontResource == previousFace,
                "Escape did not restore the previous fixture font");
        picker->Popup();
        font_picker_probe::Filter(*picker, wxString::FromUTF8(selectedFamily_));
        Choice("fixtureLabelView", 1);
        Require(!picker->IsPopupShown(), "Changing fixture orientation left a preview active");
        Choice("fixtureLabelView", 0);
        auto *scope = dynamic_cast<wxChoice *>(editor_->FindWindowByName("fixtureLabelScope", editor_));
        Require(scope && scope->GetCount() > 1, "Fixture editor scope choices are missing");
        const int appliedScope = scope->GetSelection();
        picker->Popup();
        font_picker_probe::Filter(*picker, wxString::FromUTF8(selectedFamily_));
        Choice("fixtureLabelScope", 1 - appliedScope);
        Require(!picker->IsPopupShown(), "Changing editing scope left a preview active");
        Choice("fixtureLabelScope", appliedScope);
        picker->Popup();
        font_picker_probe::Filter(*picker, wxString::FromUTF8(selectedFamily_));
        font_picker_probe::Pointer(*picker, wxEVT_LEFT_DOWN, font_picker_probe::List(*picker).GetSelection());
        const auto selectedFace = Preview()->GetComposition().text.front().style.fontResource;
        Require(!selectedFace.empty() && selectedFace != previousFace,
                "Font selection did not immediately change the preview glyphs");
        SnapshotEditor();ApplyAndObservePaint();
        firstApply_=cfg.GetValue("label_fixture_overrides").value_or("");
        Require(firstApply_!=labels_,"First Apply did not commit");
        Require(firstApply_.find(selectedFamily_) != std::string::npos,
                "First Apply did not persist the approved family");
        Require(RenderedIdPositions()==idPositions_,"Editing Name moved the inherited ID baseline");
        auto *width=dynamic_cast<wxSpinCtrlDouble *>(editor_->FindWindowByName("fixtureLabelOutlineWidth",editor_));
        Require(width,"Outline width control missing");
        width->SetValue(std::abs(width->GetValue()-.040)<1e-5?.031:.040);
        wxCommandEvent edit(wxEVT_TEXT,width->GetId());edit.SetEventObject(width);width->GetEventHandler()->ProcessEvent(edit);
        ApplyAndObservePaint();SnapshotEditor(true);secondApply_=cfg.GetValue("label_fixture_overrides").value_or("");
        Require(secondApply_!=firstApply_,"Second Apply did not commit");
        const auto revision=cfg.CaptureDirtyState().revision;Button(wxID_APPLY);
        Require(cfg.CaptureDirtyState().revision==revision,"No-op Apply created history");
        CloseEditor();break;
      }
      case 6: {
        CommandBuffer commands;
        panel->CaptureFrameNow([&](CommandBuffer buffer, Viewer2DViewState) { commands = std::move(buffer); });
        bool composed = false;
        for (const auto &command : commands.commands)
          if (const auto *text = std::get_if<TextCommand>(&command))
            if (const auto face = typography::GetFontCatalog(ProjectUtils::GetResourceRoot())
                                       ->FindResource(text->style.fontResource))
              composed |= face->family == selectedFamily_;
        Require(composed, "Edited labels are absent from real viewport capture");
        const auto applied = cfg.GetValue("label_fixture_overrides");
        Menu(ID_Edit_Undo); Require(cfg.GetValue("label_fixture_overrides").value_or("")==firstApply_,"Undo second Apply failed");
        Menu(ID_Edit_Undo); Require(cfg.GetValue("label_fixture_overrides").value_or("")==labels_,"Undo first Apply failed");
        Menu(ID_Edit_Redo); Require(cfg.GetValue("label_fixture_overrides").value_or("")==firstApply_,"Redo first Apply failed");
        Menu(ID_Edit_Redo); Require(cfg.GetValue("label_fixture_overrides")==applied,"Redo second Apply failed");
        panel->SetSelectedUuids({fixtureUuid}); Pixels();
        labels_ = applied.value_or("");
        editor_ = new FixtureLabelEditor(frame_, cfg, 0); editor_->Show(); break;
      }
      case 7: {
        auto *picker = dynamic_cast<gui::DocumentFontChoice *>(
            editor_->FindWindowByName("fixtureLabelFontFamily", editor_));
        Require(picker && picker->ConfirmFamily(selectedFamily_ == "Noto Serif" ? "Source Sans 3" : "Noto Serif"),
                "Could not change the draft font");
        Bold(); Button(wxID_RESET); Button(wxID_CANCEL); CloseEditor();
        Require(cfg.GetValue("label_fixture_overrides").value_or("") == labels_, "Closing committed an unapplied draft");
        cfg.SetValue("layout_perspective", manager->SavePerspective().ToStdString());
        Require(cfg.SaveProject((scratch/"scene.pstg").string()), "Save with a 2D perspective failed");
        Require(frame_->LoadProjectFromPath((scratch/"scene.pstg").string(), false), "Reload with perspective failed");
        Require(cfg.GetValue("label_fixture_overrides").value_or("") == labels_,
                "Reopening the project changed the saved fixture font reference");
        break;
      }
      case 8:
        editor_=new FixtureLabelEditor(frame_,cfg,0);editor_->Show();break;
      case 9:
        labels_=cfg.GetValue("label_fixture_overrides").value_or("");Bold();Button(wxID_OK);
        Require(!editor_->IsShown() && cfg.GetValue("label_fixture_overrides").value_or("")!=labels_,"OK did not apply and close");
        CloseEditor();break;
      case 10:
        timer_.Stop();
        CheckFixtureLabelCompositionParity(*frame_,scratch);
        CheckFixtureLabelCompositionParity(*frame_,scratch,true);
        CheckLayoutLabelSelection(*frame_);
        CheckLayoutLabelCapture(*frame_,scratch);
        CheckLayoutTextEditorFontSelection(*frame_);
        Require(Pixels().size() == 600*600*4, "Viewport capture failed after reload");
        table_presentation_probe::Check(*frame_, cfg);
        CheckLayerAccessColumns(cfg);
        CheckGroupAccessIcons(cfg);
        CheckFixtureOrderAndSummary(cfg);
        CheckSupportTableAndSummary(cfg);
        CheckOtherSceneTableEdits(cfg);
        CheckSceneObjectProperties(*frame_, cfg);
        CheckStandardEntityPlacementCancellation(*frame_, cfg);
        CheckFocusPointViewport(*frame_, cfg, true);
        CheckFocusPointViewport(*frame_, cfg, false);
        scene_file_drop_probe::Check(*frame_, cfg, scratch);
        outcome_ = 0; timer_.Stop(); frame_->Destroy(); ExitMainLoop();
        std::cout << "Viewport regression smoke passed" << std::endl; break;
      }
    } catch (const std::exception &error) {
      std::cerr << "Viewport regression smoke FAILED: " << error.what() << std::endl;
      timer_.Stop(); if (editor_) CloseEditor(); frame_->Destroy(); ExitMainLoop();
    }
  }
};
wxIMPLEMENT_APP(ViewportSmoke);
