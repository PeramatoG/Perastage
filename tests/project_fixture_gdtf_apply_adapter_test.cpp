#include "gdtf/editor/project_fixture_gdtf_apply_adapter.h"

#include "filesystem_path_utils.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace {

// Creates a minimal fixture record for adapter tests.
Fixture MakeFixture(std::string uuid, std::string type, std::string source) {
  Fixture fixture;
  fixture.uuid = std::move(uuid);
  fixture.typeName = std::move(type);
  fixture.gdtfSpec = std::move(source);
  fixture.gdtfMode = "Mode A";
  fixture.weightKg = 10.0f;
  fixture.SetSourcePlanningPower(100.0f);
  fixture.positionName = fixture.uuid == "a" ? "Front" : "Back";
  return fixture;
}

// Creates adapter services with deterministic test behavior.
gdtf::ProjectFixtureGdtfApplyServices MakeServices(bool failDerivative = false,
                                                   bool failWrite = false,
                                                   bool failPublish = false) {
  gdtf::ProjectFixtureGdtfApplyServices services;
  services.checkWriteTargets = [](std::span<const std::string>) {
    return std::optional<std::string>{};
  };
  services.canWritePlanningPower = [](const auto &) { return true; };
  services.readPlanningPower = [](const auto &) { return std::optional<float>{380.125f}; };
  services.modeExists = [](const std::filesystem::path &, const std::string &mode) {
    return mode == "Mode A" || mode == "Mode B";
  };
  services.channelCount = [](const std::filesystem::path &, const std::string &mode) {
    return mode == "Mode B" ? 12 : 8;
  };
  services.prepareDerivative = [failDerivative](const std::filesystem::path &source,
                                               const std::string &fixtureType,
                                               const std::string &,
                                               fixture_gdtf::PreparedDerivative &prepared,
                                               std::string &diagnostic) {
    assert(!fixtureType.empty());
    if (failDerivative) {
      diagnostic = "Derivative failed.";
      return false;
    }
    prepared.workingPath = source.parent_path() / "derived.gdtf.working.1";
    prepared.publishedPath = source.parent_path() / "derived.gdtf";
    prepared.publishedReference = "derived.gdtf";
    std::ofstream(prepared.workingPath).put('d');
    return true;
  };
  services.publishDerivative = [failPublish](
      const fixture_gdtf::PreparedDerivative &prepared,
      std::string &diagnostic) {
    if (failPublish) {
      diagnostic = "Incomplete derivatives cannot be published canonically.";
      return false;
    }
    std::error_code ec;
    std::filesystem::rename(prepared.workingPath, prepared.publishedPath, ec);
    return !ec;
  };
  services.discardDerivative = [](const fixture_gdtf::PreparedDerivative &prepared) {
    std::error_code ec;
    std::filesystem::remove(prepared.workingPath, ec);
  };
  services.writeDocumentMutation = [failWrite](const std::filesystem::path &,
                                            const gdtf::GdtfApplyRequest &,
                                            std::string &diagnostic) {
    if (failWrite) {
      diagnostic = "Document write failed.";
      return false;
    }
    return true;
  };
  return services;
}

// Creates a temporary GDTF file path for filesystem preflight.
std::filesystem::path MakeTempGdtf() {
  auto dir = std::filesystem::temp_directory_path() / "perastage-apply-adapter-ü";
  std::filesystem::create_directories(dir);
  auto path = dir / "source.gdtf";
  std::ofstream(path).put('x');
  return path;
}

} // namespace

// Exercises no-op, context, mutation, propagation, failure, and stable UUID behavior.
int main() {
  const auto source = MakeTempGdtf();
  std::unordered_map<std::string, Fixture> fixtures;
  fixtures.emplace("b", MakeFixture("b", "Other", "other.gdtf"));
  fixtures.emplace("a", MakeFixture("a", "Type", "source.gdtf"));

  gdtf::GdtfApplyRequest request;
  request.contextKind = gdtf::GdtfEditorContextKind::ProjectFixture;
  request.stableHostId = "a";
  request.sourcePath = source;
  request.sourceKind = gdtf::GdtfSourceKind::PerastageGeneratedDerivative;
  request.writePolicy = gdtf::GdtfWritePolicy::CreateDerivativeBeforeMutation;
  request.values.fixtureTypeName = "Type";
  request.values.modeName = "Mode A";
  request.values.sourceFileReference = "source.gdtf";
  request.values.weightKg = 10.0f;
  request.values.powerConsumptionW = 100.0f;

  gdtf::ProjectFixtureGdtfApplyAdapter adapter(MakeServices());
  auto result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(result.common.success);
  assert(!result.common.projectDirtyStateMustBeUpdated);

  fixtures["a"].package = {"source.gdtf", "Acme Beam.gdtf", "share", "123"};
  request.changedContextFields.insert(gdtf::GdtfFieldId::ModeName);
  request.values.modeName = "Mode B";
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(result.common.success);
  assert(fixtures["a"].gdtfMode == "Mode A");
  assert(result.updatedFixtures.at("a").gdtfMode == "Mode B");
  assert(result.updatedFixtures.at("a").ModelFileName() == "Acme Beam.gdtf");
  assert(result.updatedFixtures.at("a").package.revisionId == "123");
  fixtures["a"] = result.updatedFixtures.at("a");
  assert(fixtures["b"].gdtfMode == "Mode A");
  assert(result.derivedChannelCount == 12);

  request.values.modeName = "Missing";
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(!result.common.success);
  assert(fixtures["a"].gdtfMode == "Mode B");

  fixtures["b"].typeName = "Alias";
  fixtures["b"].gdtfSpec = PathUtils::PathToUtf8(source);
  fixtures["b"].SetSourcePlanningPower(100);
  fixtures["b"].visualColorHex = "#123456";
  fixtures["b"].mvrFixtureColorHex = "#FF00FF";
  fixtures["c"] = MakeFixture("c", "Type", "unrelated/source.gdtf");
  request.values.modeName = "Mode B";
  request.changedDocumentFields.insert(gdtf::GdtfFieldId::Weight);
  request.values.weightKg = 12.0f;
  request.changedDocumentFields.insert(gdtf::GdtfFieldId::FixtureTypeDescription);
  request.values.fixtureTypeDescription = "Verified input";
  request.changedDocumentFields.insert(gdtf::GdtfFieldId::PowerConsumption);
  request.values.powerConsumptionW = 380.125f;
  auto protectedServices = MakeServices();
  protectedServices.checkWriteTargets = [](std::span<const std::string> uuids)
      -> std::optional<std::string> {
    if (std::ranges::find(uuids, "b") != uuids.end())
      return "Fixture b is protected.";
    return std::nullopt;
  };
  unsigned writes = 0;
  protectedServices.writeDocumentMutation = [&](const auto &, const auto &, auto &) {
    ++writes;
    return true;
  };
  gdtf::ProjectFixtureGdtfApplyAdapter protectedAdapter(std::move(protectedServices));
  const auto denied = protectedAdapter.Apply({request, &fixtures, source.parent_path()});
  assert(!denied.common.success && denied.updatedFixtures.empty() && writes == 0);
  assert(fixtures.at("a").weightKg == 10.0f && fixtures.at("b").weightKg == 10.0f);

  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(result.common.success);
  assert(std::fabs(fixtures["a"].weightKg - 10.0f) < 0.001f);
  assert(std::fabs(result.updatedFixtures.at("a").weightKg - 12.0f) < 0.001f);
  assert(std::fabs(result.updatedFixtures.at("b").weightKg - 12.0f) < 0.001f);
  assert(result.updatedFixtures.size() == 2 && !result.updatedFixtures.contains("c"));
  assert(result.updatedFixtures.at("b").typeName == "Alias");
  assert(result.updatedFixtures.at("b").gdtfMode == "Mode A");
  assert(result.updatedFixtures.at("b").InputPowerW() == 380.125f);
  assert(result.updatedFixtures.at("a").InputPowerW() == 380.125f);
  assert(fixtures.at("b").InputPowerW() == 100);
  assert(result.updatedFixtures.at("b").visualColorHex == "#123456");
  assert(result.updatedFixtures.at("b").mvrFixtureColorHex == "#FF00FF");
  assert(std::ifstream(source).get() == 'x');
  std::filesystem::remove(source.parent_path() / "derived.gdtf");
  assert(result.changedWeightPositionNames.count("Front") == 1);
  assert(result.changedWeightPositionNames.count("Back") == 1);

  gdtf::ProjectFixtureGdtfApplyInput stale{request, &fixtures, source.parent_path()};
  stale.preview = adapter.Plan(stale);
  stale.stillCurrent = [] { return false; };
  assert(!adapter.Apply(stale).common.success);
  assert(!std::filesystem::exists(source.parent_path() / "derived.gdtf.working.1"));
  assert(!std::filesystem::exists(source.parent_path() / "derived.gdtf"));
  stale.stillCurrent = {};
  fixtures["b"].gdtfSpec = "other.gdtf";
  assert(!adapter.Apply(stale).common.success);
  fixtures["b"].gdtfSpec = PathUtils::PathToUtf8(source);
  stale.request.changedContextFields.insert(gdtf::GdtfFieldId::SourceFileReference);
  assert(!adapter.Apply(stale).common.success);
  gdtf::ProjectFixtureGdtfApplyInput resolve{request, &fixtures, source.parent_path()};
  resolve.preview = adapter.Plan(resolve);
  request.values.weightKg = -1.0f;
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(!result.common.success);

  request.values.weightKg = 14.0f;
  fixtures["b"].gdtfMode = "Missing";
  assert(!adapter.Apply({request, &fixtures, source.parent_path()}).common.success);
  fixtures["b"].gdtfMode = "Mode A";
  fixtures["c"].gdtfSpec = "derived.gdtf";
  assert(!adapter.Apply({request, &fixtures, source.parent_path()}).common.success);
  fixtures["c"].gdtfSpec = "other.gdtf";
  request.createFixtureVariant = true;
  request.writePolicy = gdtf::GdtfWritePolicy::CreateDerivativeBeforeMutation;
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(result.common.success);
  assert(result.common.derivativeCreated);
  assert(result.updatedFixtures.size() == 1 && result.updatedFixtures.contains("a"));
  std::filesystem::remove(source.parent_path() / "derived.gdtf");
  assert(result.updatedFixtures.at("a").InputPowerW() == 380.125f);
  assert(fixtures.at("b").InputPowerW() == 100);
  assert(result.updatedFixtures.at("a").package.source == "perastage");
  assert(result.updatedFixtures.at("a").package.revisionId.empty());
  assert(result.updatedFixtures.at("a").ModelFileName().find("derived.gdtf") != std::string::npos);
  assert(fixtures["a"].gdtfSpec.find("derived.gdtf") == std::string::npos);
  assert(result.updatedFixtures.at("a").gdtfSpec.find("derived.gdtf") != std::string::npos);
  assert(result.updatedFixtures.at("a").gdtfSpec.find(".working") ==
         std::string::npos);

  const std::string referenceBeforeFailedPublication = fixtures["a"].gdtfSpec;
  gdtf::ProjectFixtureGdtfApplyAdapter publishFailing(
      MakeServices(false, false, true));
  result = publishFailing.Apply({request, &fixtures, source.parent_path()});
  assert(!result.common.success);
  assert(fixtures["a"].gdtfSpec == referenceBeforeFailedPublication);
  assert(result.updatedFixtures.empty());
  assert(!std::filesystem::exists(source.parent_path() /
                                  "derived.gdtf.working.1"));

  request.stableHostId = "missing";
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(!result.common.success);

  request.stableHostId = "a";
  gdtf::ProjectFixtureGdtfApplyAdapter failing(MakeServices(false, true));
  result = failing.Apply({request, &fixtures, source.parent_path()});
  assert(!result.common.success);
  assert(!result.externalFileCreatedOrModified);
  assert(fixtures["a"].gdtfSpec.find(".working") == std::string::npos);
  assert(fixtures.at("a").InputPowerW() == 100);
  auto unsafe = MakeServices();
  unsafe.canWritePlanningPower = [](const auto &) { return false; };
  assert(!gdtf::ProjectFixtureGdtfApplyAdapter(unsafe).Apply(resolve).common.success);
  auto mismatch = MakeServices();
  mismatch.readPlanningPower = [](const auto &) { return std::optional<float>{381}; };
  result = gdtf::ProjectFixtureGdtfApplyAdapter(mismatch).Apply(resolve);
  assert(!result.common.success && result.updatedFixtures.empty());
  assert(!std::filesystem::exists(source.parent_path() / "derived.gdtf.working.1"));
  request.changedDocumentFields.clear();
  request.changedContextFields = {gdtf::GdtfFieldId::PowerConsumption};
  assert(!adapter.Apply({request, &fixtures, source.parent_path()}).common.success);
  request.changedContextFields = {gdtf::GdtfFieldId::SourceFileReference};
  request.values.sourceFileReference = PathUtils::PathToUtf8(source);
  result = adapter.Apply({request, &fixtures, source.parent_path()});
  assert(result.common.success && result.updatedFixtures.at("a").InputPowerW() == 380.125f);
  gdtf::ProjectFixtureGdtfApplyAdapter missingAccess({});
  assert(!missingAccess.Apply({request, &fixtures, source.parent_path()}).common.success);
  return 0;
}
