#include "live/live_request_executor.h"
#include "live/live_profile_replacement.h"
#include "command/profile_replacement.h"
#include "json.hpp"
#include "support/gdtf_channel_footprint_cases.h"

#include <cassert>
#include <stdexcept>

namespace {
using Json = nlohmann::json;
namespace command = perastage::command;

struct Host : command::ProjectMutationHost {
  int preparations = 0, publications = 0;
  bool locked = false, fail = false;
  MvrScene undo;

  std::optional<command::Diagnostic> CheckTransform(
      std::span<const scene_grouping::SceneTransformTarget>) const override {
    if (locked) return command::Diagnostic{};
    return {};
  }
  void PrepareSceneMutation() override { ++preparations; }
  command::MutationPublication CommitMutation(const MvrScene &before,
      const scene_grouping::ObjectSelection &selection, const std::string &label) override {
    assert(!label.empty() && selection.fixtures == std::vector<std::string>{"c"});
    if (fail) throw std::runtime_error("history failure");
    undo = before;
    ++publications;
    return {true, true};
  }
};

auto Document() {
  auto doc = std::make_shared<gdtf::GdtfModeChannelDocument>();
  for (const auto &[name, channels] : std::map<std::string, std::string>{
      {"Short", "<DMXChannel Geometry='Body' Offset='1'/>"},
      {"Sparse", "<DMXChannel Geometry='Body' Offset='1,3'/>"},
      {"Split", "<DMXChannel Geometry='Body' Offset='1'/>"
                "<DMXChannel Geometry='Body' DMXBreak='2' Offset='2'/>"}}) {
    auto parsed = gdtf::ReadGdtfModeChannelDocument(
        tests::gdtf::Description("<Geometry Name='Body'/>", channels));
    parsed.modes.at(0).name = name;
    doc->modes.push_back(parsed.modes.at(0));
  }
  return doc;
}

struct Session {
  Host host;
  MvrScene scene;
  scene_grouping::ObjectSelection selection;
  command::ExecutionContext context{scene, selection, host};
  std::size_t revision = 0;
  bool provisional = false;
  std::size_t epoch = 0;
  Session() {
    selection.fixtures = {"c"};
    for (const auto &id : {"a", "b", "c"}) {
      auto &f = scene.fixtures[id];
      f.uuid = id;
      f.gdtfMode = "Sparse";
      f.gdtfSpec = "test.gdtf";
    }
  }
  Json Call(std::string operation, std::string id, Json args) {
    static const auto document = Document();
    Json request{{"schema_version", 1}, {"request_id", "dmx-test"},
                 {"operation", operation}, {"value", id}, {"arguments", args}};
    const auto previous = host.publications;
    const auto result = perastage::live::ExecuteRequest(request.dump(), context, {},
        {[](const Fixture &f) { return f.gdtfSpec.empty() ? nullptr : document; }, revision, provisional, epoch});
    assert(result.fixtureDataChanged == result.mutation.sceneChanged);
    assert(result.mutation.sceneChanged == (host.publications == previous + 1));
    assert(result.mutation.undoEntryRecorded == result.mutation.sceneChanged);
    assert(result.mutation.projectDirty == result.mutation.sceneChanged);
    assert(!result.mutation.selectionChanged && selection.fixtures == std::vector<std::string>{"c"});
    return Json::parse(result.response);
  }
  Json Query(std::string id, Json args = Json::object()) {
    const auto response = Call("query", id, args);
    assert(response.at("ok") && response.at("result").at("query_id") == id);
    return response.at("result");
  }
  Json Edit(std::string id, Json args, bool success = true) {
    const auto response = Call("execute", id, args);
    assert(response.at("ok") && response.at("result").at("success") == success);
    assert(response.at("result").at("records").at(0).at("request").at("command_id") == id);
    return response.at("result");
  }
};

void Replace() {
  Session s;
  command::profiles::Package asset;
  asset.rid = "100";
  asset.digest = "test-digest";
  asset.path = "new.gdtf";
  asset.filename = "Maker@Model.gdtf";
  asset.lease = std::make_shared<runtime_storage::SceneResourceLease>();
  asset.description.fixtureTypeName = "New model";
  asset.description.dmxModeNames = {"Short", "Sparse", "Split"};
  asset.modes = Document();
  bool available = true;
  asset.verify = [&] { return available; };
  const auto call = [&](Json args, bool apply = false) {
    auto result = perastage::live::ReplaceProfiles(
        {"test", apply ? "execute" : "query",
         apply ? "scene.gdtf.replace.apply" : "scene.gdtf.replace.preview", args.dump()},
        s.context, {[&](const Fixture &) { return asset.modes; }, s.revision, s.provisional, s.epoch}, &asset);
    assert(result.fixtureDataChanged == result.mutation.undoEntryRecorded);
    assert(s.selection.fixtures == std::vector<std::string>{"c"});
    return Json::parse(result.response);
  };
  Json args{{"fixture_uuids", {"a","b"}}, {"rid","100"}, {"mode","Short"}};
  s.scene.fixtures.at("a").address = "1.1";
  s.scene.fixtures.at("b").address = "1.1";
  auto bad = args;
  bad["fixture_uuids"] = {"a","missing"};
  assert(!call(bad).at("ok"));
  bad["fixture_uuids"] = {"a","a"};
  assert(!call(bad).at("ok"));
  bad = args;
  bad["mode"] = "short";
  assert(!call(bad).at("ok"));
  bad = args;
  bad["rid"] = "101";
  assert(!call(bad).at("ok"));
  s.provisional = true;
  assert(!call(args).at("ok"));
  s.provisional = false;
  auto preview = call(args).at("result");
  assert(preview.at("findings").size() == 2 && preview.at("change_count") == 2);
  assert(s.scene.runtimeResourceLeases.empty());
  args["preview_token"] = preview.at("preview_token");
  s.host.locked = true;
  assert(!call(args,true).at("ok"));
  s.host.locked = false;
  ++s.epoch;
  assert(!call(args,true).at("ok"));
  --s.epoch;
  s.scene.fixtures.at("b").address = "1.2";
  assert(!call(args,true).at("ok"));
  s.scene.fixtures.at("b").address = "1.1";
  available = false;
  assert(!call(args,true).at("ok"));
  available = true;
  assert(s.host.preparations == 0);
  s.host.fail = true;
  assert(!call(args,true).at("ok"));
  assert(s.scene.runtimeResourceLeases.empty() && s.scene.fixtures.at("a").gdtfMode == "Sparse");
  s.host.fail = false;
  assert(call(args,true).at("ok"));
  assert(s.host.publications == 1 && s.scene.runtimeResourceLeases.front() == asset.lease);
  assert(s.scene.fixtures.at("b").package.filename == asset.filename);
  assert(s.scene.fixtures.at("a").address == "1.1");
  assert(s.scene.fixtures.at("c").gdtfMode == "Sparse");
  std::swap(s.host.undo, s.scene);
  assert(s.scene.fixtures.at("a").gdtfMode == "Sparse" && s.scene.runtimeResourceLeases.empty());
  std::swap(s.host.undo, s.scene);
  assert(s.scene.fixtures.at("a").gdtfMode == "Short");
  args.erase("preview_token");
  auto same = call(args).at("result");
  assert(same.at("change_count") == 0);
  args["preview_token"] = same.at("preview_token");
  assert(call(args,true).at("ok") && s.host.publications == 1);

  auto &f = s.scene.fixtures.at("a");
  f.dmxAddresses.emplace();
  f.dmxAddresses->entries = {{std::nullopt,"1"},{"1","2.20"}};
  FixtureNetworkAssignment network;
  network.geometry = "Wire";
  network.ipv4 = "192.168.1.1";
  f.dmxAddresses->networks.push_back(network);
  auto original = *f.dmxAddresses;
  args = {{"fixture_uuids", {"a"}}, {"rid","100"}, {"mode","Split"}};
  assert(!call(args).at("ok"));
  asset.wires.emplace()["Wire"] = 1;
  args["mode"] = "Short";
  assert(!call(args).at("ok"));
  args["mode"] = "Split";
  auto split = call(args).at("result");
  args["preview_token"] = split.at("preview_token");
  assert(call(args,true).at("ok"));
  assert(f.dmxAddresses->entries == original.entries && f.dmxAddresses->networks == original.networks);
  assert(s.scene.runtimeResourceLeases.size() == 1);
}

void Manual() {
  Session s;
  const Json batch{{"fixture_uuids", {"b","a"}}, {"addresses", {"1.3","1.1"}}};
  auto edited = s.Edit("scene.patch.update", batch);
  assert(edited["findings"].size() == 2 && edited["findings"][0]["code"] == "overlap");
  assert(s.host.publications == 1 && s.host.undo.fixtures.at("a").address.empty());
  std::swap(s.host.undo, s.scene);
  assert(s.scene.fixtures.at("b").address.empty());
  std::swap(s.host.undo, s.scene);
  assert(s.scene.fixtures.at("b").address == "1.3");
  s.Edit("scene.patch.update", batch);
  assert(s.host.publications == 1);
  const Json filter{{"fixture_uuids", {"a"}}, {"universe", 1}};
  auto status = s.Query("scene.patch.status", filter);
  assert(status["fixtures"].size() == 1 && status["fixtures"][0]["occupancy"].size() == 2);
  auto conflict = s.Query("scene.patch.validate", filter)["findings"][0];
  assert(conflict["code"] == "overlap" && conflict["other_uuid"] == "b");
  assert(conflict["address"] == "1.3");
  assert(s.Query("scene.patch.status", {{"universe", 2}})["fixtures"].empty());
  for (const auto &bad : {"1.512", "0.1", "1.513", "x"})
    s.Edit("scene.patch.update", {{"fixture_uuids", {"a","b"}}, {"addresses", {"2.1",bad}}}, false);
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a","a"}}, {"addresses", {"",""}}}, false);
  s.host.locked = true;
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {""}}}, false);
  s.host.locked = false;
  s.host.fail = true;
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {""}}}, false);
  s.host.fail = false;
  assert(s.host.publications == 1 && s.scene.fixtures.at("a").address == "1.1");
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {""}}});
  assert(s.scene.fixtures.at("a").address.empty());
  assert(!s.Call("execute", "scene.patch.update", {{"fixture_uuids", {"a"}}}).at("ok"));
  assert(!s.Call("query", "scene.patch.status", {{"universe", 0}}).at("ok"));
  assert(!s.Call("query", "scene.patch.validate", {{"path","ignored"}}).at("ok"));
}

void Modes() {
  Session s;
  auto &f = s.scene.fixtures.at("a");
  f.address = "1.1";
  auto result = s.Query("scene.fixture.modes", {{"fixture_uuids", {"a"}}});
  assert(result["fixtures"][0]["modes"][1]["footprints_by_gdtf_break"]["1"] == 3);
  s.Edit("scene.fixture.mode", {{"fixture_uuids", {"a","b"}}, {"modes", {"Short","Missing"}}}, false);
  assert(f.gdtfMode == "Sparse");
  s.Edit("scene.fixture.mode", {{"fixture_uuids", {"a","b"}}, {"modes", {"Short","Short"}}});
  assert(f.gdtfMode == "Short" && f.address == "1.1" && s.host.publications == 1);
  f.gdtfMode = "Split";
  f.dmxAddresses.emplace();
  f.dmxAddresses->entries = {{std::nullopt,"1"},{"1","2.20"}};
  FixtureNetworkAssignment network;
  network.geometry = "Wire";
  network.ipv4 = "192.168.1.1";
  f.dmxAddresses->networks.push_back(network);
  const auto original = *f.dmxAddresses;
  s.Edit("scene.fixture.mode", {{"fixture_uuids", {"a"}}, {"modes", {"Short"}}}, false);
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {"1.5"}}});
  assert(f.dmxAddresses->entries.at(1) == original.entries.at(1));
  assert(f.dmxAddresses->networks == original.networks);
  assert(!s.Call("query", "scene.autopatch.preview", {{"scope","global"}}).at("ok"));
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {""}}});
  assert(f.dmxAddresses->entries.size() == 1 && f.dmxAddresses->entries.front() == original.entries.back());
  assert(f.dmxAddresses->networks == original.networks);
  s.Edit("scene.patch.update", {{"fixture_uuids", {"a"}}, {"addresses", {"2.21"}}});
  assert(f.address == "2.21" && f.dmxAddresses->entries.front() == original.entries.back());
  const auto findings = s.Query("scene.patch.validate", {{"fixture_uuids", {"a"}}}).at("findings");
  assert(findings.dump().find("overlap") != std::string::npos);
  f.gdtfSpec.clear();
  auto warnings = s.Query("scene.patch.validate", {{"fixture_uuids", {"a"}}}).at("findings").dump();
  assert(warnings.find("unresolved_definition") != std::string::npos);
  assert(warnings.find("unknown_footprint") != std::string::npos);
}

void AutoPatch() {
  Session s;
  s.scene.fixtures.at("c").address = "2.10";
  Json args{{"scope","selection"},{"fixture_uuids", {"b","a"}}};
  auto preview = s.Query("scene.autopatch.preview", args);
  assert(s.host.preparations == 0 && s.scene.fixtures.at("a").address.empty());
  args["preview_token"] = preview.at("preview_token");
  s.provisional = true;
  assert(!s.Call("execute", "scene.autopatch.apply", args).at("ok"));
  s.provisional = false;
  s.scene.fixtures.at("c").address = "2.11";
  s.Edit("scene.autopatch.apply", args, false);
  s.scene.fixtures.at("c").address = "2.10";
  ++s.epoch;
  s.Edit("scene.autopatch.apply", args, false);
  --s.epoch;
  ++s.revision;
  s.Edit("scene.autopatch.apply", args, false);
  assert(s.host.preparations == 0);
  args.erase("preview_token");
  args["preview_token"] = s.Query("scene.autopatch.preview", args).at("preview_token");
  s.Edit("scene.autopatch.apply", args);
  assert(s.scene.fixtures.at("b").address == "2.13" && s.scene.fixtures.at("a").address == "2.16");
  assert(s.scene.fixtures.at("c").address == "2.10" && s.host.publications == 1);
  args = {{"scope","global"},{"start_universe",4},{"start_channel",511}};
  preview = s.Query("scene.autopatch.preview", args);
  args["fixture_uuids"] = {"a","b","c"};
  args["preview_token"] = preview.at("preview_token");
  const auto applied = s.Edit("scene.autopatch.apply", args);
  assert(applied.at("fixtures") == preview.at("fixtures"));
  assert(s.host.publications == 2 && s.scene.fixtures.at("a").address.starts_with("5."));
  s.scene.fixtures.at("a").gdtfSpec.clear();
  assert(!s.Call("query", "scene.autopatch.preview", {{"scope","global"}}).at("ok"));
}
} // namespace

int main() {
  Replace();
  Manual();
  Modes();
  AutoPatch();
}
