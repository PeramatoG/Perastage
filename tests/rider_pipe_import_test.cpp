#include <cassert>
#include <cmath>
#include <string>
#include <wx/init.h>

#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "native_pipe.h"
#include "riderimporter.h"
#include "stock_run.h"
#include <limits>

namespace {

constexpr float kEpsilon = 0.001f;

// Compares scene dimensions within the importer test tolerance.
bool NearlyEqual(float a, float b) { return std::abs(a - b) < kEpsilon; }

} // namespace

// Verifies pipe target expansion and native tube creation.
int main() {
  wxInitializer initializer;
  assert(initializer.IsOk());

  auto &cfg = ConfigManager::Get();

  cfg.Reset();
  const std::string pipeWithLengthText = "ILUMIN\n"
                                         "LX1\n"
                                         "2 BLINDER 2 PRO\n"
                                         "RIGGING\n"
                                         "1 PIPE 14m PARA LX1\n";
  assert(RiderImporter::ImportText(pipeWithLengthText));

  const auto &pipeWithLengthScene = cfg.GetScene();
  assert(pipeWithLengthScene.sceneObjects.empty());
  assert(pipeWithLengthScene.trusses.size() == 1);
  assert(pipeWithLengthScene.fixtures.size() == 2);

  bool foundPipeObject = false;
  for (const auto &[uuid, object] : pipeWithLengthScene.trusses) {
    (void)uuid;
    foundPipeObject = true;
    assert(object.name == "PIPE LX1");
    assert(object.nativePipe && !object.nativePipe->wallMm);
    assert(object.widthMm == 50 && object.heightMm == 50);
    assert(object.transform.u[0] == 1 && object.lengthMm == 14000);
    assert(object.transform.o[0] == -7000 &&
           object.positionName == object.name.substr(5));
    assert(std::filesystem::exists(PathUtils::PathFromUtf8(object.symbolFile)));
  }
  assert(foundPipeObject);

  for (const auto &[uuid, fixture] : pipeWithLengthScene.fixtures) {
    (void)uuid;
    assert(fixture.positionName == "LX1");
    assert(NearlyEqual(fixture.transform.o[1], -2000.0f));
    assert(NearlyEqual(fixture.transform.o[2], 10000.0f));
  }

  cfg.Reset();
  const std::string defaultPipeLengthText = "RIGGING\n"
                                            "3 VARAS PARA PUENTES LX\n";
  assert(RiderImporter::ImportText(defaultPipeLengthText));

  const auto &defaultPipeLengthScene = cfg.GetScene();
  assert(defaultPipeLengthScene.sceneObjects.empty());
  assert(defaultPipeLengthScene.trusses.size() == 3);

  int lx1Count = 0;
  int lx2Count = 0;
  int lx3Count = 0;
  for (const auto &[uuid, object] : defaultPipeLengthScene.trusses) {
    (void)uuid;
    if (object.layer == "pos LX1")
      ++lx1Count;
    else if (object.layer == "pos LX2")
      ++lx2Count;
    else if (object.layer == "pos LX3")
      ++lx3Count;
    assert(object.name == ("PIPE " + object.layer.substr(4)));
    assert(object.nativePipe && !object.nativePipe->wallMm);
    assert(object.widthMm == 50 && object.heightMm == 50);
    assert(object.transform.u[0] == 1 && object.lengthMm == 14000);
    assert(object.transform.o[0] == -7000 &&
           object.positionName == object.name.substr(5));
    assert(std::filesystem::exists(PathUtils::PathFromUtf8(object.symbolFile)));
  }
  assert(lx1Count == 1);
  assert(lx2Count == 1);
  assert(lx3Count == 1);

  cfg.Reset();
  const std::string pipeCoordinateOverrideText =
      "ILUMIN\n"
      "LX1\n"
      "1 BLINDER 2 PRO\n"
      "RIGGING\n"
      "1 PIPE 10m PARA LX1 (1, 3, 7)\n";
  assert(RiderImporter::ImportText(pipeCoordinateOverrideText));

  const auto &pipeCoordinateOverrideScene = cfg.GetScene();
  assert(pipeCoordinateOverrideScene.fixtures.size() == 1);
  const auto fixtureIt = pipeCoordinateOverrideScene.fixtures.begin();
  assert(NearlyEqual(fixtureIt->second.transform.o[1], 3000.0f));
  assert(NearlyEqual(fixtureIt->second.transform.o[2], 7000.0f));

  const auto &pipe = pipeCoordinateOverrideScene.trusses.begin()->second;
  assert((pipe.transform.o == std::array<float, 3>{1000, 3000, 7000}));
  auto other = rigging::ResizePipe(pipe, {3000, 60, 2});
  assert(other && other.instance.uuid == pipe.uuid &&
         other.instance.symbolFile != pipe.symbolFile);
  assert(other.instance.transform.o == pipe.transform.o);
  assert(!rigging::ResizePipe(pipe, {3000, 60, 30}));
  assert(!rigging::ResizePipe(pipe, {3000, 0}));
  assert(pipe.lengthMm == 10000);
  assert(rigging::ResizePipe(pipe, *pipe.nativePipe).instance.symbolFile ==
         pipe.symbolFile);

  cfg.Reset();
  cfg.SetValue("rider_layer_mode", "type");
  assert(RiderImporter::ImportText("RIGGING\n1 PIPE 5m PARA LX1\n"));
  assert(cfg.GetScene().trusses.begin()->second.layer == "truss LX1");
  for (float invalid :
       {-1.f, 0.f, 1000001.f, std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN()})
    assert(rigging::PlanRun(invalid).segments.empty());
  for (float length : {500.f, 3500.f, 8000.f, 14000.f, 14000.5f, 1000000.f}) {
    auto run = rigging::PlanRun(length);
    assert(run.spanMm == length && run.segments.size() < 400);
    float offset = 0;
    for (const auto &part : run.segments) {
      assert(part.offsetMm == offset);
      offset += part.lengthMm;
    }
    if (length == 14000.5f)
      assert(run.segments.back().residual);
    else
      for (size_t i = 0; i < run.segments.size(); i++)
        assert(run.segments[i].lengthMm ==
               run.segments[run.segments.size() - 1 - i].lengthMm);
  }
  auto restricted = rigging::PlanRun(6000, {false, true, false, false});
  assert(restricted.segments.size() == 3 &&
         restricted.segments[1].lengthMm == 2000);
  assert(rigging::PlanRun(500, {true, true, true, false}).unfulfilledMm == 500);
  auto run = rigging::PlanRun(14000);
  assert(run.segments.size() == 5 && run.segments[2].lengthMm == 2000);
  return 0;
}
