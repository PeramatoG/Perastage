#include "live_catalog_services.h"

#include "apppaths.h"
#include "command/profile_replacement.h"
#include "gdtf_archive_reader.h"
#include "configmanager.h"
#include "credentialstore.h"
#include "file_import_utils.h"
#include "filesystem_path_utils.h"
#include "fixture_share_requests.h"
#include "gdtf_download_filename.h"
#include "gdtf_download_workflow.h"
#include "gdtfdictionary.h"
#include "projectutils.h"
#include "runtime_storage.h"

#include <wx/datetime.h>

#include <chrono>

namespace {
using namespace perastage::catalog;
namespace fs = std::filesystem;
using Package = perastage::command::profiles::Package;
using Credentials = std::optional<CredentialStore::Credentials>;

std::string Failure(const GdtfShareResult &response) {
  using Code = GdtfShareResultCategory;
  switch (response.category) {
  case Code::AuthenticationRejected: return "login_required";
  case Code::Cancelled: return "cancelled";
  case Code::Timeout: return "timeout";
  default: return "share_unavailable";
  }
}

Snapshot Load(const Credentials &credentials, bool refresh, const Cancel &stop) {
  GdtfCatalogService service;
  Snapshot result;
  const auto now = wxDateTime::UNow().FormatISOCombined(' ').ToStdString();
  result.source = "cache";
  if (!refresh) {
    result.data = service.GetParsedCatalogSnapshot(stop);
  } else {
    GdtfShareClient client;
    auto refreshed = service.RefreshCatalogIfStale([&](std::string &payload) {
      auto login = client.Login(credentials->username, credentials->password, stop);
      if (!login.Succeeded()) {
        result.error = Failure(login);
        return false;
      }
      auto response = client.GetCatalog(stop);
      if (response.category == GdtfShareResultCategory::AuthenticationRejected && !stop()) {
        login = client.Login(credentials->username, credentials->password, stop);
        response = login.Succeeded() ? client.GetCatalog(stop) : std::move(login);
      }
      if (!response.Succeeded()) {
        result.error = Failure(response);
        return false;
      }
      payload = std::move(response.payload);
      return true;
    }, now, 0, stop);
    if (!refreshed.metrics.refreshSucceeded || !refreshed.failureMessage.empty() ||
        !refreshed.snapshot || !refreshed.parsedCatalog) {
      if (result.error.empty()) result.error = stop() ? "cancelled" : "refresh_failed";
      result.state = "unavailable";
      return result;
    }
    result.source = "online";
    result.data.emplace(GdtfParsedCatalogSnapshot{std::move(*refreshed.snapshot),
                                                 std::move(*refreshed.parsedCatalog)});
  }
  if (!result.data) {
    std::error_code error;
    const bool present = fs::exists(AppPaths::GetGdtfCatalogCachePath(), error);
    result.state = present || error ? "unavailable" : "no_cache";
    result.source = "none";
    return result;
  }
  result.age = service.CacheAgeSeconds(result.data->snapshot, now);
  result.state = service.IsCatalogStale(result.data->snapshot, now) ? "stale" : "fresh";
  return result;
}

std::string Download(const CredentialStore::Credentials &credentials, const fs::path &root,
                     const std::string &rid, Asset &asset, Package &published, const Cancel &stop) {
  runtime_storage::TemporaryWorkspace workspace("live-share");
  if (!workspace.IsValid() || root.empty()) return "storage_unavailable";
  const auto path = workspace.Path() / "profile.gdtf";
  GdtfShareClient client;
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::minutes(3);
  const Cancel networkStop = [&] { return stop() || Clock::now() >= deadline; };
  auto login = [&] { return client.Login(credentials.username, credentials.password, networkStop); };
  const auto authenticated = login();
  if (!authenticated.Succeeded()) return Failure(authenticated);
  const auto response = gdtf_download_workflow::DownloadWithExpiredSessionRetry(
      client, rid, PathUtils::PathToUtf8(path), [&] { return login().Succeeded(); }, {}, networkStop);
  if (networkStop()) return stop() ? "cancelled" : "timeout";
  if (!response.Succeeded()) return Failure(response);
  asset.profile = gdtf_resolution::ReadProfile(path, stop);
  if (stop()) return "cancelled";
  if (!asset.profile.usable) return "invalid_package";
  const auto hash = FileImportUtils::ComputeFileSha256(path);
  if (!hash) return "storage_unavailable";
  // Keep the response bounded before publication, including JSON escaping.
  std::size_t metadata = asset.profile.fixtureTypeId.size() + asset.profile.model.size() +
                         asset.profile.manufacturer.size();
  for (const auto &mode : asset.profile.modes) metadata += mode.name.size() + 100;
  if (metadata > 128 * 1024) return "response_too_large";
  asset.id = *hash;
  asset.folder = "share-" + rid + "-" + hash->substr(0, 16);
  const auto folder = root / asset.folder;
  const auto filename = gdtf_download_filename::ChooseDestination(
      workspace.Path() / "names", asset.profile.manufacturer, asset.profile.model, rid,
      response.originalFilename).filename();
  asset.filename = PathUtils::PathToUtf8(filename);
  if (stop()) return "cancelled";

  // Pin a separate validated copy. Library maintenance must never invalidate
  // a scene, Undo snapshot or an in-flight replacement preview.
  Package package;
  const auto archive = gdtf::ReadGdtfArchive(path, stop);
  if (!archive.Success()) return stop() ? "cancelled" : "invalid_package";
  package.description = gdtf::ReadGdtfDescription(archive.descriptionXml);
  if (!package.description.Success()) return "invalid_package";
  package.modes = std::make_shared<gdtf::GdtfModeChannelDocument>(
      gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml));
  package.wires = fixture_network::ReadWireNames(path);
  runtime_storage::TemporaryWorkspace pinned("live-profile");
  if (!pinned.IsValid()) return "storage_unavailable";
  const auto copy = pinned.Path() / filename;
  std::error_code copyError;
  if (!fs::copy_file(path, copy, copyError)) return "storage_unavailable";
  package.lease = pinned.TransferToSceneLease();
  if (!package.lease) return "storage_unavailable";
  package.path = PathUtils::PathToUtf8(copy);
  package.filename = asset.filename;
  package.rid = rid;
  package.digest = *hash;
  package.verify = [copy, expected = *hash] {
    std::error_code error;
    return fs::is_regular_file(fs::symlink_status(copy, error)) &&
           FileImportUtils::ComputeFileSha256(copy) == expected;
  };
  if (stop()) return "cancelled";

  // The shared publisher permits overwrite. Use it only inside a newly
  // reserved directory. An existing asset must match the validated bytes.
  const auto destination = folder / filename;
  std::error_code ec;
  if (!fs::create_directory(folder, ec)) {
    if (ec || !fs::is_directory(fs::symlink_status(folder, ec)) ||
        !fs::is_regular_file(fs::symlink_status(destination, ec)) ||
        !gdtf_resolution::SameProfileBytes(path, destination, stop))
      return stop() ? "cancelled" : "asset_conflict";
  } else {
    std::string message;
    if (!PublishStagedGdtf(path, destination, message)) {
      fs::remove(folder, ec);
      return "publication_failed";
    }
  }
  published = std::move(package);
  return {};
}

void PrepareRank(Input &input, const Request &request, ConfigManager &config) {
  const auto &scene = static_cast<const ConfigManager &>(config).GetScene();
  auto policy = matcher::ReadPolicy(config);
  mvr::SceneReadGdtfConflict row;
  if (!request.fixtureUuid.empty()) {
    if (!scene.fixtures.contains(request.fixtureUuid)) {
      input.error = "fixture_not_found";
      return;
    }
    row = mvr::BuildFixtureShareRequests(scene, {request.fixtureUuid}).rows.at(0);
  } else {
    row.fixtureName = request.filter.fixture;
    row.type = row.fixtureName;
    row.modeName = request.mode;
    row.manufacturer = request.filter.manufacturer;
    row.footprint = request.footprint;
  }
  const auto file = GdtfDictionary::GetActiveDictionaryFilePath();
  input.prepareRank = [file, row, policy, leases = scene.runtimeResourceLeases](
      Input &job, const Cancel &stop) mutable {
    // The resource leases pin imported files across project switches.
    (void)leases;
    auto entry = GdtfDictionary::LookupReadOnly(file, row.fixtureName);
    if (entry && !entry->path.empty()) job.dictionaryMode = entry->mode;
    if (!row.mvrPath.empty() && !stop()) {
      const auto profile = gdtf_resolution::ReadProfile(PathUtils::PathFromUtf8(row.mvrPath), stop);
      if (profile.usable) {
        row.manufacturer = profile.manufacturer;
        row.fixtureName = profile.model;
        row.fixtureTypeId = profile.fixtureTypeId;
        for (const auto &mode : profile.modes)
          if (mode.name == row.modeName && !mode.unsupportedBreaks) row.footprint = mode.footprint;
      }
    }
    job.evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
        {row.type, row.fixtureName, row.requestedFixtureName, row.manufacturer,
         row.fixtureTypeId, row.modeName, row.footprint});
    job.evidence.patchCapacity = row.patchCapacity;
    job.evidence.policy = policy;
  };
}
} // namespace

perastage::catalog::Input PrepareLiveCatalog(ConfigManager &config, const Request &request,
                                              std::shared_ptr<Package> &replacement) {
  Input input;
  if (request.operation == kRank) PrepareRank(input, request, config);
  Credentials credentials;
  if (request.operation == kRefresh || request.operation == kDownload) {
    credentials = CredentialStore::Load();
    if (!credentials || credentials->username.empty() || credentials->password.empty()) {
      input.error = "login_required";
      return input;
    }
  }
  if (request.operation == kDownload) {
    const auto root = PathUtils::PathFromUtf8(ProjectUtils::GetWritableLibraryPath("fixtures"));
    if (!replacement) replacement = std::make_shared<Package>();
    input.download = [root, auth = *credentials, replacement](const auto &rid, auto &asset, const auto &stop) {
      return Download(auth, root, rid, asset, *replacement, stop);
    };
  }
  input.load = [credentials](bool refresh, const Cancel &stop) { return Load(credentials, refresh, stop); };
  return input;
}
