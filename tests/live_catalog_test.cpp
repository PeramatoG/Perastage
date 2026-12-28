#include "live/live_catalog_adapter.h"
#include "gdtf/live_catalog.h"
#include "gdtf_import_matching.h"
#include "json.hpp"

#include <cassert>
#include <thread>

using namespace perastage;
using namespace perastage::catalog;
using Json = nlohmann::json;

namespace {
Snapshot Cached() {
  Snapshot loaded;
  loaded.state = "stale";
  loaded.source = "cache";
  loaded.age = 9000;
  auto &parsed = loaded.data.emplace().parsed;
  parsed.schemaRecognized = true;
  parsed.payloadFingerprint = "sample";
  parsed.entries = {
      {"11","Martin Professional","MAC Aura XB",{{"Standard",16}},20,5},
      {"12","Martin Professional","MAC Aura XB",{{"Extended",25,true}},10,4},
      {"13","Smoke Factory","Tour Hazer II Aqua",{{"Standard",16}},2,5},
      {"14","Smoke Factory","Tour Hazer II Pro",{{"Standard",16}},1,1},
      {"","Unknown","Diagnostic only",{},0,0}};
  parsed.entries.back().downloadable = false;
  parsed.entries.front().uuid = "share-uuid";
  parsed.entries.front().ratingText = "N/A";
  parsed.usableEntryCount = 4;
  return loaded;
}

Input Offline(const Request &request) {
  Input input;
  input.load = [](bool refresh, const Cancel &) { assert(!refresh); return Cached(); };
  input.evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
      "", request.model, request.mode, request.manufacturer, request.footprint);
  return input;
}

struct Client {
  live::CatalogEndpoint endpoint;
  std::shared_ptr<Catalog> service = std::make_shared<Catalog>();
  std::function<Input(const Request &)> prepare = Offline;
  Json Send(const std::string &operation, Json args, bool execute = false) {
    return Json::parse(endpoint.Handle({"test", execute ? "execute" : "query", operation, args.dump()},
        [&](const Request &r) { return MakeJob(service, r, prepare(r)); }));
  }
  Json Finish(Json reply) {
    assert(reply.at("ok"));
    auto job = reply.at("result");
    while (job.at("state") == "running" || job.at("state") == "cancelling") {
      std::this_thread::yield();
      job = Send(kJob, {{"job_id", job.at("job_id")}}).at("result");
    }
    return job;
  }
};

void Discovery() {
  Client client;
  auto status = client.Finish(client.Send(kStatus, Json::object()));
  assert(status["catalog_state"] == "stale" && status["missing_rid"] == 1);
  auto page = client.Finish(client.Send(kSearch, {{"general","mac"}, {"manufacturer","martin"},
                                                 {"model","Aura"}, {"limit",1}}));
  assert(page["total"] == 2 && page["next_offset"] == 1);
  auto first = page["entries"][0];
  assert(first["rid"] == "11" && first["share_uuid"] == "share-uuid");
  assert(first["modes"][0]["footprint"] == 16 && !first.contains("rating"));
  auto second = client.Finish(client.Send(kSearch, {{"model","Aura"}, {"offset",1}}));
  assert(second["next_offset"].is_null() && second["entries"][0]["rid"] == "12");
  assert(client.Finish(client.Send(kRevision, {{"rid","12"}}))["entries"][0]["modes"][0]["unsupported_breaks"]);
  assert(client.Finish(client.Send(kRevision, {{"rid","99"}}))["error"] == "revision_not_found");
  client.prepare = [](const Request &) {
    Input input;
    input.load = [](bool, const Cancel &) { Snapshot s; s.state = "no_cache"; return s; };
    return input;
  };
  assert(client.Finish(client.Send(kStatus, Json::object()))["catalog_state"] == "no_cache");
  assert(client.Finish(client.Send(kSearch, Json::object()))["error"] == "no_cache");
}

void Ranking() {
  Client client;
  auto rank = [&](const std::string &model, const std::string &maker) {
    return client.Finish(client.Send(kRank, {{"model",model},{"manufacturer",maker},
                                           {"mode","Standard"},{"footprint",16}})).at("ranking");
  };
  auto safe = rank("MAC Aura XB", "Martin Professional");
  assert(safe["confidence"] == "safe" && safe["recommended_rid"] == "11");
  assert(!safe["candidates"][0]["reasons"].empty());
  auto ambiguous = rank("Tour Hazer 2", "Smoke Factory");
  assert(ambiguous["confidence"] == "ambiguous" && ambiguous["recommended_rid"].is_null());
  assert(rank("Entirely unrelated", "Missing")["confidence"] == "no_match");
  client.prepare = [](const Request &request) {
    auto input = Offline(request);
    input.evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
        "", "MAC Aura XB", "Standard", "Martin Professional", 16);
    input.evidence.policy.review = matcher::Review::Always;
    input.dictionaryMode = "Standard";
    return input;
  };
  auto active = client.Finish(client.Send(kRank, {{"fixture_uuid","fixture-a"}}));
  assert(active["dictionary"]["matched"] && active["ranking"]["recommended_rid"].is_null());
}

void Failures() {
  Client client;
  assert(!client.Send(kJob, {{"job_id","9"}}).at("ok"));
  auto diagnostic = client.Finish(client.Send(kSearch, {{"model","Diagnostic"}}));
  assert(diagnostic["entries"].size() == 1 && !diagnostic["entries"][0]["downloadable"]);
  client.prepare = [](const Request &r) {
    auto input = Offline(r);
    input.download = [](const auto &, Asset &, const Cancel &) { return std::string{}; };
    return input;
  };
  auto failed = client.Finish(client.Send(kDownload, {{"rid","11"}}, true));
  assert(failed["error"] == "invalid_package" && !failed.contains("asset"));
  client.prepare = [](const Request &) {
    Input input;
    input.load = [](bool refresh, const Cancel &) {
      Snapshot s;
      if (refresh) s.error = "timeout";
      else {
        s = Cached();
        s.data->parsed.payloadFingerprint = "duplicate";
        s.data->parsed.entries[1].rid = "11";
      }
      return s;
    };
    return input;
  };
  assert(client.Finish(client.Send(kRevision, {{"rid","11"}}))["error"] == "duplicate_revision");
  auto refresh = client.Finish(client.Send(kRefresh, Json::object(), true));
  assert(refresh["state"] == "failed" && refresh["error"] == "timeout");
}

void Jobs(bool revoke = false) {
  Client client;
  client.prepare = [](const Request &) -> Input { assert(false); return {}; };
  for (const auto &bad : std::vector<Json>{{{"limit",21}}, {{"offset",-1}}, {{"model",5}},
                                          {{"url","invalid"}}, {{"limit",1.5}}})
    assert(!client.Send(kSearch, bad).at("ok"));
  assert(!client.Send(kRank, {{"fixture_uuid","a"},{"mode","x"}}).at("ok"));
  assert(!client.Send(kDownload, {{"rid","../1"}}, true).at("ok"));
  assert(!client.Send(kRefresh, Json::object()).at("ok"));
  assert(!client.Send(kDownload, {{"rid","11"},{"path","file"}},true).at("ok"));
  client.prepare = [](const Request &) { Input input; input.error = "login_required"; return input; };
  assert(client.Finish(client.Send(kRefresh, Json::object(), true))["action"].is_string());
  client.prepare = [](const Request &r) {
    auto input = Offline(r);
    input.download = [](const std::string &rid, Asset &asset, const Cancel &) {
      assert(rid == "11");
      asset.id = "hash";
      asset.filename = "Maker@Model.gdtf";
      asset.profile.usable = true;
      asset.profile.fixtureTypeId = "package-id";
      asset.profile.modes.push_back({"Real",20});
      return std::string{};
    };
    return input;
  };
  auto asset = client.Finish(client.Send(kDownload, {{"rid","11"}}, true))["asset"];
  assert(asset["fixture_type_id"] == "package-id" && asset["actual_modes"][0]["footprint"] == 20);
  std::promise<void> started;
  client.prepare = [&](const Request &) {
    Input input;
    input.load = [&](bool refresh, const Cancel &stop) {
      assert(refresh);
      started.set_value();
      while (!stop()) std::this_thread::yield();
      Snapshot s;
      s.error = "cancelled";
      return s;
    };
    return input;
  };
  const auto pending = client.Send(kRefresh, Json::object(), true);
  started.get_future().wait();
  assert(!client.Send(kStatus, Json::object()).at("ok"));
  if (revoke) {
    client.endpoint.Invalidate();
    const auto id = pending.at("result").at("job_id");
    assert(!client.Send(kJob, {{"job_id",id}}).at("ok"));
    while (client.endpoint.Running()) std::this_thread::yield();
    assert(!client.Send(kCancel, {{"job_id",id}}, true).at("ok"));
    return;
  }
  client.Send(kCancel, {{"job_id",pending.at("result").at("job_id")}}, true);
  assert(client.Finish(pending)["state"] == "cancelled");
}
} // namespace

int main() {
  Discovery();
  Ranking();
  Failures();
  Jobs();
  Jobs(true);
  Client reconnect;
  reconnect.prepare = [&](const Request &request) {
    reconnect.endpoint.Invalidate();
    return Offline(request);
  };
  assert(reconnect.Send(kStatus, Json::object()).at("error").at("code") == "stale_session");
  assert(!reconnect.endpoint.Running());
}
