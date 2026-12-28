#pragma once

#include "local_ipc/local_ipc_transport.h"
#include "live/live_catalog_adapter.h"
#include "live/scene_build.h"

#include "local_access.h"
#include <memory>
#include <string>
#include <wx/weakref.h>

namespace perastage::command::profiles { struct Package; }
namespace perastage::catalog { class Catalog; }
class MainWindow;
class ConfigManager;

class LocalLiveController {
public:
  LocalLiveController(MainWindow &window, local_access::Session &access);
  ~LocalLiveController();

  // Starts the local live endpoint on the fixed application port.
  bool Start(std::string &error);
  // Stops the endpoint before application services are torn down.
  void Stop();
  bool HandlingRequest() const;
  bool CanRestart() { return !HandlingRequest() && !catalog_.Running(); }
  bool Authorize(const std::filesystem::path &, local_access::Grants);

private:
  struct DispatchState;

  // Marshals a transport request to the GUI thread for active-project access.
  std::string DispatchOnMainThread(const std::string &wireRequest);
  // Executes one validated request against the active project.
  std::string HandleOnMainThread(const std::string &wireRequest, uint64_t generation);
  local_access::Grants grants_;
  uint64_t epoch_{};

  wxWeakRef<MainWindow> window_;
  ConfigManager &config_;
  local_access::Session &access_;
  std::shared_ptr<DispatchState> dispatchState_;
  std::shared_ptr<perastage::command::profiles::Package> replacement_;
  std::shared_ptr<perastage::catalog::Catalog> catalogService_;
  perastage::live::BuildSession build_;
  perastage::live::CatalogEndpoint catalog_;
  perastage::local_ipc::Server server_;
};
