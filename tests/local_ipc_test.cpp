#include "support/live_authorization.h"
#include "local_access.h"
#include "live/authorization.h"
#include "local_ipc/dispatch_gate.h"
#include "json.hpp"
#include "live/live_request_executor.h"
#include "live_command.h"
#include "local_ipc/local_ipc_transport.h"
#include "matrixutils.h"
#include "mvrscene.h"

#include <array>
#include <cassert>
#include <cmath>
#include <chrono>
#include <future>
#include <sstream>
#include <stdexcept>

namespace {

class RecordingHost final : public perastage::command::ProjectMutationHost {
public:
  // Records publication through the real semantic mutation transaction.
  perastage::command::MutationPublication
  CommitMutation(const MvrScene &, const scene_grouping::ObjectSelection &,
                 const std::string &) override {
    ++publications;
    return {true, true};
  }

  int publications = 0;
};

// Builds a real live request using the public schema.
std::string Request(const std::string &id, const std::string &operation,
                    const std::string &value) {
  return nlohmann::ordered_json{{"schema_version", 1},
                                {"request_id", id},
                                {"operation", operation},
                                {"value", value}}
      .dump();
}

} // namespace

// Verifies real semantic execution and CLI round trips share one live scene.
static void CheckAuthorization() {
  using namespace perastage;
  const local_access::Grants edit{true, false}, catalog{false, true}, both{true, true};
  assert(live::Allowed({{}, "query", "scene.autopatch.preview"}, {}));
  assert(!live::Allowed({{}, "query", "scene.autopatch.apply"}, both));
  assert(!live::Allowed({{}, "execute", "scene.autopatch.apply"}, {}));
  assert(live::Allowed({{}, "execute", "scene.autopatch.apply"}, edit));
  assert(!live::Allowed({{}, "execute", "scene.gdtf.download"}, edit));
  assert(live::Allowed({{}, "execute", "scene.gdtf.cancel"}, catalog));
  assert(!live::Allowed({{}, "query", "scene.gdtf.job"}, edit));
  assert(live::Allowed({{}, "query", "scene.gdtf.replace.preview"}, catalog));
  assert(!live::Allowed({{}, "execute", "scene.gdtf.replace.apply"}, catalog));
  assert(live::Allowed({{}, "execute", "scene.gdtf.replace.apply"}, both));
  assert(!live::Allowed({{}, "execute", "scene.build.fixtures.create"}, edit));
  assert(!live::Allowed({{}, "execute", "unknown"}, both));
  for (const char *text : {"clear", "pos x 0", "rot y -0.5", "pos z .25 --local",
                           "rot x -2. --group", "pos x ++1.25 --local --group",
                           "rot z ++-3.5e-2", "pos y 1E+3", "rot y -0e-500"}) {
    const local_ipc::Request command{{}, "command", text, {}};
    assert(live::Allowed(command, edit));
    assert(!live::Allowed(command, {}));
    assert(!live::Allowed(command, catalog));
  }
  for (const char *text : {"clear;clear", "rot z 2\nclear", "open", "f 1", "pos x 1 junk",
                           "pos x nan", "rot y -inf", "pos x 1e", "rot x 1E+", "pos x 2e-",
                           "pos y 1.2.3", "rot z 1e3x", "pos x ++", "pos y +1", "rot x --2",
                           "pos x +++2", "pos x ++-", "rot z 1e9999", "pos x -1e-9999",
                           "pos w 1", "pos x 1 --world", "rot x 2 --group --local",
                           "pos x 1 --local --local", "pos x 1 --local --group extra"})
    assert(!live::Allowed({{}, "command", text}, both));
  assert(!live::Allowed({{}, "command", "pos x 1", "{}"}, both));
  const std::string limit = "pos x 1" + std::string(121, ' ');
  assert(live::Allowed({{}, "command", limit}, edit));
  assert(!live::Allowed({{}, "command", limit + " "}, edit));

  tests::LivePair pair;
  local_ipc::Server server;
  local_access::Session session;
  std::string response, error;
  std::atomic<uint64_t> queued{};
  session.Bind([&](bool on) {
    if (!on) { server.Stop(); return true; }
    return server.Start(0, [&](const auto &) {
      queued = server.RequestGeneration();
      return std::string("ok");
    }, error);
  }, [&](const auto &file, auto) {
    if (file.empty()) { server.Revoke(); return true; }
    return server.Pair(file);
  });
  const auto call = [&] { return local_ipc::Exchange(server.Port(), "test", response, error); };
  assert(!session.Authorize(pair.file, both));
  assert(session.Set(true) && !call() && error == "unauthorized");
  assert(session.Authorize(pair.file, both) && call());
  auto old = local_ipc::ReadKey(pair.file);
  const auto generation = queued.load();
  assert(server.Current(generation));
  assert(session.Authorize(pair.file, {}) && !server.Current(generation));
  assert(old != local_ipc::ReadKey(pair.file));
  namespace fs = std::filesystem;
  fs::remove(pair.file);
  assert(local_ipc::StoreKey(pair.file, old));
  assert(!call() && error == "unauthorized" && queued == generation);
#ifndef _WIN32
  fs::permissions(pair.file, fs::perms::others_read, fs::perm_options::add);
  assert(local_ipc::ReadKey(pair.file).empty() && !server.Pair(pair.file));
  fs::remove(pair.file);
  fs::create_symlink("missing", pair.file);
  assert(!server.Pair(pair.file));
#endif
  fs::remove(pair.file);
  session.Revoke();
  assert(!call() && session.File().empty());
  assert(session.Authorize(pair.file, {}) && call());
  assert(session.Set(false) && !fs::exists(pair.file));
  assert(session.Set(true) && !call());
  assert(session.Set(false));

  std::promise<void> dispatched, release;
  assert(server.Start(0, [&](const auto &) {
    dispatched.set_value();
    release.get_future().wait();
    return std::string("old project data");
  }, error));
  assert(server.Pair(pair.file));
  auto pending = std::async(std::launch::async, call);
  if (dispatched.get_future().wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
    release.set_value();
    throw std::runtime_error("Live dispatch timed out");
  }
  server.Revoke();
  release.set_value();
  assert(pending.get() && response.find("old project data") == response.npos);
  assert(nlohmann::json::parse(response)["error"]["code"] == "stale_session");
  server.Stop();
}

int main() {
  CheckAuthorization();
  std::string rejectedRequestResponse;
  std::string rejectedRequestError;
  assert(!perastage::local_ipc::Exchange(
      0, std::string(perastage::local_ipc::kMaximumMessageBytes + 1, 'x'),
      rejectedRequestResponse, rejectedRequestError));
  assert(rejectedRequestResponse.empty() &&
         rejectedRequestError == "request_too_large");

  MvrScene scene;
  Fixture fixture;
  fixture.uuid = "fixture-a";
  fixture.fixtureId = 1;
  fixture.transform = MatrixUtils::Identity();
  scene.fixtures.emplace(fixture.uuid, fixture);
  scene_grouping::ObjectSelection selection;
  RecordingHost host;
  perastage::command::ExecutionContext context{scene, selection, host};
  scene_grouping::InteractiveTransformPolicy policy;

  perastage::local_ipc::Server server;
  std::string transportError;
  local_access::Session session;
  assert(session.Current() == local_access::State::Disabled);
  session.Bind([&](bool enabled) {
    if (!enabled) {
      server.Stop();
      return true;
    }
    return server.Start(
      0,
      [&](const std::string &wire) {
        return perastage::live::ExecuteRequest(wire, context, policy).response;
      },
      transportError);
  });
  assert(session.Set(true));
  assert(session.Current() == local_access::State::Listening);
  const auto boundPort = server.Port();
  tests::LivePair pair;
  assert(server.Pair(pair.file));
  perastage::local_ipc::Server second;
  local_access::Session conflict;
  conflict.Bind([&](bool) {
    return second.Start(boundPort, [](const std::string &) { return "unexpected"; }, transportError);
  });
  assert(!conflict.Set(true));
  assert(conflict.Current() == local_access::State::Unavailable);

  const std::string port = std::to_string(server.Port());
  std::ostringstream commandOut;
  std::ostringstream commandErr;
  const std::array<std::string_view, 4> commandArgs = {"command", "f 1 pos x 2",
                                                       "--port", port};
  assert(perastage::cli::RunLive(commandArgs, commandOut, commandErr) == 0);
  assert(commandErr.str().empty());
  assert(host.publications == 1);
  assert(std::fabs(scene.fixtures.at(fixture.uuid).transform.o[0] - 2000.0f) <
         0.01f);
  assert(selection.fixtures == std::vector<std::string>{fixture.uuid});
  assert(selection.trusses.empty());
  assert(selection.supports.empty());
  assert(selection.sceneObjects.empty());

  std::ostringstream queryOut;
  std::ostringstream queryErr;
  const std::array<std::string_view, 4> queryArgs = {
      "query", "scene.selection.get", "--port", port};
  assert(perastage::cli::RunLive(queryArgs, queryOut, queryErr) == 0);
  const auto query = nlohmann::json::parse(queryOut.str());
  assert(query["result"]["objects"].size() == 1);
  assert(query["result"]["objects"][0]["uuid"] == fixture.uuid);

  std::ostringstream clearOut;
  std::ostringstream clearErr;
  const std::array<std::string_view, 4> clearArgs = {"command", "clear",
                                                     "--port", port};
  assert(perastage::cli::RunLive(clearArgs, clearOut, clearErr) == 0);
  assert(clearErr.str().empty());
  assert(selection.fixtures.empty());
  assert(selection.trusses.empty());
  assert(selection.supports.empty());
  assert(selection.sceneObjects.empty());

  std::ostringstream objectsOut;
  std::ostringstream objectsErr;
  const std::array<std::string_view, 4> objectsArgs = {
      "query", "scene.objects.list", "--port", port};
  assert(perastage::cli::RunLive(objectsArgs, objectsOut, objectsErr) == 0);
  assert(objectsErr.str().empty());
  const auto objects = nlohmann::json::parse(objectsOut.str());
  assert(objects["result"]["objects"].size() == 1);
  assert(objects["result"]["objects"][0]["uuid"] == fixture.uuid);

  const int publicationsBeforeBatch = host.publications;
  const auto batchSelection = selection;
  nlohmann::json batchArguments = {
      {"target_kinds", {"fixture", "fixture"}},
      {"target_uuids", {fixture.uuid, fixture.uuid}},
      {"component_kinds", {"position", "position"}}, {"axes", {"x", "y"}},
      {"values", {2500, 500}}, {"modes", {"absolute", "absolute"}},
      {"spaces", {"world", "world"}}};
  auto runBatch = [&](int expectedExit) {
    const std::string arguments = batchArguments.dump();
    const std::array<std::string_view, 6> args = {
        "execute", "scene.transform.batch", "--args", arguments, "--port", port};
    std::ostringstream out;
    std::ostringstream err;
    assert(perastage::cli::RunLive(args, out, err) == expectedExit);
    assert(err.str().empty());
    return nlohmann::json::parse(out.str());
  };
  assert(runBatch(0)["result"]["success"] == true);
  assert(host.publications == publicationsBeforeBatch + 1);
  assert(scene.fixtures.at(fixture.uuid).transform.o[0] == 2500.0f);
  assert(scene.fixtures.at(fixture.uuid).transform.o[1] == 500.0f);
  assert(runBatch(0)["result"]["records"][0]["diagnostics"][0]["code"] ==
         "scene.transform.batch.noop");
  batchArguments["target_uuids"][1] = "missing";
  batchArguments["values"][0] = 3000;
  const auto failedBatch = runBatch(4);
  assert(failedBatch["ok"] == true && failedBatch["result"]["success"] == false);
  assert(failedBatch["result"]["records"][0]["outcome"] == "validation_error");
  assert(host.publications == publicationsBeforeBatch + 1);
  assert(scene.fixtures.at(fixture.uuid).transform.o[0] == 2500.0f);
  assert(selection.fixtures == batchSelection.fixtures &&
         selection.trusses == batchSelection.trusses &&
         selection.supports == batchSelection.supports &&
         selection.sceneObjects == batchSelection.sceneObjects);

  std::ostringstream failedCommandOut;
  std::ostringstream failedCommandErr;
  const std::array<std::string_view, 4> failedCommandArgs = {
      "command", "unknown", "--port", port};
  assert(perastage::cli::RunLive(failedCommandArgs, failedCommandOut,
                                 failedCommandErr) == 4);

  // Real discovery responses exceed the old request-sized response cap.
  for (int index = 0; index < 250; ++index) {
    Fixture discovered = fixture;
    discovered.uuid = "discovered-" + std::to_string(index);
    discovered.instanceName = "Front fixture " + std::to_string(index);
    discovered.typeName = "Deterministic discovery type";
    discovered.gdtfSpec = "Vendor@Discovery.gdtf";
    discovered.address = "1.101";
    scene.fixtures.emplace(discovered.uuid, discovered);
  }
  const int publicationsBeforeDiscovery = host.publications;
  const auto selectionBeforeDiscovery = selection;
  std::ostringstream largeOut;
  std::ostringstream largeErr;
  assert(perastage::cli::RunLive(objectsArgs, largeOut, largeErr) == 0);
  assert(largeErr.str().empty());
  assert(largeOut.str().size() > perastage::local_ipc::kMaximumMessageBytes);
  const auto largeResponse = nlohmann::json::parse(largeOut.str());
  assert(largeResponse["result"]["objects"].size() == 251);
  assert(host.publications == publicationsBeforeDiscovery);
  assert(selection.fixtures == selectionBeforeDiscovery.fixtures &&
         selection.trusses == selectionBeforeDiscovery.trusses &&
         selection.supports == selectionBeforeDiscovery.supports &&
         selection.sceneObjects == selectionBeforeDiscovery.sceneObjects);

  perastage::local_ipc::DispatchGate gate;
  int mutations = 0;
  auto queued = [&] { gate.Run([&] { ++mutations; }); };
  gate.Run([&] { assert(gate.Busy()); });
  assert(!gate.Busy());
  gate.Stop();
  assert(session.Set(false));
  std::string rejected;
  assert(!perastage::local_ipc::Exchange(boundPort, Request("disabled", "query", "scene.summary"),
                                          rejected, transportError));
  assert(second.Start(boundPort, [](const std::string &) { return "restarted"; }, transportError));
  second.Stop();
  queued();
  assert(mutations == 0);

  perastage::local_ipc::Server oversizedServer;
  assert(oversizedServer.Start(
      0,
      [](const std::string &) {
        return std::string(perastage::local_ipc::kMaximumResponseBytes + 1, 'x');
      },
      transportError));
  assert(oversizedServer.Pair(pair.file));
  std::string oversizedResponse;
  assert(perastage::local_ipc::Exchange(
      oversizedServer.Port(), Request("oversized", "query", "scene.summary"),
      oversizedResponse, transportError));
  const auto oversized = nlohmann::json::parse(oversizedResponse);
  assert(oversized["ok"] == false && oversized["request_id"] == "oversized");
  assert(oversized["error"]["code"] == "response_too_large");
  assert(host.publications == publicationsBeforeDiscovery &&
         scene.fixtures.size() == 251 && selection.fixtures.empty());
  oversizedServer.Stop();

  perastage::local_ipc::Server throwingServer;
  assert(throwingServer.Start(
      0,
      [](const std::string &) -> std::string {
        throw std::runtime_error("handler failure");
      },
      transportError));
  assert(throwingServer.Pair(pair.file));
  std::string failureResponse;
  assert(perastage::local_ipc::Exchange(
      throwingServer.Port(), Request("failure", "query", "scene.summary"),
      failureResponse, transportError));
  assert(nlohmann::json::parse(failureResponse)["error"]["code"] ==
         "internal_error");
  throwingServer.Stop();
  return 0;
}
