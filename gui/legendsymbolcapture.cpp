#include "legendsymbolcapture.h"

#include <unordered_set>

#include "preference_draft.h"
#include "configmanager.h"
#include "viewer2dpanel.h"

namespace {
class ScopedHiddenLayersClear {
public:
  explicit ScopedHiddenLayersClear(ConfigManager &cfg)
      : cfg_(cfg), previous_(cfg.GetHiddenLayers()) {
    if (!previous_.empty())
      cfg_.SetHiddenLayers({});
  }

  ~ScopedHiddenLayersClear() {
    if (!previous_.empty())
      cfg_.SetHiddenLayers(previous_);
  }

private:
  ConfigManager &cfg_;
  std::unordered_set<std::string> previous_;
};

std::shared_ptr<const SymbolDefinitionSnapshot>
CaptureLegendSymbolSnapshotWithAllLayers(Viewer2DPanel *capturePanel,
                                         bool requireTopAndFrontViews) {
  if (!capturePanel)
    return {};

  const Viewer2DView previousView = capturePanel->GetView();

  auto captureView = [&](Viewer2DView view) {
    capturePanel->SetView(view);
    capturePanel->CaptureLegendGeometryFrame();
  };

  if (requireTopAndFrontViews) {
    // Capture both required legend views explicitly. A global "has front/top"
    // check is not enough because one model may have Front while others only
    // have Top.
    captureView(Viewer2DView::Top);
    captureView(Viewer2DView::Front);
    captureView(Viewer2DView::Side);
  } else {
    // Keep a fresh snapshot even when only the current view is needed.
    captureView(previousView);
  }

  capturePanel->SetView(previousView);
  return capturePanel->GetBottomSymbolCacheSnapshot();
}
} // namespace

std::shared_ptr<const SymbolDefinitionSnapshot>
CaptureLegendSymbolSnapshot(Viewer2DPanel *capturePanel, ConfigManager &cfg,
                            bool requireTopAndFrontViews) {
  ScopedHiddenLayersClear hiddenLayersGuard(cfg);
  ScopedPreferenceDraft draft(&cfg, [](std::string_view key) {
    return key == "view_hidden_fixture_types";
  });
  const auto previous = cfg.GetHiddenFixtureTypes();
  struct RestoreTypes {
    ConfigManager &cfg;
    const std::unordered_set<std::string> &types;
    ~RestoreTypes() { if (!types.empty()) cfg.SetHiddenFixtureTypes(types); }
  } restore{cfg, previous};
  if (!previous.empty()) cfg.SetHiddenFixtureTypes({});
  return CaptureLegendSymbolSnapshotWithAllLayers(capturePanel,
                                                  requireTopAndFrontViews);
}
