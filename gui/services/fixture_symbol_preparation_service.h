#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <wx/string.h>

#include "symbols/FixtureSymbolDiagnostics.h"
#include "symbols/Symbol2D.h"
#include "symbols/Symbol2DImageBuilder.h"
#include "symbols/fixture_symbol_preparation_coordinator.h"
#include "symbols/fixture_symbol_resource_revision.h"
#include "services/fixture_symbol_processing_worker.h"
#include "services/fixture_symbol_preparation_notifications.h"
#include "tools/fixture_geometry_bounds.h"

class MainWindow;
class wxIdleEvent;

namespace gui {

class FixtureSymbolPreparationService {
public:
  explicit FixtureSymbolPreparationService(MainWindow &window);
  ~FixtureSymbolPreparationService();

  void BeginProjectEpoch(bool scheduleScan);
  void ScheduleScan();
  void Request(const std::string &effectiveGdtfPath,
               const std::string &exactGdtfMode,
               symbols::FixtureSymbolPreparationPriority priority =
                   symbols::FixtureSymbolPreparationPriority::Automatic);
  void PromoteManualFixture(const std::string &fixtureUuid);
  void CompleteManualFixture(const std::string &fixtureUuid, bool applied);

private:
  friend struct FixtureSymbolPreparationServiceTestAccess;
  enum class WorkStage { Capturing, Processing, Publishing, Finalizing };

  struct WorkContext {
    std::string fixtureUuid;
    std::string displayLabel;
    std::string sourceFingerprint;
    std::string sourceSpec;
    std::string sceneBasePath;
    symbol_cache::GdtfFileRevision sourceRevision;
    std::vector<symbols::RenderedSymbolImage> renders;
    std::vector<symbols::Symbol2D> processedSymbols;
    tools::FixtureGeometryBounds bounds;
    WorkStage stage = WorkStage::Capturing;
    bool processingSubmitted = false;
    std::uint64_t requestId = 0;
  };

  void ScanCurrentProject();
  void ScheduleNextStep();
  void OnIdle(wxIdleEvent &event);
  void RunNextStep();
  void EnqueueRequest(const symbols::FixtureSymbolPreparationKey &key);
  bool HasCurrentBinding(const symbols::FixtureSymbolPreparationKey &key,
                         const WorkContext &work) const;
  void FailCurrent(const std::string &diagnostic);
  void UpdateStatus();
  std::string
  FindFixtureUuid(const symbols::FixtureSymbolPreparationKey &key);
  bool IsWorkIdentityCurrent(
      const symbols::FixtureSymbolPreparationKey &key,
      const WorkContext &work) const;

  MainWindow &window_;
  symbols::FixtureSymbolPreparationCoordinator coordinator_;
  std::shared_ptr<FixtureSymbolPreparationNotifications> notifications_;
  FixtureSymbolProcessingWorker processingWorker_;
  std::uint64_t nextRequestId_ = 0;
  bool workerPending_ = false;
  bool workerReady_ = false;
  std::optional<FixtureSymbolProcessingResult> processingResult_;
  std::unordered_map<symbols::FixtureSymbolPreparationKey, std::string,
                     symbols::FixtureSymbolPreparationKeyHash> fixtureHints_;
  std::unordered_map<symbols::FixtureSymbolPreparationKey, WorkContext,
                     symbols::FixtureSymbolPreparationKeyHash>
      work_;
  std::unordered_map<std::string, symbols::FixtureSymbolPreparationKey>
      manualWork_;
  std::unordered_map<symbols::FixtureSymbolPreparationKey,
                     symbols::FixtureSymbolPreparationPriority,
                     symbols::FixtureSymbolPreparationKeyHash> deferredRequests_;
  std::unordered_set<symbols::FixtureSymbolPreparationKey,
                     symbols::FixtureSymbolPreparationKeyHash>
      fallbackDiagnostics_;
  std::shared_ptr<int> lifetime_ = std::make_shared<int>(0);
  std::uint64_t epoch_ = 0;
  bool stepScheduled_ = false;
  bool scanScheduled_ = false;
  wxString lastStatusText_;
  std::optional<symbols::FixtureSymbolPreparationKey> currentKey_;
  std::deque<std::string> scanFixtureUuids_;
  void PublishAutomaticSymbol(const std::string &fixtureUuid);
  std::unordered_set<std::string> pendingLayoutFixtures_;
  bool pendingPlaceholderRefresh_ = false;
  std::unordered_map<std::string, std::string> scanPaths_;
  std::unordered_set<symbols::FixtureSymbolPreparationKey,
                     symbols::FixtureSymbolPreparationKeyHash>
      scanKeys_;
};

} // namespace gui
