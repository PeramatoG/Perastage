#pragma once

#include <memory>
#include "layouts/LegendContent.h"

#include "symbolcache.h"

class ConfigManager;
class Viewer2DPanel;
enum class Viewer2DView;

std::shared_ptr<const SymbolDefinitionSnapshot>
CaptureLegendSymbolSnapshot(Viewer2DPanel *capturePanel, ConfigManager &cfg,
                            bool requireTopAndFrontViews);

std::shared_ptr<const SymbolDefinitionSnapshot> CaptureLegendFallback(
    Viewer2DPanel &panel, ConfigManager &cfg,
    const layouts::LegendResolvedItem &item, SymbolViewKind orientation);
