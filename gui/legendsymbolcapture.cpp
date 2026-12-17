#include "legendsymbolcapture.h"
#include "legendutils.h"

#include <unordered_set>
#include <algorithm>
#include "symbols/project_fixture_symbol_runtime.h"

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
  // Legend composition reads all four project SVGs directly. An empty
  // snapshot signals that no fallback geometry capture remains pending.
  const auto &fixtures = cfg.GetScene().fixtures;
  if (!fixtures.empty() && std::all_of(fixtures.begin(), fixtures.end(),
      [&](const auto &entry) {
        const auto &fixture = entry.second;
        if (!fixture.gdtfSpec.empty()) return false;
        const auto *bundle = cfg.GetProjectFixtureSymbols().FindForFixture(fixture);
        return bundle && bundle->generatorVersion == "runtime-fixture-placeholder-1" &&
               bundle->kind == symbols::ProjectFixtureSymbolKind::GeneratedFallback &&
               !symbols::BuildProjectFixtureSymbolSource(fixture).empty();
      }))
    return std::make_shared<const SymbolDefinitionSnapshot>();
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

// Use the native unposed legend projection, scoped to one representative.
// The raster symbol generator uses a different projection and stroke policy.
std::shared_ptr<const SymbolDefinitionSnapshot> CaptureLegendFallback(
    Viewer2DPanel &panel, ConfigManager &cfg,
    const layouts::LegendResolvedItem &item, SymbolViewKind orientation) {
  auto hidden = std::make_shared<perastage::scene_access::HiddenObjects>();
  const auto &scene = cfg.GetScene();
  bool found = false;
  for (const auto &[id, fixture] : scene.fixtures) {
    if (!found && BuildFixturePersistentSymbolIdentity(fixture) == item.persistentSymbolIdentity) {
      found = true;
      continue;
    }
    hidden->Exclude(MvrNodeType::Fixture, id);
  }
  if (!found) return {};
  for (const auto &entry : scene.trusses) hidden->Exclude(MvrNodeType::Truss, entry.first);
  for (const auto &entry : scene.supports) hidden->Exclude(MvrNodeType::Support, entry.first);
  for (const auto &entry : scene.sceneObjects) hidden->Exclude(MvrNodeType::SceneObject, entry.first);
  ScopedHiddenLayersClear layers(cfg);
  ScopedPreferenceDraft draft(&cfg, [](std::string_view key) {
    return key == "view_hidden_fixture_types";
  });
  struct Restore {
    Viewer2DPanel &panel;
    ConfigManager &cfg;
    Viewer2DView previous;
    std::unordered_set<std::string> types;
    ~Restore() {
      panel.SetView(previous);
      if (!types.empty()) cfg.SetHiddenFixtureTypes(types);
    }
  } restore{panel, cfg, panel.GetView(), cfg.GetHiddenFixtureTypes()};
  if (!restore.types.empty()) cfg.SetHiddenFixtureTypes({});
  panel.SetView(orientation == SymbolViewKind::Right ? Viewer2DView::Side :
                orientation == SymbolViewKind::Front ? Viewer2DView::Front : Viewer2DView::Top);
  panel.CaptureLegendGeometryFrame(hidden);
  return panel.GetBottomSymbolCacheSnapshot();
}
