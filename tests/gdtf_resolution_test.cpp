#include "gdtf_resolution.h"
#include "gdtf_catalog_index.h"
#include "gdtf_compound_review.h"
#include "gdtf_patch_evidence.h"
#include "gdtf_import_matching.h"
#include <algorithm>
#include <cassert>
#include <random>

namespace catalog = mvr::gdtf_catalog_matcher;
using namespace gdtf_resolution;

static catalog::GdtfDownloadRequest Request(const std::string &model,
    const std::string &manufacturer = "Custom", const std::string &mode = "Standard",
    int footprint = 16) {
  return mvr::gdtf_import_matching::BuildDownloadRequest(
      "Instance 12", model, mode, manufacturer, footprint);
}

static void RankingRegressions() {
  std::vector<catalog::GdtfCatalogEntry> entries = {
    {"old", "Martin Professional", "MAC Aura XB", {{"Standard", 16}}, 10, 1},
    {"new", "Martin Professional", "MAC Aura XB", {{"Standard", 16}}, 20, 2},
    {"wrong-mode", "Martin", "MAC Aura XB", {{"Extended", 25}}, 50, 5},
    {"variant", "Martin", "MAC Aura", {{"Standard", 16}}, 60, 5},
    {"third-party", "Other", "Martin MAC Aura XB", {{"Standard",16}}, 999, 5},
    {"unrelated", "Other", "Beam 200", {{"Standard", 16}}, 999, 5}};
  auto result = catalog::RankDownloadCandidates(Request("Martin Mac Aura XB"), entries);
  assert(result.recommendedRid == "new");
  assert(result.confidence == catalog::MatchConfidence::Safe);
  assert(result.candidates.size() == 5);
  assert(result.candidates.front().selectedMode == "Standard");
  assert(result.candidates.front().footprint == 16);
  assert(std::find(result.candidates.front().reasons.begin(),
                   result.candidates.front().reasons.end(), "manufacturer-inferred-from-prefix") !=
         result.candidates.front().reasons.end());
  std::mt19937 random(15);
  for (int i = 0; i < 12; ++i) {
    std::shuffle(entries.begin(), entries.end(), random);
    auto shuffled = catalog::RankDownloadCandidates(Request("Martin Mac Aura XB"), entries);
    assert(shuffled.recommendedRid == result.recommendedRid);
    for (size_t j = 0; j < result.candidates.size(); ++j)
      assert(shuffled.candidates[j].rid == result.candidates[j].rid);
  }
  assert(catalog::RankDownloadCandidates(Request("Martin Mac Aura XB"), entries, 2)
             .candidates.size() == 2);
  auto tiedRequest = Request("Studio Light", "Acme");
  std::vector<catalog::GdtfCatalogEntry> revisions{
      {"r2", "Acme", "Studio Light", {{"Standard", 16}}, 2, 1},
      {"r1", "Acme", "Studio Light", {{"Standard", 16}}, 2, 1}};
  const auto tied = catalog::RankDownloadCandidates(tiedRequest, revisions);
  assert(!tied.recommendedRid && !tied.downloadRid && tied.confidence == catalog::MatchConfidence::Ambiguous);
  assert(tied.candidates.front().rid == "r1" && tied.candidates.front().modelSafe);
  assert(tied.diagnostics.find("reason=tied-revisions") != std::string::npos);
  tiedRequest.policy.preselect = false;
  assert(catalog::RankDownloadCandidates(tiedRequest, revisions).recommendedRid == "r1");
  auto wrong = catalog::RankDownloadCandidates(Request("MAC Aura XB", "Martin"),
      {{"x", "Martin", "MAC Aura XB", {{"Different", 16}}, 1, 1}});
  assert(!wrong.recommendedRid && wrong.confidence == catalog::MatchConfidence::Review);
  wrong = catalog::RankDownloadCandidates(Request("MAC Aura XB", "Martin"),
      {{"x", "Martin", "MAC Aura XB", {{"Standard", 32}}, 1, 1}});
  assert(!wrong.recommendedRid);
  assert(!catalog::RankDownloadCandidates(Request("Different Model"), entries).recommendedRid);
  auto sameFootprint = catalog::RankDownloadCandidates(Request("ELP PAR"),
      {{"wrong", "Other", "Beam 200", {{"Standard", 16}}, 1, 1}});
  assert(sameFootprint.candidates.empty());
  auto numeric = catalog::RankDownloadCandidates(Request("Beam 200", "Acme"),
      {{"wrong", "Acme", "Beam 2000", {{"Standard", 16}}, 1, 1}});
  assert(!numeric.recommendedRid);
  auto roman = catalog::RankDownloadCandidates(Request("Smoke Factory Tour Hazer 2"),
      {{"tour", "Smoke Factory", "Tour Hazer II", {{"Standard", 16}}, 1, 1}});
  assert(roman.recommendedRid == "tour");
  auto ambiguous = catalog::RankDownloadCandidates(Request("Tour Hazer 2", ""),
      {{"a", "Smoke Factory", "Tour Hazer II Aqua", {{"Standard",16}}, 2, 5},
       {"b", "Smoke Factory", "Tour Hazer II Pro", {{"Standard",16}}, 1, 1}});
  assert(!ambiguous.recommendedRid && ambiguous.confidence == catalog::MatchConfidence::Ambiguous);
  auto manufacturerCollision = catalog::RankDownloadCandidates(Request("Beam 200"),
      {{"a", "Acme", "Beam 200", {{"Standard",16}}, 2, 5},
       {"b", "Other", "Beam 200", {{"Standard",16}}, 1, 1}});
  assert(!manufacturerCollision.recommendedRid);

  // Deterministic metadata stand-ins; the original Tivoli binary is not used.
  for (const auto &[model, manufacturer] : std::vector<std::pair<std::string, std::string>>{
      {"Martin Atomic 3000 LED", "Martin"}, {"Martin ELP PAR", "Martin"},
      {"Exterior Linear-1200 Graze", "Martin"}, {"Martin JEM ZR45", "Martin"},
      {"Smoke Factory Tour Hazer II Boxed", "Smoke Factory"},
      {"MAC Viper XIP", "Martin Professional"}, {"MAC Ultra Performance", "Martin Professional"},
      {"VDO Atomic Dot WRM", "Martin Professional"}}) {
    const auto candidate = catalog::RankDownloadCandidates(Request(model),
        {{"real", manufacturer, model, {{"Default",16}, {"DMX Mode",16}}, 1, 1}});
    assert(!candidate.candidates.empty());
    assert(!candidate.recommendedRid); // Mode names alone do not establish equivalence.
  }
  auto multipleModes = Request("Beam 200", "Acme");
  multipleModes.importedModes = {"Standard", "Extended"};
  const auto multi = catalog::RankDownloadCandidates(multipleModes,
      {{"x", "Acme", "Beam 200", {{"Standard",16}, {"Extended",32}}, 1, 1}});
  assert(!multi.recommendedRid && !multi.candidates.empty());
  auto request = Request("Beam 200", "Acme");
  request.fixtureTypeId = "catalog-uuid";
  entries = {{"not-related", "Other", "Unrelated", {{"Standard",16}}, 1, 1}};
  entries.front().uuid = request.fixtureTypeId;
  assert(catalog::RankDownloadCandidates(request, entries).candidates.empty());
}

static void ResolutionLifecycle() {
  const Choice original{Source::OriginalMvr, {}, "/original.gdtf", "Standard"};
  const Choice app{Source::Application, {}, "/app.gdtf", "Standard"};
  const Choice local{Source::Local, {}, "/local.gdtf", "Custom mode"};
  const std::vector<catalog::GdtfCatalogEntry> entries = {
    {"a", "Acme", "Beam 200", {{"Standard",16}}, 1, 1},
    {"b", "Acme", "Beam 200", {{"Standard",16}}, 2, 2}};
  auto result = Analyze(Request("Beam 200", "Acme"), entries, {original, app, local}, app);
  assert(result.selected.revisionId == "b" && result.applied == app);
  const auto automatic = result.selected;
  assert(Complete(result, automatic, "/download-b.gdtf", "Standard"));
  assert(result.status == Status::Downloaded && result.applied.revisionId == "b");
  Choice manual{Source::Catalog, "a", {}, "Standard"};
  assert(Select(result, manual));
  assert(result.origin == SelectionOrigin::User && result.status == Status::Pending);
  assert(!Complete(result, automatic, "/wrong.gdtf", "Standard"));
  assert(!Complete(result, manual, "/wrong-mode.gdtf", "Other"));
  Fail(result, manual, "offline");
  assert(result.applied == app && result.status == Status::DownloadFailed);
  assert(result.selected == manual); // Preserve the proposed revision for retry/review.
  assert(Select(result, local));
  assert(result.applied == local && result.status == Status::Local);
  assert(Select(result, manual));
  Fail(result, manual, "offline");
  assert(result.applied == local); // Explicit fallback wins over previous defaults.
  assert(Select(result, original));
  assert(result.status == Status::OriginalMvr);
  assert(!Select(result, {Source::Local, {}, "/not-validated.gdtf", "Standard"}));
  assert(!Select(result, manual, SelectionOrigin::Automatic));

  auto independent = Analyze(Request("Beam 200", "Acme"), entries, {original}, original);
  assert(independent.origin == SelectionOrigin::Automatic);
  assert(Select(result, manual));
  Cancel(result);
  assert(result.applied == original && result.status == Status::Canceled);
  const auto independentChoice = independent.selected;
  assert(Complete(independent, independentChoice, "/download-b.gdtf", "Standard", true));
  Cancel(independent);
  assert(independent.status == Status::Reused);
  assert(ReplacementKey(independentChoice) == ReplacementKey(automatic));
  auto aliasRequest = Request("Beam 200", "Acme");
  aliasRequest.displayTypeKey = "Another alias";
  auto alias = Analyze(aliasRequest, entries, {original}, original, manual);
  assert(alias.selected == manual && alias.origin == SelectionOrigin::User);
  assert(ReplacementKey(alias.selected) == ReplacementKey(manual));
  auto noMatch = Analyze(Request("No useful model"), entries, {original}, original);
  assert(noMatch.applied == original && noMatch.status == Status::OriginalMvr);
  assert(noMatch.ranking.confidence == catalog::MatchConfidence::NoMatch);
}

static void ExplicitDownloadIntent() {
  auto request = Request("Martin ELP PAR", "Custom", "DMX Mode", 14);
  const std::vector<catalog::GdtfCatalogEntry> entries = {
      {"77879", "Martin Professional", "ELP PAR", {{"Basic",14}, {"Compact",9}}, 1, 1},
      {"77880", "Martin Professional", "ELP PAR IP", {{"Basic",14}}, 2, 5}};
  auto ranking = catalog::RankDownloadCandidates(request, entries);
  assert(!ranking.recommendedRid && ranking.downloadRid == "77879");
  const Choice original{Source::OriginalMvr, {}, "/original.gdtf", "DMX Mode"};
  auto automatic = Analyze(request, entries, {original}, original);
  assert(automatic.status == Status::OriginalMvr);
  auto requested = Analyze(request, entries, {original}, original, {}, {}, CatalogIntent::DownloadRequested);
  assert(requested.status == Status::Pending && requested.selected.revisionId == "77879");
  assert(requested.selected.mode.empty() && requested.applied == original);
  assert(requested.origin == SelectionOrigin::DownloadRequested);
  assert(!Select(requested, {Source::Catalog, "77880", {}, {}}, SelectionOrigin::DownloadRequested));
  request.importedModes = {"DMX Mode", "Other"};
  auto mixed = Analyze(request, entries, {original}, original, {}, {}, CatalogIntent::DownloadRequested);
  assert(mixed.status == Status::Pending && mixed.selected.mode.empty());
  request.manufacturer = "Other";
  assert(!catalog::RankDownloadCandidates(request, entries).downloadRid);
  auto unknownMaker = Request("Beam 200", "Custom", "Standard", 16);
  auto ambiguousDownload = Analyze(unknownMaker,
      {{"known-mode", "Acme", "Beam 200", {{"Standard",16}}, 1, 1},
       {"other-maker", "Other", "Beam 200", {{"Different",16}}, 1, 1}},
      {original}, original, {}, {}, CatalogIntent::DownloadRequested);
  assert(!ambiguousDownload.ranking.downloadRid);
  assert(ambiguousDownload.status == Status::OriginalMvr);

  auto unknown = Request("Beam 200", "Custom", "DMX Mode", 16);
  assert(!catalog::RankDownloadCandidates(unknown,
      {{"a", "Acme", "Beam 200", {{"Standard",16}}, 1, 1},
       {"b", "Other", "Beam 200", {{"Standard",16}}, 1, 1}}).downloadRid);
}

static void IndexedPolicy() {
  using namespace catalog;
  std::vector<GdtfCatalogEntry> entries = {
      {"official", "Martin", "MAC Aura XB", {{"Standard", 16}}, 2, 4},
      {"latest", "Martin", "MAC Aura XB", {{"Standard", 16}}, 3, 2},
      {"rated", "Martin", "MAC Aura XB", {{"Standard", 16}}, 1, 5},
      {"wrong", "Martin", "MAC Aura XB (IP65)", {{"Standard", 16}}, 6, 5}};
  entries[0].uploader = "Manuf.";
  entries[1].uploader = "User";
  entries[2].uploader = "Martin";
  entries[3].uploader = "Manuf.";
  auto req = Request("MAC Aura XB", "Martin");
  const CatalogIndex index(entries);
  CatalogSearch search(index);
  assert(search.Rank(req).recommendedRid == "latest");
  for (auto priority : {RevisionPriority::ManufacturerFirst, RevisionPriority::ManufacturerOnly,
                        RevisionPriority::Rating}) {
    req.policy.priority = priority;
    const auto result = search.Rank(req);
    assert(result.recommendedRid == RankDownloadCandidates(req, entries).recommendedRid);
    assert(result.recommendedRid == (priority == RevisionPriority::Rating ? "rated" : "official"));
  }
  req.policy.review = Review::Always;
  assert(!search.Rank(req).downloadRid && !search.Rank(req).recommendedRid);
  assert(ComputeNumericTokenCompatibility(BuildCanonicalFixtureModel("Beam 200 IP65"),
      BuildCanonicalFixtureModel("Beam 300 IP65")) == NumericTokenCompatibility::Different);

  std::vector<GdtfCatalogEntry> large;
  for (int i = 0; i < 14000; ++i)
    large.emplace_back(std::to_string(i), "Acme", "Luminaire " + std::to_string(1000 + i / 7),
                       std::vector<GdtfCatalogModeCandidate>{{"Standard", 16}}, i, 3);
  const CatalogIndex snapshot(large);
  CatalogSearch batch(snapshot);
  for (int i = 0; i < 200; ++i) {
    auto query = Request("Luminaire " + std::to_string(1000 + i), "Acme");
    assert(snapshot.Lookup(query).size() == 7);
    assert(batch.Rank(query).recommendedRid == std::to_string(i * 7 + 6));
    assert(batch.Rank(query).recommendedRid == std::to_string(i * 7 + 6));
  }
}

static void EmbeddedProfileEvidence() {
  using namespace catalog;
  auto request = Request("Rivale Profile", "", "Standard_540", 42);
  request.fixtureTypeId = "159972D3-4E9C-48B2-9840-B912F7547FB9";
  request.patchCapacity = 42;
  request.importedModes = {"Standard_540"};
  GdtfCatalogEntry revision{"161767", "Ayrton", "Rivale Profile", {{"Standard_540", 42}}, 1, 1};
  revision.uuid = "159972d3-4e9c-48b2-9840-b912f7547fb9";
  const std::vector<GdtfCatalogEntry> entries{
      revision, {"other", "Other", "Rivale Profile", {{"Standard_540", 42}}, 2, 1}};
  const CatalogIndex index(entries);
  CatalogSearch search(index);
  const auto ambiguous = search.Rank(request);
  assert(!ambiguous.downloadRid);
  assert(ambiguous.diagnostics.find("ambiguous-model-candidates") != std::string::npos);
  request.manufacturer = "Ayrton";
  assert(search.Rank(request).downloadRid == revision.rid);

  // Simulate a catalog exposing only the embedded ShortName.
  revision.fixtureName = "Rivale";
  const std::vector<GdtfCatalogEntry> abbreviated{revision};
  const CatalogIndex shortIndex(abbreviated);
  CatalogSearch shortSearch(shortIndex);
  assert(!shortSearch.Rank(request).downloadRid);
  request.embeddedShortName = "Rivale";
  auto match = shortSearch.Rank(request);
  assert(match.downloadRid == revision.rid && !match.recommendedRid);
  assert(match.diagnostics.find("embedded-short-name-for-validation") != std::string::npos);
  auto full = revision;
  full.rid = "full";
  full.fixtureName = "Rivale Profile";
  assert(RankDownloadCandidates(request, {revision, full}).downloadRid == full.rid);
  auto reject = [&](auto changed) { assert(!shortSearch.Rank(changed).downloadRid); };
  auto changed = request;
  changed.fixtureTypeId.clear();
  reject(changed);
  changed = request;
  changed.manufacturer = "Other";
  reject(changed);
  changed = request;
  changed.requestedFootprint = 41;
  reject(changed);
  changed = request;
  changed.requestedMode = "Extended";
  reject(changed);
  changed = request;
  changed.policy.review = Review::Always;
  reject(changed);
  changed = request;
  changed.policy.acceptance = Acceptance::Strict;
  reject(changed);
  changed = request;
  changed.policy.priority = RevisionPriority::ManufacturerOnly;
  reject(changed);
  assert(shortSearch.Rank(changed).diagnostics.find("reason=manufacturer-only") != std::string::npos);
}

int main() {
  EmbeddedProfileEvidence();
  IndexedPolicy();
  using namespace mvr::gdtf_import_matching;
  assert(ExtractFixtureNameFromGdtfSpec("Look_Solutions@Viper_2.6") == "Look_Solutions@Viper_2.6");
  assert(ExtractFixtureNameFromGdtfSpec("Custom@Oz_/_Alice.gdtf") == "Custom@Oz_/_Alice");
  auto mini = BuildDownloadRequest("", "Clay_Paky@Mini_B_Extended_RGBW_16B", "", "", 0);
  assert(mini.manufacturer == "Clay_Paky" && mini.authoritativeFixtureNames.front() == "Mini_B");
  auto ranked = catalog::RankDownloadCandidates(mini,
      {{"one", "Clay Paky", "Mini-B", {{"Extended RGBW16bit",29}}, 1, 1},
       {"two", "Clay Paky", "Mini-B", {{"Basic",10}}, 9, 5}});
  assert(ranked.recommendedRid == "one");
  assert(ranked.candidates.front().rank.modeTier == catalog::GdtfModeMatchTier::Semantic);
  for (const auto &identity : {"Generic@LED_RGB_8B", "Generic@LED_RGBW_16B"}) {
    const auto request = BuildDownloadRequest("", identity, "", "", 0);
    const bool rgb = request.embeddedMode == "RGB_8B";
    const std::string model = rgb ? "LED RGB8" : "RGBW 16bit";
    auto result = catalog::RankDownloadCandidates(request,
        {{"safe", "Generic", model, {{model, rgb ? 3 : 8}}, 1, 1},
         {"other", "Other", model, {{model, rgb ? 3 : 8}}, 9, 5}});
    assert(result.recommendedRid == "safe");
  }
  assert(BuildDownloadRequest("", "Fixture_Internal_Parts@Bar", "", "", 0).internalComponent);
  assert(BuildDownloadRequest("", "Maker@Unit_M1_MC", "", "", 0).internalComponent);
  {
    auto custom = Request("Custom@Sully_/_Tibo_HE_-_Mode_4", "Custom", "", 0);
    const std::vector<catalog::GdtfCatalogEntry> entries = {
        {"73815", "Robert Juliat", "Sully", {{"Mode 4 - Full - HS",20}}, 1, 1}};
    catalog::CatalogIndex index(entries);
    catalog::CatalogSearch search(index);
    const auto review = catalog::ReviewConsoleAlternatives(custom, search);
    assert(review && !review->ranking.downloadRid && !review->ranking.recommendedRid);
    assert(review->evidence.requestedMode == "mode4" && review->evidence.manufacturer == "Robert Juliat");
    auto both = entries;
    both.push_back({"second", "Robert Juliat", "Tibo HE", {{"Mode 4",6}}, 1, 1});
    catalog::CatalogIndex ambiguousIndex(both);
    catalog::CatalogSearch ambiguousSearch(ambiguousIndex);
    const auto suggestion = catalog::ReviewConsoleAlternatives(custom, ambiguousSearch);
    assert(suggestion && !suggestion->ranking.recommendedRid && !suggestion->ranking.downloadRid);
    assert(suggestion->ranking.candidates.front().rid == "second");
    custom.policy.preselect = false;
    assert(!catalog::ReviewConsoleAlternatives(custom, search));
  }
  auto sully = Request("Robert Juliat@Sully", "Robert Juliat", "Full RGB", 0);
  sully.patchCapacity = 1;
  const auto sullyRanking = catalog::RankDownloadCandidates(sully,
      {{"73815", "Robert Juliat", "Sully", {{"Mode 5 - Full - RGB",22}}, 1, 1}});
  assert(sullyRanking.recommendedRid == "73815" && sullyRanking.candidates.front().automaticSafe);
  const auto limits = mvr::gdtf_patch_evidence::AvailableSpace({
      {"A","","1.500"}, {"A","","2.1"}, {"B","","2.10"}, {"C","","3.512"},
      {"D","","1.20",true}, {"E","","1.2"}, {"F","","1.2"}});
  assert(limits.at("A") == 9 && limits.at("C") == 1 && limits.at("D") < 0 && limits.at("E") == 0);
  const auto family = catalog::RankDownloadCandidates(
      Request("Mini_B_Extended_RGBW_16B", "Clay_Paky"),
      {{"mini", "Clay Paky", "Mini B", {{"Standard", 16}}, 1, 1}});
  assert(!family.candidates.empty() && !family.downloadRid && !family.recommendedRid);
  using mvr::gdtf_patch_evidence::RepeatedSpacing;
  assert(RepeatedSpacing({{"Aura", "DMX Mode", "1.1"}, {"Aura", "DMX Mode", "1.26"},
                          {"Aura", "DMX Mode", "1.51"}}).at("Aura") == 25);
  assert(RepeatedSpacing({{"Aura", "DMX Mode", "1.1"}, {"Aura", "DMX Mode", "1.26"}}).empty());
  assert(RepeatedSpacing({{"Aura", "DMX Mode", "1.1"}, {"Aura", "DMX Mode", "1.26"},
                          {"Aura", "DMX Mode", "1.52"}}).empty());
  assert(RepeatedSpacing({{"Aura", "A", "1.1"}, {"Aura", "A", "1.26"},
                          {"Aura", "B", "1.51"}}).empty());
  assert(RepeatedSpacing({{"Aura", "A", "1.1"}, {"Aura", "A", "1.26"},
                          {"Aura", "A", "1.51"}, {"Other", "A", "1.26"}}).empty());
  assert(RepeatedSpacing({{"A","", "1.1"}, {"A","", "1.5"}, {"A","", "1.9"},
                          {"A","", "1.20"}, {"A","", "1.24"}}).at("A") == 4);
  assert(RepeatedSpacing({{"A","", "1.1"}, {"A","", "1.5"}, {"A","", "1.9"},
                          {"A","", "2.20"}}).empty());
  std::vector<mvr::gdtf_patch_evidence::Entry> runs = {
      {"A","","1.1"}, {"A","","1.26"}, {"A","","1.51"},
      {"A","","2.8"}, {"A","","2.33"}, {"A","","2.58"}};
  assert(RepeatedSpacing(runs).at("A") == 25);
  runs.back().address = "2.57";
  assert(RepeatedSpacing(runs).empty());
  int cancelChecks = 0;
  std::vector<catalog::GdtfCatalogEntry> largeCatalog(10000,
      {"a", "Acme", "Beam 200", {{"Standard",16}}, 1, 1});
  const auto canceled = catalog::RankDownloadCandidates(Request("Beam 200", "Acme"),
      largeCatalog, 8, [&] { return ++cancelChecks >= 4; });
  assert(cancelChecks <= 5 && canceled.candidates.empty() && !canceled.recommendedRid);
  ExplicitDownloadIntent();
  RankingRegressions();
  ResolutionLifecycle();
}
