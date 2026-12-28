#include "support/live_authorization.h"
#include "configmanager.h"
#include "file_import_utils.h"
#include "filesystem_path_utils.h"
#include "gdtf/gdtf_mode_channel_browser.h"
#include "gdtf_archive_reader.h"
#include "json.hpp"
#include "live/scene_build.h"
#include "live_command.h"
#include "local_ipc/local_ipc_transport.h"
#include "runtime_storage.h"
#include "stock_run.h"
#include "support/zip_test_utils.h"
#include <algorithm>
#include "properties/screen_geometry.h"
#include "loose_model.h"
#include "filesystem_path_utils.h"
#include <fstream>
#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
using namespace perastage;
namespace fs = std::filesystem;
using J = nlohmann::json;

struct Host : command::ProjectMutationHost {
  size_t revision = 0;
  bool fail = false;
  command::MutationPublication CommitMutation(const MvrScene &before,
                                              const scene_grouping::ObjectSelection &selection,
                                              const std::string &label) override {
    if (fail)
      throw std::runtime_error("undo unavailable");
    SelectionState state;
    state.SetSelectedFixtures(selection.fixtures);
    ConfigManager::Get().PushUndoSnapshot(before, state, {}, label);
    ++revision;
    return {true, true};
  }
};

struct Session {
  Host host;
  scene_grouping::ObjectSelection selection;
  command::ExecutionContext ctx{ConfigManager::Get().GetScene(), selection, host};
  live::BuildSession session;
  scene_access::Flags flags;
  bool busy = false;

  explicit Session(const fs::path &root) {
    session.busy = [&] { return busy; };
    session.revision = [&] { return std::to_string(host.revision); };
    session.libraries = [root](const std::string &kind) {
      auto folder = root / (kind == "fixture" ? "fixtures" : "trusses");
      return std::vector<live::Library>{{folder, "library", {}}};
    };
  }

  J Call(std::string op, J args, std::string failure = {}) {
    bool read = op == "context" || op == "asset" || op == "assets" || op == "membership" ||
                op == "properties" || op.ends_with(".preview");
    if ((!read || op.ends_with(".preview")) && !args.contains("context"))
      args["context"] = session.revision();
    auto before = host.revision;
    auto r =
        live::BuildScene({"build", read ? "query" : "execute", "scene.build." + op, args.dump()},
                         ctx, session, flags);
    auto response = J::parse(r.response);
    if (!response.at("ok") && failure.empty())
      std::cerr << op << ": " << r.response << '\n';
    assert(r.mutation.sceneChanged == (host.revision == before + 1));
    assert(!r.mutation.selectionChanged);
    if (read || !failure.empty())
      assert(before == host.revision);
    if (!failure.empty()) {
      if (!response.contains("error") || response["error"]["code"] != failure)
        std::cerr << op << " expected " << failure << ": " << r.response << '\n';
      assert(response.at("error").at("code") == failure);
      return {};
    }
    return response.at("result");
  }
};

void Loopback(Session &test) {
  local_ipc::Server server;
  std::string error;
  assert(server.Start(
      0,
      [&](const std::string &wire) {
        local_ipc::Request request;
        std::string message;
        assert(local_ipc::ParseRequest(wire, request, message));
        return live::BuildScene(request, test.ctx, test.session, test.flags).response;
      },
      error));
  tests::LivePair pairing;
  assert(server.Pair(pairing.file));
  auto port = std::to_string(server.Port());
  std::ostringstream out, err;
  const std::string_view args[]{"query", "scene.build.context", "--port", port};
  assert(cli::RunLive(args, out, err) == 0);
  assert(J::parse(out.str()).at("result").at("context") == test.session.revision());
  server.Stop();
}

fs::path Download(const fs::path &root, const fs::path &file, std::string rid) {
  auto hash = FileImportUtils::ComputeFileSha256(file);
  assert(hash);
  auto folder = root / "fixtures" / ("share-" + rid + "-" + hash->substr(0, 16));
  fs::create_directories(folder);
  auto destination = folder / file.filename();
  fs::copy_file(file, destination);
  return destination;
}

J Fixtures(Session &s, const fs::path &lib, const fs::path &root, J placement) {
  std::error_code ec;
  fs::create_directories(root / "fixtures");
  fs::create_symlink(lib / "fixtures/Generic@Generic_1ch@Perastage.gdtf",
                     root / "fixtures/Escape.gdtf", ec);
  if (!ec)
    assert(s.Call("assets", {{"kind", "fixture"}, {"search", "Escape"}}).at("total") == 0);
  auto a = Download(root, lib / "fixtures/Generic@Generic_1ch@Perastage.gdtf", "101");
  J filter{{"kind", "fixture"}, {"search", "Generic"}};
  auto asset = s.Call("assets", filter).at("assets").at(0);
  Download(root, lib / "fixtures/Martin@Rush_Par_2_RGBW_Zoom@Perastage.gdtf", "102");
  auto second = s.Call("assets", {{"kind", "fixture"}, {"search", "Rush"}}).at("assets").at(0);
  auto detail = s.Call("asset", {{"kind", "fixture"}, {"asset_id", asset.at("asset_id")}});
  assert(detail.at("rid") == "101" && second.at("rid") == "102");
  placement["asset_id"] = detail.at("asset_id");
  assert(detail.dump().find(PathUtils::PathToUtf8(root)) == std::string::npos);
  placement["mode"] = "not a mode";
  s.Call("fixtures.preview", placement, "unsupported_mode");
  placement["mode"] = detail.at("modes").at(0).at("name");
  placement["fixture_ids"] = {701, 701};
  s.Call("fixtures.preview", placement, "invalid_fixture_id");
  placement["fixture_ids"] = {701, 702};
  auto preview = s.Call("fixtures.preview", placement);
  placement["preview_token"] = preview.at("preview_token");
  auto invalid = placement;
  invalid["names"][1] = "changed";
  s.Call("fixtures.create", invalid, "stale_preview");
  auto rows = s.Call("fixtures.create", placement).at("objects");
  assert(rows.size() == 2 && rows[0]["address"] == "" && rows[1]["fixture_id"] == 702);
  auto file =
      PathUtils::PathFromUtf8(s.ctx.scene.fixtures.at(rows[0]["uuid"].get<std::string>()).gdtfSpec);
  assert(file != a && fs::exists(file));
  placement.erase("fixture_ids");
  placement.erase("preview_token");
  placement["preview_token"] = s.Call("fixtures.preview", placement).at("preview_token");
  fs::remove(a);
  fs::copy_file(lib / "fixtures/Martin@Rush_Par_2_RGBW_Zoom@Perastage.gdtf", a);
  s.Call("fixtures.create", placement, "stale_asset");
  placement.erase("preview_token");
  placement["asset_id"] = second.at("asset_id");
  placement["mode"] = second.at("modes").at(0).at("name");
  placement["preview_token"] = s.Call("fixtures.preview", placement).at("preview_token");
  auto more = s.Call("fixtures.create", placement).at("objects");
  s.selection.fixtures = {more[1].at("uuid").get<std::string>(),
                          more[0].at("uuid").get<std::string>()};
  s.ctx.scene.fixtures.at(s.selection.fixtures.front()).address = "8.120";
  return rows;
}

void Stock(Session &s, J placement) {
  Truss invalid;
  invalid.lengthMm = 1000;
  invalid.manufacturer = "No geometry";
  invalid.gdtfSpec = invalid.modelFile = "missing.gdtf";
  rigging::Definitions defs;
  defs.RegisterLoaded(invalid);
  auto missing = defs.Prepare({0, 1000, false}, {{}, {}, {}, {}, 400, 400},
                              [&](const auto &) { return std::optional(invalid.modelFile); });
  assert(!missing.resolved && missing.instance.manufacturer.empty() &&
         missing.instance.gdtfSpec.empty() && missing.instance.modelFile.empty());
  auto stock = s.Call("assets", {{"kind", "truss"}, {"search", "FK40Q H-100"}}).at("assets").at(0);
  placement["asset_id"] = stock.at("asset_id");
  placement["preview_token"] = s.Call("trusses.preview", placement).at("preview_token");
  s.Call("trusses.create", placement);
  placement.erase("asset_id");
  placement.erase("preview_token");
  placement["length_mm"] = 2250;
  placement["asset_ids"] = J::array({stock.at("asset_id")});
  auto run = s.Call("run.preview", placement);
  assert(run.at("span_mm") == 2250 && run.at("segments")[0]["resolved"] == true);
  placement["preview_token"] = run.at("preview_token");
  s.Call("run.create", placement, "generic_consent_required");
  auto stale = placement;
  stale["context"] = s.session.revision();
  ++s.host.revision;
  s.Call("run.create", stale, "stale_context");
  placement.erase("preview_token");
  placement["preview_token"] = s.Call("run.preview", placement).at("preview_token");
  placement["accept_generic"] = true;
  auto result = s.Call("run.create", placement);
  assert(result.at("objects").size() == 3 && result.at("segments")[2]["residual"] == true);
}

void PatchAndMove(Session &s, const J &rows) {
  auto ids = J::array({rows[0]["uuid"], rows[1]["uuid"]});
  auto resolve = [](const Fixture &f) {
    auto archive = gdtf::ReadGdtfArchive(PathUtils::PathFromUtf8(f.gdtfSpec));
    assert(archive.Success());
    return std::make_shared<gdtf::GdtfModeChannelDocument>(
        gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml));
  };
  auto call = [&](std::string verb, std::string op, J args) {
    J request{{"schema_version", 1},
              {"request_id", "integration"},
              {"operation", verb},
              {"value", "scene." + op},
              {"arguments", args}};
    auto result =
        live::ExecuteRequest(request.dump(), s.ctx, {}, {resolve, s.host.revision, false, 1});
    auto response = J::parse(result.response);
    if (!response.at("ok") || !response.at("result").at("success"))
      std::cerr << result.response << '\n';
    assert(response.at("ok") && response.at("result").at("success"));
    return response.at("result");
  };
  call("execute", "transform.batch",
       {{"target_kinds", {"fixture"}},
        {"target_uuids", J::array({ids.at(0)})},
        {"component_kinds", {"position"}},
        {"axes", {"x"}},
        {"values", {125.0}},
        {"modes", {"absolute"}},
        {"spaces", {"world"}}});
  J args{{"scope", "selection"}, {"fixture_uuids", ids}};
  auto plan = call("query", "autopatch.preview", args);
  args["preview_token"] = plan.at("preview_token");
  call("execute", "autopatch.apply", args);
  call("query", "patch.validate", {{"fixture_uuids", ids}});
  auto &f = s.ctx.scene.fixtures.at(ids.at(0).get<std::string>());
  assert(!f.address.empty() && f.transform.o[0] == 125);
}

void Organize(Session &s, const J &rows, const std::string &layer) {
  auto ids = J::array({rows[0]["uuid"], rows[1]["uuid"]});
  J targets{{"kinds", {"fixture", "fixture"}}, {"uuids", ids}};
  auto args = targets;
  args["name"] = "Pair";
  auto group = s.Call("group.create", args).at("uuid");
  args = targets;
  args["kind"] = "layer";
  args["uuid"] = layer;
  s.Call("assign", args, "grouped_target");
  args["kind"] = "class";
  args["uuid"] = "";
  s.Call("assign", args);
  args = targets;
  args["names"] = {"Key L", "Key R"};
  args["functions"] = {"Key", "Key"};
  s.Call("rename", args);
  auto props = s.Call("properties", targets).at("objects");
  assert(props[1]["name"] == "Key R" && props[0]["group"]["uuid"] == group);
  auto member = J{{"group_uuid", group}, {"kinds", {"fixture"}}, {"uuids", J::array({ids.at(0)})}};
  auto cycle = J{{"group_uuid", group}, {"kinds", {"group"}}, {"uuids", J::array({group})}};
  s.Call("group.add", cycle, "invalid_organization");
  s.Call("group.remove", member);
  s.Call("group.add", member);
  s.Call("group.ungroup", {{"group_uuid", group}});
  args = targets;
  args["name"] = "Saved pair";
  s.Call("group.create", args);
}

void Pipes(Session &s, J placement, const std::string &layer) {
  placement["length_mm"] = 5000;
  placement["diameter_mm"] = 50;
  auto bad = placement;
  bad["poses"] = {1, 2};
  s.Call("pipes.create", bad, "invalid_placements");
  s.busy = true;
  s.Call("pipes.create", placement, "scene_busy");
  s.busy = false;
  s.flags.locked.insert({query::OrganizationKind::Layer, layer});
  s.Call("pipes.create", placement, "protected_scope");
  s.flags = {};
  bad = placement;
  bad["context"] = "previous";
  s.Call("pipes.create", bad, "stale_context");
  s.host.fail = true;
  auto before = s.ctx.scene.trusses.size();
  s.Call("pipes.create", placement, "build_failed");
  assert(before == s.ctx.scene.trusses.size());
  s.host.fail = false;
  auto pipes = s.Call("pipes.create", placement).at("objects");
  auto id = pipes[0]["uuid"].get<std::string>();
  J resize{{"uuids", {id}}, {"length_mm", 6000}, {"diameter_mm", 50}};
  s.Call("pipes.resize", resize);
  auto invalid = resize;
  invalid["uuids"] = {id, id};
  s.Call("pipes.resize", invalid, "invalid_target_uuid");
  s.flags.hidden.insert({query::OrganizationKind::Layer, layer});
  s.Call("pipes.resize", resize, "inaccessible_target");
  s.flags = {};
  auto revision = s.host.revision;
  s.Call("pipes.resize", resize);
  assert(revision == s.host.revision);
  auto &cfg = ConfigManager::Get();
  cfg.Undo();
  assert(cfg.GetScene().trusses.at(id).lengthMm == 5000);
  cfg.Redo();
  assert(cfg.GetScene().trusses.at(id).lengthMm == 6000);
  assert(cfg.GetScene().trusses.at(pipes[1]["uuid"].get<std::string>()).lengthMm == 5000);
}
} // namespace

void CheckLiveBuild(const fs::path &library) {
  auto &cfg = ConfigManager::Get();
  cfg.Reset();
  runtime_storage::TemporaryWorkspace workspace("live-test");
  const auto root = fs::canonical(workspace.Path());
  fs::create_directories(root / "trusses");
  fs::copy_file(library / "trusses/FK40Q H-100.gdtf", root / "trusses/FK40Q H-100.gdtf");
  Session s(root);
  Loopback(s);
  auto define = [&](const char *kind, const char *name) {
    return s.Call("definition.create", {{"name", name}, {"kind", kind}})
        .at("uuid")
        .get<std::string>();
  };
  auto layer = define("layer", "Rig");
  auto c = define("class", "Stage");
  auto pos = define("position", "LX1");
  J pair{{"names", {"Unit", "Unit"}},
         {"poses", {0, 0, 5000, 0, 0, 0, 1000, 0, 5000, 0, 0, 90}},
         {"layer_uuid", layer},
         {"class_uuid", c},
         {"position_uuid", pos}};
  s.Call("definition.create", {{"kind", "layer"}, {"name", "Rig"}}, "duplicate_layer");
  s.Call("definition.rename", {{"kind", "position"}, {"uuid", pos}, {"name", "LX 1"}});
  auto bad = pair;
  bad["fixture_ids"] = J::array({1, 2147483648LL});
  bad["asset_id"] = "missing";
  bad["mode"] = "1ch";
  s.Call("fixtures.preview", bad, "invalid_argument");
  bad.erase("fixture_ids");
  s.Call("fixtures.preview", bad, "missing_asset");
  Pipes(s, pair, layer);
  auto members = s.Call("membership", {{"kind", "position"}}).at("definitions");
  assert(std::ranges::any_of(members,
                             [&](auto &m) { return m["uuid"] == pos && m["member_count"] == 2; }));
  auto originalLayer = cfg.GetCurrentLayer();
  auto fixtures = Fixtures(s, library, root, pair);
  const auto selected = s.selection.fixtures;
  PatchAndMove(s, fixtures);
  Organize(s, fixtures, define("layer", "Other"));
  J one{{"names", {"Run"}}, {"poses", {100, 200, 300, 0, 0, 10}}, {"layer_uuid", layer}};
  Stock(s, one);
  auto mixed = J{{"length_mm", 300}, {"diameter_mm", 50}, {"uuids", J::array()}};
  std::string source, stock;
  for (auto &[id, t] : s.ctx.scene.trusses)
    if (t.nativePipe)
      source = id;
    else
      stock = id;
  mixed["uuids"] = {source, stock};
  s.Call("pipes.resize", mixed, "not_native_pipe");
  assert(s.ctx.scene.trusses.at(source).lengthMm != 300);
  one["width_mm"] = 4000;
  one["height_mm"] = 2000;
  auto screen = s.Call("screens.create", one).at("objects").at(0);
  assert(screen["type"] == "video_screen");
  auto &device = s.ctx.scene.sceneObjects.at(screen["uuid"].get<std::string>());
  auto sizes = perastage::screen::Measure(device);
  assert(sizes);
  (*sizes)[0] = 4.5;
  auto resized = perastage::screen::Resize(device, *sizes);
  assert(resized);
  device.geometries.front().localTransform = *resized;
  device.video->function = "Presentation";
  auto id = fixtures[0]["uuid"].get<std::string>();
  const auto external = root / std::filesystem::path(u8"escena ü 1.OBJ");
  std::ofstream(external) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
  auto model = PathUtils::PathToUtf8(external);
  auto lease = gui::file_drop::StageModel(model);
  assert(lease && std::filesystem::is_regular_file(PathUtils::PathFromUtf8(model)));
  auto other = PathUtils::PathToUtf8(external);
  auto provisional = gui::file_drop::StageModel(other);
  assert(provisional && model != other);
  provisional.reset();
  assert(!std::filesystem::exists(PathUtils::PathFromUtf8(other)));
  std::filesystem::remove(external);
  for (const auto *name : {"bad.glb", "bad.3ds", "bad.obj", "bad.gltf"}) {
    auto bad = root / name;
    std::ofstream(bad) << "not a model";
    auto input = PathUtils::PathToUtf8(bad);
    assert(!gui::file_drop::StageModel(input) && input == PathUtils::PathToUtf8(bad));
  }
  cfg.PushUndoState("add scene object");
  SceneObject loose;
  loose.uuid = "3b3688ab-61af-4f20-9eaa-dd902bafa361";
  loose.modelFile = model;
  loose.layer = device.layer;
  loose.layerUuid = device.layerUuid;
  s.ctx.scene.runtimeResourceLeases.push_back(std::move(lease));
  s.ctx.scene.sceneObjects.emplace(loose.uuid, loose);
  cfg.Undo();
  assert(!cfg.GetScene().sceneObjects.contains(loose.uuid));
  cfg.Redo();
  assert(cfg.GetScene().sceneObjects.contains(loose.uuid));
  assert(std::filesystem::is_regular_file(PathUtils::PathFromUtf8(model)));
  auto path = root / "scene.pstg";
  assert(cfg.GetCurrentLayer() == originalLayer && s.selection.fixtures == selected);
  assert(s.ctx.scene.fixtures.at(selected.front()).address == "8.120");
  assert(cfg.SaveProject(path.string()));
  cfg.Reset();
  assert(cfg.LoadProject(path.string()));
  const auto &scene = cfg.GetScene();
  auto &fixture = scene.fixtures.at(id);
  assert(fixture.fixtureId == 701 && fixture.layerUuid == layer && fixture.position == pos);
  assert(!fixture.address.empty() && fixture.transform.o[0] == 125);
  assert(!fixture.parentGroupUuid.empty() && scene.groupObjects.contains(fixture.parentGroupUuid));
  assert(scene.sceneObjects.at(screen["uuid"].get<std::string>()).kind ==
         SceneObjectKind::VideoScreen);
  assert(std::filesystem::is_regular_file(PathUtils::ResolveSceneResourcePath(
      scene.sceneObjects.at(loose.uuid).GetPrimaryModel(), PathUtils::PathFromUtf8(scene.basePath))));
  const auto &reopened = scene.sceneObjects.at(screen["uuid"].get<std::string>());
  auto dimensions = perastage::screen::Measure(reopened);
  assert(reopened.video && reopened.video->function == "Presentation");
  assert(dimensions && std::abs((*dimensions)[0] - 4.5) < 0.001);
  assert(scene.classes.contains(c) && scene.trusses.size() == 6);
  assert(scene.fixtures.at(selected.front()).address == "8.120");
  assert(scene.trusses.at(source).nativePipe);
  assert(scene.fixtures.size() == 4);
}
