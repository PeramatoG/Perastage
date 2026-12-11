// This file is part of Perastage. License: GPL-3.0-or-later.
// Run against the application objects with run_viewport_regression_smoke.py.
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "focus/fixture_pose.h"
#include "focus/focus_preferences.h"
#include "mainwindow.h"
#include "mainwindow/ids/mainwindow_command_ids.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <wx/apptrait.h>
#include <wx/stdpaths.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

namespace {
namespace focus = perastage::focus;
namespace fs = std::filesystem;
constexpr auto kFixture = "10000000-0000-4000-8000-000000000001";
constexpr auto kTarget = "10000000-0000-4000-8000-000000000002";
fs::path scratch;

void Require(bool condition, const char *message) {
  if (!condition) throw std::runtime_error(message);
}

class SmokePaths final : public wxStandardPaths {
public:
  wxString GetUserDataDir() const override {
    return wxString::FromUTF8(PathUtils::PathToUtf8(scratch));
  }
};
class SmokeTraits final : public wxGUIAppTraits {
public:
  wxStandardPaths &GetStandardPaths() override { return paths_; }

private:
  SmokePaths paths_;
};

void WriteGdtf(const std::string &filename) {
  constexpr std::string_view xml = R"xml(<?xml version="1.0" encoding="UTF-8"?>
<GDTF DataVersion="1.2"><FixtureType Name="Focus smoke" Manufacturer="Perastage"
    FixtureTypeID="20000000-0000-4000-8000-000000000001">
  <AttributeDefinitions>
    <ActivationGroups/>
    <FeatureGroups><FeatureGroup Name="Position" Pretty="Position">
      <Feature Name="PanTilt"/>
    </FeatureGroup></FeatureGroups>
    <Attributes>
      <Attribute Name="Pan" Pretty="Pan" Feature="Position.PanTilt" PhysicalUnit="Angle"/>
      <Attribute Name="Tilt" Pretty="Tilt" Feature="Position.PanTilt" PhysicalUnit="Angle"/>
    </Attributes>
  </AttributeDefinitions>
  <Models>
    <Model Name="Base" PrimitiveType="Cube" Length="0.35" Width="0.35" Height="0.1"/>
    <Model Name="Head" PrimitiveType="Cube" Length="0.25" Width="0.4" Height="0.8"/>
  </Models>
  <Geometries><Geometry Name="Fixture" Model="Base">
    <Axis Name="Pan"><Axis Name="Tilt"><Beam Name="Emitter" Model="Head"/></Axis></Axis>
  </Geometry></Geometries>
  <DMXModes><DMXMode Name="Virtual" Geometry="Fixture"><DMXChannels>
    <DMXChannel Offset="None" Geometry="Pan"><LogicalChannel Attribute="Pan">
      <ChannelFunction Attribute="Pan" DMXFrom="0/1" PhysicalFrom="-270" PhysicalTo="270"/>
    </LogicalChannel></DMXChannel>
    <DMXChannel Offset="None" Geometry="Tilt"><LogicalChannel Attribute="Tilt">
      <ChannelFunction Attribute="Tilt" DMXFrom="0/1" PhysicalFrom="-120" PhysicalTo="120"/>
    </LogicalChannel></DMXChannel>
  </DMXChannels></DMXMode></DMXModes>
</FixtureType></GDTF>)xml";
  wxFFileOutputStream file(wxString::FromUTF8(filename));
  Require(file.IsOk(), "Could not create fixture archive");
  wxZipOutputStream zip(file);
  Require(zip.PutNextEntry("description.xml"), "Could not create fixture description");
  zip.Write(xml.data(), xml.size());
  Require(zip.Close(), "Could not finish fixture archive");
}

class FocusViewportSmoke final : public wxApp {
public:
  wxAppTraits *CreateTraits() override { return new SmokeTraits; }

  bool OnInit() override {
    scratch = fs::absolute(PathUtils::PathFromUtf8(argv[1].utf8_string()));
    SetAppName("Perastage");
    wxInitAllImageHandlers();
    auto &config = ConfigManager::Get();
    config.Reset();
    config.SetValue("layout_view_mode", "2d_layout_view");
    config.SetFloat("view2d_zoom", 6);
    config.SetValue(focus::kMode, "conventional");
    config.SetValue(focus::kLines, "never");

    const auto gdtf = PathUtils::PathToUtf8(scratch / "focus-smoke.gdtf");
    WriteGdtf(gdtf);
    Fixture fixture;
    fixture.uuid = kFixture;
    fixture.instanceName = "Focus smoke";
    fixture.fixtureId = 1;
    fixture.gdtfSpec = gdtf;
    fixture.gdtfMode = "Virtual";
    fixture.focus = kTarget;
    fixture.transform.o = {0, 0, 2000};
    config.GetScene().fixtures.emplace(kFixture, fixture);
    SceneObject target;
    target.uuid = kTarget;
    target.name = "Aim";
    target.kind = SceneObjectKind::FocusPoint;
    target.transform.o = {1500, 1000, 0};
    Matrix marker;
    marker.u[0] = marker.v[1] = marker.w[2] = 0.1f;
    target.geometries.emplace_back("primitive:sphere", marker);
    config.GetScene().sceneObjects.emplace(kTarget, target);

    const auto project = PathUtils::PathToUtf8(scratch / "focus-smoke.pstg");
    Require(config.SaveProject(project), "Could not save focus smoke project");
    frame_ = new MainWindow("Focus pose smoke");
    SetTopWindow(frame_);
    frame_->LoadStartupProjectFromPath(project);
    timer_.SetOwner(this);
    Bind(wxEVT_TIMER, &FocusViewportSmoke::Check, this);
    timer_.Start(100);
    return true;
  }

  int OnRun() override {
    wxApp::OnRun();
    return result_;
  }

private:
  static std::vector<unsigned char> Pixels(Viewer2DPanel &panel) {
    std::vector<unsigned char> rgba;
    int width = 0, height = 0;
    Require(panel.RenderToRGBA(rgba, width, height, wxSize(640, 480)) &&
                width == 640 && height == 480,
            "2D fixture capture failed");
    return rgba;
  }

  void Check(wxTimerEvent &) {
    try {
      Require(++ticks_ < 500, "Focus viewport smoke timed out");
      if (frame_->IsStartupInitializationPending() || frame_->IsStartupProjectLoadPending())
        return;
      auto &config = ConfigManager::Get();
      const auto &fixture = config.GetScene().fixtures.at(kFixture);
      if (!checked2d_) {
        auto *panel = Viewer2DPanel::Instance();
        if (!panel || !panel->IsShownOnScreen() || panel->HasPendingResourceLoading()) return;
        const auto *pose = panel->InspectFixturePose(fixture);
        Require(pose && pose->status == focus::Status::Aimed && pose->tiltDegrees,
                "2D did not evaluate a fixture after reopening its PSTG");
        aimedTilt_ = *pose->tiltDegrees;
        const auto aimed = Pixels(*panel);
        config.SetValue(focus::kLines, "always");
        Require(aimed == Pixels(*panel), "Viewport guides leaked into an offscreen capture");
        config.SetValue(focus::kLines, "never");
        config.SetValue(focus::kMode, "disabled");
        Require(aimed != Pixels(*panel), "2D geometry pixels did not change");
        config.SetValue(focus::kMode, "conventional");
        Require(aimed == Pixels(*panel), "2D geometry did not return to its evaluated pose");
        checked2d_ = true;
        wxCommandEvent view(wxEVT_MENU, ID_View_Layout_Default);
        frame_->ProcessWindowEvent(view);
        return;
      }

      auto *panel = Viewer3DPanel::Instance();
      if (!panel || !panel->IsShownOnScreen() || panel->HasPendingScenePreparation()) return;
      const auto *pose = panel->InspectFixturePose(fixture);
      Require(pose && pose->status == focus::Status::Aimed && pose->tiltDegrees &&
                  *pose->tiltDegrees == aimedTilt_, "2D and 3D disagree on the evaluated pose");
      Require(fixture.transform.o == focus::Point{0, 0, 2000} && fixture.transform.u == Matrix{}.u &&
                  fixture.transform.v == Matrix{}.v && fixture.transform.w == Matrix{}.w,
              "Evaluation altered the source installation");
      config.GetScene().sceneObjects.at(kTarget).transform.o = {-2000, 1000, 1300};
      config.MarkDirty();
      const auto *moved = panel->InspectFixturePose(fixture);
      Require(moved && moved->status == focus::Status::Aimed && moved->tiltDegrees &&
                  std::abs(*moved->tiltDegrees - aimedTilt_) > 3.0f,
              "Moving the target did not update its dependent pose");
      Require(fixture.transform.o == focus::Point{0, 0, 2000},
              "Moving the target changed the installation");
      std::cout << "Focus viewport smoke passed" << std::endl;
      result_ = 0;
    } catch (const std::exception &error) {
      std::cerr << "Focus viewport smoke failed: " << error.what() << std::endl;
    }
    timer_.Stop();
    frame_->Destroy();
    ExitMainLoop();
  }

  MainWindow *frame_ = nullptr;
  wxTimer timer_;
  int ticks_ = 0;
  int result_ = 1;
  bool checked2d_ = false;
  float aimedTilt_ = 0;
};
} // namespace

wxIMPLEMENT_APP(FocusViewportSmoke);
