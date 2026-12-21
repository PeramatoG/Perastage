#include "gdtf_resolution_resources.h"
#include "gdtf_import_matching.h"
#include "gdtf_compound_review.h"
#include "gdtf_resolution.h"
#include "runtime_storage.h"
#include "support/archive_entry_test_utils.h"
#include <wx/init.h>
#include <cassert>
#include <fstream>

namespace fs = std::filesystem;
using namespace gdtf_resolution;

static void LensAnnotationReview() {
  using namespace mvr::gdtf_catalog_matcher;
  auto request = mvr::gdtf_import_matching::BuildDownloadRequest(
      "", "Studio 500 (Bulb=LED) (Lens=Wide)", "1", "Acme", 34);
  const std::vector<GdtfCatalogEntry> entries{
      {"base", "Acme", "Studio 500", {{"Mode 1 - Full",34},{"Mode 2 - Reduced",29}}, 1, 1},
      {"other", "Other", "Studio 500", {{"Mode 1 - Full",34}}, 2, 1}};
  const CatalogIndex index(entries);
  CatalogSearch search(index);
  assert(!search.Rank(request).downloadRid);
  const auto review = ReviewConsoleAlternatives(request, search);
  assert(review && !review->ranking.downloadRid && !review->ranking.recommendedRid);
  const auto &best = review->ranking.candidates.front();
  assert(best.rid == "base");
  auto actual = CatalogProfile(best);
  assert(ReviewMode(actual, review->evidence, 34) == "Mode 1 - Full");
  actual.modes.front().footprint = 35;
  assert(ReviewMode(actual, review->evidence, 35).empty());
  request.requestedFootprint = 29;
  assert(!ReviewConsoleAlternatives(request, search));
  request.requestedFootprint = 34;
  request.policy.acceptance = Acceptance::Strict;
  assert(!ReviewConsoleAlternatives(request, search));
  request.policy.acceptance = Acceptance::Balanced;
  request.authoritativeFixtureNames = {"Studio 500 (IP65) (Lens=Wide)"};
  assert(!ReviewConsoleAlternatives(request, search));

  auto single = mvr::gdtf_import_matching::BuildDownloadRequest(
      "", "Studio 500 (Bulb=LED)", "1", "Acme", 1);
  actual.modes = {{"Default",3}, {"9CH",9}};
  assert(ReviewMode(actual, single, 1).empty());
}

static void FamilyModeReview() {
  using namespace mvr::gdtf_catalog_matcher;
  auto request = mvr::gdtf_import_matching::BuildDownloadRequest(
      "", "MAC Quantum Basic (Bulb=LED)", "Basic", "Martin", 17);
  std::vector<GdtfCatalogEntry> entries{
      {"93699", "Martin Professional", "MAC Quantum Wash", {{"Basic",17},{"Extended",33}}, 5, 1},
      {"37128", "Martin Professional", "MAC Quantum Wash", {{"Basic",17}}, 3, 1},
      {"36847", "Martin Professional", "MAC Quantum Profile", {{"Basic",19}}, 9, 1},
      {"other", "Other", "MAC Quantum Profile", {{"Basic",17}}, 10, 5}};
  const CatalogIndex index(entries);
  CatalogSearch search(index);
  const auto initial = search.Rank(request);
  assert(!initial.downloadRid && !initial.recommendedRid);
  auto review = ReviewConsoleAlternatives(request, search);
  assert(review && !review->ranking.downloadRid && !review->ranking.recommendedRid);
  const auto &best = review->ranking.candidates.front();
  assert(best.rid == "93699" && review->ranking.confidence == MatchConfidence::Review);
  auto profile = CatalogProfile(best);
  const auto mode = ReviewMode(profile, review->evidence, 17);
  assert(mode == "Basic");
  Resolution row;
  row.ranking = review->ranking;
  assert(Select(row, {Source::Catalog, best.rid, {}, mode}, SelectionOrigin::ReviewProposal));
  assert(row.status == Status::Proposed && row.selected.mode == "Basic");
  profile.model = "MAC Quantum Profile";
  assert(ReviewMode(profile, review->evidence, 17).empty());
  profile.model = best.fixtureName;
  profile.modes.front().footprint = 18;
  assert(ReviewMode(profile, review->evidence, 18).empty());

  request.requestedFootprint = 19;
  const auto profileReview = ReviewConsoleAlternatives(request, search);
  assert(profileReview && profileReview->ranking.candidates.front().rid == "36847");
  request.requestedFootprint = 0;
  assert(!ReviewConsoleAlternatives(request, search));
  request.requestedFootprint = 17;
  request.policy.acceptance = Acceptance::Strict;
  assert(!ReviewConsoleAlternatives(request, search));
  request.policy.acceptance = Acceptance::Balanced;
  request.policy.preselect = false;
  assert(!ReviewConsoleAlternatives(request, search));
  request.policy.preselect = true;
  auto ambiguous = entries;
  for (int i = 0; i < 10; ++i) {
    auto revision = entries.front();
    revision.rid = std::to_string(i);
    ambiguous.push_back(revision);
  }
  ambiguous.push_back({"000", "Martin Professional", "MAC Quantum Spot", {{"Basic",17}}, 5, 1});
  for (int pass = 0; pass < 2; ++pass) {
    const CatalogIndex tiedIndex(ambiguous);
    CatalogSearch tied(tiedIndex);
    const auto suggestion = ReviewConsoleAlternatives(request, tied);
    assert(suggestion && !suggestion->ranking.recommendedRid && !suggestion->ranking.downloadRid);
    const auto &choice = suggestion->ranking.candidates.front();
    assert(choice.rid == "0" && suggestion->ranking.confidence == MatchConfidence::Review);
    assert(ReviewMode(CatalogProfile(choice), suggestion->evidence, 17) == "Basic");
    std::reverse(ambiguous.begin(), ambiguous.end());
  }
}

static void NumericModeReview() {
  using namespace mvr::gdtf_catalog_matcher;
  auto request = mvr::gdtf_import_matching::BuildDownloadRequest(
      "", "Q-7 (Bulb=LED)", "8", "SGM", 8);
  Profile profile;
  profile.model = "Q-7";
  profile.manufacturer = "SGM Light";
  profile.usable = true;
  profile.modes = {{"6 Channel RAW", 6}, {"8 Channel XC-5 Emulation", 8},
                   {"8 Channel RAW", 8}, {"10 Channel CTC", 10}};
  assert(ResolveAutomaticMode(profile, request, 8).mode.empty());
  assert(ReviewMode(profile, request, 8) == "8 Channel RAW");
  std::reverse(profile.modes.begin(), profile.modes.end());
  assert(ReviewMode(profile, request, 0) == "8 Channel RAW");
  request.policy.acceptance = Acceptance::Strict;
  assert(ReviewMode(profile, request, 8).empty());
  request.policy.acceptance = Acceptance::Balanced;
  request.requestedMode = "8 Channel XC-5 Emulation";
  assert(ReviewMode(profile, request, 8) == request.requestedMode);
  request.requestedMode = "8";
  profile.modes.push_back({"8 Channel CTC", 8});
  assert(ReviewMode(profile, request, 8) == "8 Channel CTC");
  std::reverse(profile.modes.begin(), profile.modes.end());
  assert(ReviewMode(profile, request, 8) == "8 Channel CTC");
}

static void AutomaticModes() {
  LensAnnotationReview();
  NumericModeReview();
  FamilyModeReview();
  {
    auto evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
        "Instance", "Acme Studio PAR", "DMX Mode", "Custom", 13);
    Profile actual;
    actual.model = "Studio PAR";
    actual.manufacturer = "Acme";
    actual.usable = true;
    actual.modes = {{"Compact", 8}, {"Basic", 14}};
    assert(ResolveAutomaticMode(actual, evidence, 14).mode.empty());
    assert(ReviewMode(actual, evidence, 14) == "Basic");
    evidence.patchCapacity = 14;
    assert(ReviewMode(actual, evidence, 0).empty());
    assert(ReviewMode(actual, evidence, 15).empty());
    evidence.requestedMode = "Compact";
    assert(ReviewMode(actual, evidence, 14).empty());
    evidence.requestedMode = "DMX Mode";
    evidence.policy.infer = false;
    assert(ReviewMode(actual, evidence, 14).empty());
    evidence.policy.infer = true;
    actual.modes.push_back({"Other", 14});
    assert(ReviewMode(actual, evidence, 14) == "Basic");
    evidence.requestedFootprint = 0;
    assert(ResolveAutomaticMode(actual, evidence, 14).mode.empty());
    assert(ReviewMode(actual, evidence, 14) == "Basic");
    assert(ReviewMode(actual, evidence, 0).empty());
    evidence.requestedFootprint = 13;
    actual.modes.back().footprint = 13;
    assert(ReviewMode(actual, evidence, 14) == "Other");
  }
  {
    auto evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
        "Instance", "Dalis 860", "Mode 2", "Robert Juliat", 0);
    Profile actual;
    actual.model = "Dalis 860";
    actual.manufacturer = "Robert Juliat";
    actual.usable = true;
    actual.modes = {{"Mode20: Other", 10}, {"Mode2: Full 1Group 16bit", 18}};
    assert(ResolveAutomaticMode(actual, evidence, 10).mode.empty());
    assert(ReviewMode(actual, evidence, 10) == actual.modes[1].name);
    evidence.policy.preselect = false;
    assert(ReviewMode(actual, evidence, 18).empty());
    evidence.policy.preselect = true;
    evidence.policy.acceptance = mvr::gdtf_catalog_matcher::Acceptance::Strict;
    assert(ReviewMode(actual, evidence, 18).empty());
    evidence.policy.acceptance = mvr::gdtf_catalog_matcher::Acceptance::Balanced;
    actual.modes.push_back({"Mode 2 - Compact", 12});
    assert(ReviewMode(actual, evidence, 0) == "Mode 2 - Compact");
    assert(ReviewMode(actual, evidence, 12) == actual.modes.back().name);
    evidence.requestedFootprint = 18;
    assert(ReviewMode(actual, evidence, 12) == actual.modes[1].name);
    evidence.patchCapacity = 17;
    assert(ReviewMode(actual, evidence, 18) == actual.modes[1].name);
    evidence.patchCapacity = 0;
    actual.modes[1].unsupportedBreaks = true;
    assert(ReviewMode(actual, evidence, 18).empty());
    actual.modes[1].unsupportedBreaks = false;
    evidence.importedModes = {"Mode 1", "Mode 2"};
    assert(ReviewMode(actual, evidence, 18).empty());
    evidence.importedModes.clear();
    actual.manufacturer = "Other";
    assert(ReviewMode(actual, evidence, 18).empty());
  }
  Profile profile;
  profile.usable = true;
  profile.modes = {{"Standard",14}, {"Extended",25}};
  mvr::gdtf_catalog_matcher::GdtfDownloadRequest request;
  request.requestedMode = "Standard";
  request.requestedFootprint = 25;
  auto match = ResolveAutomaticMode(profile, request, 25);
  assert(match.mode == "Standard" && match.evidence == ModeEvidence::ImportedName);
  request.requestedMode = " sTaNdArD ";
  assert(ResolveAutomaticMode(profile, request).mode == "Standard");
  request.requestedMode = "DMX Mode";
  match = ResolveAutomaticMode(profile, request, 14);
  assert(match.mode == "Extended" && match.evidence == ModeEvidence::OriginalFootprint);
  request.requestedFootprint = 16;
  assert(ResolveAutomaticMode(profile, request, 25).mode.empty());
  request.requestedMode = "Standard professional";
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  request.requestedMode = "DMX Mode";
  request.requestedFootprint = 0;
  match = ResolveAutomaticMode(profile, request, 25);
  assert(match.mode == "Extended" && match.evidence == ModeEvidence::PatchSpacing);
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  profile.modes.push_back({"Extended alternate",25});
  assert(ResolveAutomaticMode(profile, request, 25).mode.empty());
  request.requestedFootprint = 25;
  assert(ResolveAutomaticMode(profile, request, 14).mode.empty());
  request.requestedMode = "Extended";
  assert(ResolveAutomaticMode(profile, request).mode == "Extended");
  request.importedModes = {"Standard", "Extended"};
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  request.importedModes = {"Standard", "Standard"};
  assert(ResolveAutomaticMode(profile, request).mode == "Standard");
  request.importedModes.clear();
  profile.modes = {{"Mode-1",14}, {"Mode 1",25}};
  request.requestedMode = "mode_1";
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  request.requestedMode = "Mode-1";
  assert(ResolveAutomaticMode(profile, request).mode == "Mode-1");
  profile.modes = {{"Default", 1}};
  request.requestedMode = "1 Channel";
  request.requestedFootprint = 0;
  assert(ResolveAutomaticMode(profile, request).evidence == ModeEvidence::ChannelDescription);
  request.requestedFootprint = 2;
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  request.requestedFootprint = 0;
  profile.modes.push_back({"Other", 1});
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  profile.modes = {{"Mode 1 - Dimmer 8bit", 1}, {"Mode 5 - Full - RGB", 22}};
  request.requestedMode = "Full RGB";
  assert(ResolveAutomaticMode(profile, request, 1).mode == "Mode 5 - Full - RGB");
  request.patchCapacity = 1;
  assert(ResolveAutomaticMode(profile, request, 1).mode == "Mode 5 - Full - RGB");
  profile.manufacturer = request.manufacturer = "Robert Juliat";
  profile.model = "Sully";
  request.authoritativeFixtureNames = {"Sully"};
  assert(AutomaticProfileCompatible(profile, request, "Mode 5 - Full - RGB"));
  request.patchCapacity = -1;
  assert(ResolveAutomaticMode(profile, request, 1).mode.empty());
  request.patchCapacity = 22;
  profile.modes.back().unsupportedBreaks = true;
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  profile.modes = {{"Only", 3}};
  request.requestedMode.clear();
  assert(ResolveAutomaticMode(profile, request, 1).mode == "Only");
  request.policy.infer = false;
  assert(ResolveAutomaticMode(profile, request).mode.empty());
  profile.usable = false;
  assert(ResolveAutomaticMode(profile, request).mode.empty());
}

int main() {
  AutomaticModes();
  wxInitializer initialize;
  assert(initialize.IsOk());
  runtime_storage::TemporaryWorkspace workspace("gdtf-resolution-test");
  const auto source = workspace.Path() / "original.gdtf";
  const std::string xml = R"(<GDTF DataVersion="1.2"><FixtureType Name="MAC Aura XB" ShortName="Aura XB"
      Manufacturer="Martin" FixtureTypeID="00000000-0000-4000-8000-000000000001">
      <DMXModes><DMXMode Name="Standard"><DMXChannels>
      <DMXChannel Offset="1,2" Geometry="Head"/>
      </DMXChannels></DMXMode><DMXMode Name="Extended"/></DMXModes>
      </FixtureType></GDTF>)";
  std::string diagnostic;
  assert(tests::archive::WriteStoredZipWithRawNames(source, {{"description.xml",xml}}, diagnostic));
  const auto originalBytes = tests::archive::ReadBinaryFile(source.string());
  auto profile = ReadProfile(source);
  assert(profile.usable && profile.manufacturer == "Martin" && profile.model == "MAC Aura XB");
  assert(profile.shortName == "Aura XB");
  assert(profile.modes.size() == 2 && profile.modes.front().footprint == 2);
  assert(HasMode(profile, "Standard") && !HasMode(profile, "standard"));
  fs::create_directory(workspace.Path() / "scene");
  assert(CopyIntoScene(source, {}, diagnostic).empty());
  const auto destination = CopyIntoScene(source, workspace.Path() / "scene", diagnostic);
  assert(!destination.empty() && destination != source);
  assert(SameProfileBytes(source, destination));
  assert(!SameProfileBytes(source, workspace.Path() / "missing.gdtf"));
  const auto different = workspace.Path() / "different.gdtf";
  assert(tests::archive::WriteStoredZipWithRawNames(different,
      {{"description.xml", xml + "<!-- Different package, same FixtureTypeID -->"}}, diagnostic));
  assert(!SameProfileBytes(source, different));
  const auto left = workspace.Path() / "left.bin", right = workspace.Path() / "right.bin";
  std::string payload(131072, 'a');
  { std::ofstream out(left, std::ios::binary); out << payload; }
  payload.back() = 'b';
  { std::ofstream out(right, std::ios::binary); out << payload; }
  assert(!SameProfileBytes(left, right));
  assert(tests::archive::ReadBinaryFile(destination.string()) == originalBytes);
  assert(tests::archive::ReadBinaryFile(source.string()) == originalBytes);
  auto request = mvr::gdtf_import_matching::BuildDownloadRequest(
      "Instance", "Martin Mac Aura XB", "Standard", "Custom", 2);
  assert(AutomaticProfileCompatible(profile, request, "Standard"));
  assert(!AutomaticProfileCompatible(profile, request, "Extended"));
  request.manufacturer = "Other";
  assert(!AutomaticProfileCompatible(profile, request, "Standard"));
  request.manufacturer = "Martin Professional";
  assert(AutomaticProfileCompatible(profile, request, "Standard"));
  request.authoritativeFixtureNames = {"MAC Aura"};
  assert(!AutomaticProfileCompatible(profile, request, "Standard"));

  int checks = 0;
  assert(!ReadProfile(source, [&] { return ++checks >= 2; }).usable);
  assert(checks >= 2 && ReadProfile(source).usable);
  assert(!SameProfileBytes(source, source, [] { return true; }));
  assert(!ReadProfile(workspace.Path() / "missing.gdtf").usable);
  const auto broken = workspace.Path() / "broken.gdtf";
  std::ofstream(broken) << "not a ZIP";
  assert(!ReadProfile(broken).usable && !ReadProfile(broken).diagnostics.empty());
  const auto malformed = workspace.Path() / "malformed.gdtf";
  assert(tests::archive::WriteStoredZipWithRawNames(malformed,
      {{"description.xml", "<GDTF><FixtureType"}}, diagnostic));
  assert(!ReadProfile(malformed).usable);
  const auto noModes = workspace.Path() / "no-modes.gdtf";
  assert(tests::archive::WriteStoredZipWithRawNames(noModes,
      {{"description.xml", "<GDTF><FixtureType Name='Missing modes'/></GDTF>"}}, diagnostic));
  assert(!ReadProfile(noModes).usable);
  const auto duplicate = workspace.Path() / "duplicate-mode.gdtf";
  assert(tests::archive::WriteStoredZipWithRawNames(duplicate,
      {{"description.xml", "<GDTF><FixtureType Name='Duplicate'><DMXModes>"
       "<DMXMode Name='Same'/><DMXMode Name='Same'/></DMXModes></FixtureType></GDTF>"}}, diagnostic));
  assert(!ReadProfile(duplicate).usable);
  std::ofstream(workspace.Path() / "not-a-directory") << "file";
  assert(CopyIntoScene(source, workspace.Path() / "not-a-directory", diagnostic).empty());
  assert(!diagnostic.empty());
  fs::create_directory(workspace.Path() / "linked-scene");
  fs::create_directory(workspace.Path() / "outside");
  std::error_code linkError;
  fs::create_directory_symlink(workspace.Path() / "outside",
      workspace.Path() / "linked-scene/resolved-gdtf", linkError);
  if (!linkError) {
    assert(CopyIntoScene(source, workspace.Path() / "linked-scene", diagnostic).empty());
    assert(fs::is_empty(workspace.Path() / "outside"));
  }
}
