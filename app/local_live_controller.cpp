#include "local_live_controller.h"
#include "live_catalog_services.h"
#include "live/authorization.h"
#include "apppaths.h"
#include "organization/scene_access_persistence.h"
#include "projectutils.h"
#include "uuidutils.h"
#include <cstdlib>

#include "active_project_command_context.h"
#include "configmanager.h"
#include "live/live_request_executor.h"
#include "live/live_profile_replacement.h"
#include "command/profile_replacement.h"
#include "file_import_utils.h"
#include "local_ipc/local_ipc_contract.h"
#include "mainwindow.h"
#include "fixtures/fixture_gdtf_resolution.h"
#include "filesystem_path_utils.h"
#include "gdtf_archive_reader.h"

#include "local_ipc/dispatch_gate.h"

#include <chrono>
#include <future>
#include <wx/app.h>

namespace {
// Snapshot configured roots without invoking library bootstrap or dictionary repair.
std::vector<perastage::live::Library> Libraries(const ConfigManager &config,
                                               const std::string &kind) {
  namespace fs = std::filesystem;
  std::vector<perastage::live::Library> roots;
  auto folder = kind == "fixture" ? "fixtures" : "trusses";
  auto file = kind == "fixture" ? "gdtf_dictionary.json" : "truss_dictionary.json";
  const auto active = config.GetValue(std::string(folder) + "_dictionary_active_path");
  auto user = AppPaths::GetUserDataDir() / "library" / folder;
  if (auto *env = std::getenv("PERASTAGE_LIBRARY_PATH"); env && *env)
    user = PathUtils::PathFromUtf8(env) / folder;
  auto dict = active && !active->empty() ? PathUtils::PathFromUtf8(*active) : user / file;
  roots.push_back({user, "library", dict.parent_path() == user ? dict : fs::path{}});
  auto installed = ProjectUtils::GetBaseLibraryPath(folder);
  if (!installed.empty() && installed != user)
    roots.push_back({installed, "installed", installed / file});
  if (!dict.empty() && dict.extension() == ".json" && dict.parent_path() != user && dict.parent_path() != installed)
    roots.push_back({dict.parent_path(), "dictionary", dict});
  return roots;
}
} // namespace

struct LocalLiveController::DispatchState {
  perastage::local_ipc::DispatchGate gate;
  LocalLiveController *owner = nullptr;
};

// Retains the application refresh owner used by live mutations.
LocalLiveController::LocalLiveController(MainWindow &window, local_access::Session &access)
    : window_(&window), config_(ConfigManager::Get()), access_(access),
      dispatchState_(std::make_shared<DispatchState>()) {
  dispatchState_->owner = this;
}

// Stops the endpoint before destroying its application callback.
LocalLiveController::~LocalLiveController() { Stop(); }

// Starts the local live endpoint on the fixed application port.
bool LocalLiveController::Start(std::string &error) {
  return server_.Start(
      perastage::local_ipc::kDefaultPort,
      [this](const std::string &request) {
        return DispatchOnMainThread(request);
      },
      error);
}

bool LocalLiveController::HandlingRequest() const { return dispatchState_->gate.Busy(); }

// Stops the endpoint before application services are torn down.
void LocalLiveController::Stop() {
  if (dispatchState_) {
    dispatchState_->gate.Stop();
    dispatchState_->owner = nullptr;
  }
  Authorize({}, {});
  server_.Stop();
}

bool LocalLiveController::Authorize(const std::filesystem::path &file, local_access::Grants grants) {
  server_.Revoke();
  catalog_.Invalidate();
  replacement_.reset();
  catalogService_.reset();
  if (HandlingRequest()) return false;
  build_ = {};
  if (file.empty()) return true;
  grants_ = grants;
  epoch_ = config_.GetSceneEpoch();
  build_.session = GenerateUuid();
  return server_.Pair(file);
}

// Marshals a transport request to the GUI thread for active-project access.
std::string
LocalLiveController::DispatchOnMainThread(const std::string &wireRequest) {
  auto promise = std::make_shared<std::promise<std::string>>();
  std::future<std::string> response = promise->get_future();
  std::weak_ptr<DispatchState> weakState = dispatchState_;
  const auto generation = server_.RequestGeneration();
  wxTheApp->CallAfter([weakState, promise, wireRequest, generation]() {
    const auto state = weakState.lock();
    if (!state || state->gate.Stopping() || state->gate.Busy()) {
      promise->set_value(perastage::local_ipc::ErrorResponse({}, "stale_session", "Reconnect."));
      return;
    }
    try {
      state->gate.Run([&] {
        promise->set_value(state->owner->HandleOnMainThread(wireRequest, generation));
      });
    } catch (...) {
      promise->set_value(perastage::local_ipc::ErrorResponse(
          {}, "internal_error", "The live request could not be completed."));
    }
  });
  while (response.wait_for(std::chrono::milliseconds(25)) !=
         std::future_status::ready) {
    if (dispatchState_->gate.Stopping())
      return perastage::local_ipc::ErrorResponse(
          {}, "server_stopping", "The local live server is stopping.");
  }
  return response.get();
}

// Executes one validated request against the active project.
std::string
LocalLiveController::HandleOnMainThread(const std::string &wireRequest, uint64_t generation) {
  const auto stale = [] {
    return perastage::local_ipc::ErrorResponse({}, "stale_session", "Authorize this project again.");
  };
  if (!server_.Current(generation)) return stale();
  auto *window = window_.get();
  if (!window || window->IsBeingDeleted())
    return perastage::local_ipc::ErrorResponse(
        {}, "server_stopping", "The local live server is stopping.");
  ConfigManager &config = config_;
  perastage::local_ipc::Request request;
  std::string parseError;
  if (!perastage::local_ipc::ParseRequest(wireRequest, request, parseError)) return parseError;
  if (!perastage::live::Allowed(request, grants_))
    return perastage::local_ipc::ErrorResponse(request.requestId, "permission_denied",
        "Check edit and GDTF Share permissions in External Control or use a supported operation.");
  const auto current = [&, generation] {
    return server_.Current(generation) && epoch_ == config.GetSceneEpoch();
  };
  if (!current()) {
    access_.Revoke();
    return stale();
  }
  const bool replace = request.value == perastage::catalog::kReplacePreview ||
                       request.value == perastage::catalog::kReplaceApply;
  if (window->IsMvrImportPipelineActive())
    return perastage::local_ipc::ErrorResponse(request.requestId, "scene_busy", "Wait for import to finish.");
  if (replace && catalog_.Running())
    return perastage::local_ipc::ErrorResponse(request.requestId, "busy", "Wait for the catalog job to finish.");
  if (!replace && request.operation != "command" && request.value.starts_with("scene.gdtf.")) {
    const auto result = catalog_.Handle(request, [&](const auto &args) {
      if (!catalogService_) catalogService_ = std::make_shared<perastage::catalog::Catalog>();
      return perastage::catalog::MakeJob(catalogService_, args, PrepareLiveCatalog(config, args, replacement_));
    });
    if (current()) return result;
    catalog_.Invalidate();
    replacement_.reset();
    catalogService_.reset();
    return stale();
  }
  ActiveProjectCommandContext activeProject(config);
  activeProject.RequireAuthorization(current);
  // Scope resource snapshots to this request, including unsuccessful lookups.
  std::map<std::string, std::shared_ptr<const gdtf::GdtfModeChannelDocument>> documents;
  const auto resolve = [&](const Fixture &fixture) {
    auto [it, inserted] = documents.try_emplace(fixture.gdtfSpec);
    if (inserted && !fixture.gdtfSpec.empty()) {
      gui::fixtures::FixtureGdtfResolution resolution;
      std::string error;
      gui::fixtures::ResolveFixtureGdtfDeterministic(
          fixture, activeProject.Execution().scene, resolution, error, "DMX Patch");
      if (!resolution.selectedPath.empty()) {
        const auto archive = gdtf::ReadGdtfArchive(PathUtils::PathFromUtf8(resolution.selectedPath));
        if (archive.Success())
          it->second = std::make_shared<gdtf::GdtfModeChannelDocument>(
              gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml));
      }
    }
    return it->second;
  };
  const perastage::live::DmxContext dmx{
      resolve, config.GetRenderRevision(), config.HasScenePreview(), std::hash<std::string>{}(build_.session)};
  const auto execute = [&] {
    if (request.value.starts_with("scene.build.")) {
      namespace access = perastage::scene_access;
      const auto metadata = config.GetValue(access::kProjectAccessKey);
      if (metadata && access::DecodeProjectFlags(*metadata).status != access::MetadataStatus::Ok)
        return perastage::live::ExecutionResult{perastage::local_ipc::ErrorResponse(
            request.requestId, "invalid_access", "Project access settings cannot be verified."), {}};
      build_.revision = [this, &config] {
        const auto version = build_.session + "/" + std::to_string(config.GetSceneEpoch()) + "/" +
               std::to_string(config.GetRenderRevision()) + "/" +
               std::to_string(config.GetSceneAccessRevision());
        return FileImportUtils::ComputeBytesSha256(version.data(), version.size());
      };
      build_.busy = [this, &config, generation] {
        auto *owner = window_.get();
        return !server_.Current(generation) || epoch_ != config.GetSceneEpoch() || !owner || owner->IsBeingDeleted() ||
               owner->IsMvrImportPipelineActive() || owner->IsScenePlacementActive() ||
               config.HasScenePreview() || catalog_.Running();
      };
      build_.libraries = [&config](const auto &kind) { return Libraries(config, kind); };
      return perastage::live::BuildScene(request, activeProject.Execution(), build_,
                                         config.GetSceneAccessFlags());
    }
    if (!replace)
      return perastage::live::ExecuteRequest(wireRequest, activeProject.Execution(),
                                             activeProject.TransformPolicy(), dmx);
    // Running() synchronized with the download worker. Never retain scene
    // references or a file lookup cache across live requests.
    auto package = replacement_ ? *replacement_ : perastage::command::profiles::Package{};
    std::map<std::string, bool> matches;
    package.identical = [&](const Fixture &f) {
      auto [it, inserted] = matches.try_emplace(f.gdtfSpec, false);
      if (inserted) {
        gui::fixtures::FixtureGdtfResolution resolved;
        std::string error;
        gui::fixtures::ResolveFixtureGdtfDeterministic(
            f, activeProject.Execution().scene, resolved, error, "DMX Patch");
        it->second = !resolved.selectedPath.empty() &&
            FileImportUtils::ComputeFileSha256(PathUtils::PathFromUtf8(resolved.selectedPath)) == package.digest;
      }
      return it->second;
    };
    return perastage::live::ReplaceProfiles(request, activeProject.Execution(), dmx, &package);
  };
  const auto execution = execute();
  if (!current()) return stale();
  if (execution.fixtureDataChanged)
    window->RefreshAfterPublishedSceneUpdate(true, false);
  else
    activeProject.Publish(*window, execution.mutation);
  return execution.response;
}
