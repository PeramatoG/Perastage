#include "rider_fixture_resolution.h"
#include "rider_profile_choice.h"

#include <cassert>
#include <filesystem>
#include <fstream>

namespace GdtfDictionary {

// Implements the production dictionary lookup contract for isolated testing.
std::optional<Entry> FindInLoadedDictionary(
    const std::unordered_map<std::string, Entry> &dictionary,
    const std::string &type, bool validateExistingPath) {
  const std::string key = NormalizeTypeKey(type);
  for (const auto &[alias, entry] : dictionary) {
    if (NormalizeTypeKey(alias) != key)
      continue;
    if (validateExistingPath && !entry.path.empty() &&
        !std::filesystem::exists(entry.path))
      return std::nullopt;
    return entry;
  }
  return std::nullopt;
}

} // namespace GdtfDictionary

// Verifies conservative matching, dictionary priority, and mode ambiguity.
int main() {
  using namespace mvr::gdtf_catalog_matcher;
  using namespace rider_fixture_resolution;

  const auto profilePath =
      std::filesystem::temp_directory_path() / "perastage-resolution-test.gdtf";
  std::ofstream(profilePath).put('\n');
  std::unordered_map<std::string, GdtfDictionary::Entry> dictionary{
      {"GLP JDC1", {profilePath.string(), "Mode 1"}}};
  std::vector<RiderImporter::FixtureTypeRequest> requests{
      {"GLP JDC1", "GLPJDC1", 12, {"LX1", "LX2"}},
      {"PIXEL STROBE 400 RGB", "PIXELSTROBE400RGB", 8, {"LX2"}},
      {"PIXEL STROBE 800 RGB", "PIXELSTROBE800RGB", 2, {"LX3"}}};
  std::vector<GdtfCatalogEntry> catalog{
      {"revision-400", "Prolight Spain", "PIXEL STROBE 400 RGB",
       {{"Standard", 24}}, 10, 5.0f},
      {"revision-jdc1", "GLP", "JDC1", {{"Standard", 62}}, 11, 5.0f}};

  Analysis analysis = Service::Analyze(requests, dictionary, catalog);
  assert(analysis.RequiresPreflight());
  assert(analysis.items[0].state == State::Dictionary);
  assert(analysis.items[1].state == State::Suggested);
  assert(analysis.items[2].state != State::Suggested);
  const auto remainingAfterInitialMatch =
      Service::BuildCatalogMatchTargets(analysis);
  assert(remainingAfterInitialMatch.size() == 1);
  assert(remainingAfterInitialMatch.front().analysisIndex == 2);

  Analysis dictionaryOnlyPreflight = Service::Analyze(requests, dictionary, {});
  const auto catalogTargets =
      Service::BuildCatalogMatchTargets(dictionaryOnlyPreflight);
  assert(catalogTargets.size() == 2);
  assert(catalogTargets[0].analysisIndex == 1);
  assert(catalogTargets[1].analysisIndex == 2);
  assert(catalogTargets[0].request.typeName == requests[1].typeName);

  const Analysis allKnown = Service::Analyze({requests.front()}, dictionary, {});
  assert(!allKnown.RequiresPreflight());
  const Analysis offlineUnknown = Service::Analyze({requests[2]}, dictionary, {});
  assert(offlineUnknown.RequiresPreflight());
  assert(offlineUnknown.items.front().state == State::Unresolved);
  const Analysis emptyPath = Service::Analyze(
      {requests.front()}, {{"GLP JDC1", GdtfDictionary::Entry{}}}, {});
  assert(emptyPath.RequiresPreflight());

  Service::SelectCatalogEntry(analysis.items[1], *analysis.items[1].suggestedEntry);
  assert(analysis.items[1].selectedMode == "Standard");
  GdtfCatalogEntry multiMode{"multi", "Maker", "Model", {{"A", 8}, {"B", 16}},
                             1, 1.0f};
  Service::SelectCatalogEntry(analysis.items[1], multiMode);
  assert(analysis.items[1].selectedMode == "A");
  Service::SelectGeneric(analysis.items[2]);
  assert(analysis.items[2].IsReady());

  Analysis defaultFallback = Service::Analyze({requests[2]}, dictionary, {});
  Service::FinalizeDefaults(defaultFallback);
  assert(defaultFallback.items.front().state == State::Generic);
  Analysis ambiguousFallback = Service::Analyze({requests[1]}, dictionary, catalog);
  Service::SelectCatalogEntry(ambiguousFallback.items.front(), multiMode);
  Service::FinalizeDefaults(ambiguousFallback);
  assert(ambiguousFallback.items.front().selectedMode == "A");
  std::vector<GdtfCatalogEntry> variants{
      {"fs", "Robe Lighting", "Robin Esprite FS", {{"Full", 90}}, 9, 0},
      {"std", "Robe Lighting", "Robin Esprite", {{"Extended", 90}, {"Standard", 49}}, 8, 0},
      {"wash", "Robe Lighting", "Robin Spiider", {{"Basic", 12}}, 8, 0},
      {"other", "Robe Lighting", "Robin LEDBeam 600", {{"Full", 80}}, 9, 0},
      {"beam", "Robe Lighting", "Robin LEDBeam 150 RGBW", {{"Standard", 22}}, 8, 0},
      {"strip", "Showtec", "Sunstrip Active MKII", {}, 8, 0},
      {"lens", "ETC", "Source Four Zoom", {{"Full", 1}}, 8, 0}};
  auto rider = Service::Analyze({{"Robe ESPRITE"}, {"Robe Spiider"}, {"Robe LEDBeam 150"},
                                 {"Showtec Sunstrip Active"}, {"ETC Source Four 26 Degree"}}, {}, variants);
  Service::FinalizeDefaults(rider);
  for (size_t i = 0; i < 4; ++i) {
    assert(rider.items[i].selectedEntry);
    const std::string ids[] = {"std", "wash", "beam", "strip"};
    assert(rider.items[i].selectedEntry->rid == ids[i]);
  }
  assert(rider.items[0].selectedMode == "Standard");
  assert(rider.items[4].state == State::Generic);
  assert(rider.items[3].state == State::Review);
  Service::SetCreate(rider.items[0], false);
  Service::SetCreate(rider.items[0], true);
  assert(rider.items[0].origin == ResolutionOrigin::AutomaticMatch);
  std::string selected = "Missing";
  assert(!ResolvePackageMode(multiMode.modes, false, selected));
  assert(ResolvePackageMode(multiMode.modes, true, selected) && selected == "A");
  selected = "B";
  assert(ResolvePackageMode(multiMode.modes, false, selected) && selected == "B");
  selected.clear();
  assert(!ResolvePackageMode({{"A", 0}, {"B", 8, true}}, true, selected));
  assert(ResolvePackageMode({{"Full", 120}, {"Standard", 22}}, false, selected));
  assert(selected == "Standard");
  assert(ModelKey("Source Four 26 Degree") == ModelKey("Source Four 26\xC2\xB0"));
  RankedCandidate beam;
  beam.rid = "test";
  beam.manufacturer = "Robe Lighting";
  beam.fixtureName = "Robin LEDBeam 150 RGBW";
  assert(TextEvidence("Robe LEDBeam 150 RGBW", beam, {}) > 0);
  assert(!TextEvidence("Robe LEDBeam 150 RGBA", beam, {}));
  assert(!TextEvidence("Robe LEDBeam 350", beam, {}));
  assert(!TextEvidence("Robe LEDBeam 150", beam, {.acceptance = Acceptance::Strict}));
  auto disabled = Service::Analyze({{"Robe Spiider"}}, {}, variants, {}, nullptr, {.preselect = false});
  assert(!disabled.items.front().selectedEntry);
  Analysis preservedChoice = Service::Analyze({requests[1]}, dictionary, {});
  Service::SelectGeneric(preservedChoice.items.front());
  const Analysis backgroundMatch =
      Service::Analyze({requests[1]}, dictionary, catalog);
  Service::MergeCatalogSuggestions(preservedChoice, backgroundMatch);
  assert(preservedChoice.items.front().state == State::Generic);

  RiderImporter::FixtureTypeRequest editedRequest{
      "GLP JDC1 16CH", "GLPJDC116CH", 4, {"LX1"}};
  Analysis edited = Service::Analyze({editedRequest}, {}, catalog);
  assert(edited.items.front().originalFixtureType == "GLP JDC1 16CH");
  edited.items.front().effectiveFixtureType = "GLP JDC1";
  Service::ResolveItem(edited.items.front(), {}, catalog);
  assert(edited.items.front().originalFixtureType == "GLP JDC1 16CH");
  assert(edited.items.front().effectiveFixtureType == "GLP JDC1");
  assert(edited.items.front().selectedEntry);
  assert(edited.items.front().selectedEntry->rid == "revision-jdc1");
  assert(edited.items.front().origin == ResolutionOrigin::AutomaticMatch);
  Service::SetCreate(edited.items.front(), false);
  assert(edited.items.front().origin == ResolutionOrigin::Skipped);

  Service::FallbackAfterFailure(analysis.items[1], "Download failed");
  assert(analysis.items[1].origin == ResolutionOrigin::GenericFallback);
  assert(!analysis.items[1].selectedEntry);
  assert(analysis.items[1].details.find("Download failed") != std::string::npos);

  assert(Service::IsValidProgressTransition(
      {ProgressStage::LoadingCatalog}, {ProgressStage::ParsingCatalog}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::ParsingCatalog},
      {ProgressStage::WaitingForCredentials}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::WaitingForCredentials},
      {ProgressStage::Authenticating}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::Authenticating},
      {ProgressStage::DownloadingCatalog}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::DownloadingCatalog},
      {ProgressStage::ParsingCatalog}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::ParsingCatalog},
      {ProgressStage::MatchingFixtures, 1, 2, 1}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::MatchingFixtures, 1, 2, 1},
      {ProgressStage::MatchingFixtures, 2, 2, 1}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::MatchingFixtures, 2, 2, 1},
      {ProgressStage::Complete, 2, 2, 1}));
  assert(!Service::IsValidProgressTransition(
      {ProgressStage::MatchingFixtures, 2, 2, 1},
      {ProgressStage::MatchingFixtures, 3, 2, 1}));
  assert(Service::IsValidProgressTransition(
      {ProgressStage::LoadingCatalog}, {ProgressStage::Unavailable}));
  assert(StatusSemanticForOrigin(ResolutionOrigin::Dictionary) ==
         StatusSemantic::Neutral);
  assert(StatusSemanticForOrigin(ResolutionOrigin::DictionaryModified) ==
         StatusSemantic::Modified);
  assert(StatusSemanticForOrigin(ResolutionOrigin::AutomaticMatch) ==
         StatusSemantic::Success);
  assert(StatusSemanticForOrigin(ResolutionOrigin::UserSelection) ==
         StatusSemantic::Information);
  assert(StatusSemanticForOrigin(ResolutionOrigin::GenericFallback) ==
         StatusSemantic::Warning);
  assert(StatusSemanticForOrigin(ResolutionOrigin::Skipped) ==
         StatusSemantic::Muted);

  std::vector<Progress> reportedProgress;
  const Analysis progressAnalysis = Service::Analyze(
      {requests[1], requests[2]}, {}, catalog,
      [&](const Progress &progress) { reportedProgress.push_back(progress); });
  assert(progressAnalysis.items.size() == 2);
  assert(reportedProgress.size() == 3);
  assert(reportedProgress[0].stage == ProgressStage::MatchingFixtures);
  assert(reportedProgress[0].current == 1 && reportedProgress[0].total == 2);
  assert(reportedProgress[1].current == 2 && reportedProgress[1].total == 2);
  assert(reportedProgress[2].stage == ProgressStage::Complete);
  assert(reportedProgress[2].automaticMatches == 1);

  Analysis displayedPlan;
  displayedPlan.items.resize(7);
  for (size_t index = 0; index < 5; ++index) {
    displayedPlan.items[index].create = true;
    displayedPlan.items[index].origin = ResolutionOrigin::Dictionary;
  }
  for (size_t index = 5; index < 7; ++index) {
    displayedPlan.items[index].create = true;
    displayedPlan.items[index].origin = ResolutionOrigin::GenericFallback;
  }
  const Summary displayedSummary = Service::Summarize(displayedPlan);
  assert(displayedSummary.created == 7);
  assert(displayedSummary.dictionary == 5);
  assert(displayedSummary.automaticMatches == 0);
  assert(displayedSummary.genericFallbacks == 2);
  displayedPlan.items[0].origin = ResolutionOrigin::AutomaticMatch;
  displayedPlan.items[1].create = false;
  displayedPlan.items[1].origin = ResolutionOrigin::Skipped;
  const Summary changedSummary = Service::Summarize(displayedPlan);
  assert(changedSummary.created == 6);
  assert(changedSummary.dictionary == 3);
  assert(changedSummary.automaticMatches == 1);
  assert(changedSummary.genericFallbacks == 2);
  assert(changedSummary.skipped == 1);

  Analysis renamedDuringMatch = Service::Analyze({requests[1]}, {}, {});
  renamedDuringMatch.items.front().effectiveFixtureType = "Edited after start";
  Service::MergeCatalogSuggestions(renamedDuringMatch, backgroundMatch);
  assert(!renamedDuringMatch.items.front().selectedEntry);

  Analysis stableRows = Service::Analyze({requests[1], requests[2]}, {}, {});
  const std::string neighborIdentity =
      stableRows.items[1].originalFixtureType;
  const Analysis firstMatch = Service::Analyze({requests[1]}, {}, catalog);
  Service::MergeCatalogSuggestion(stableRows.items[0], firstMatch.items[0]);
  assert(stableRows.items.size() == 2);
  assert(stableRows.items[1].originalFixtureType == neighborIdentity);
  Service::MergeCatalogSuggestion(stableRows.items[0], firstMatch.items[0]);
  assert(stableRows.items.size() == 2);
  assert(stableRows.items[1].originalFixtureType == neighborIdentity);

  std::filesystem::remove(profilePath);
  return 0;
}
