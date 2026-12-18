#pragma once

#include "layouts/LegendContent.h"
#include "layouts/LegendComposition.h"
#include "symbolcache.h"
#include <functional>
#include <wx/dc.h>
#include <wx/image.h>

namespace gui {
// One logical composition per legend. Only the image surface depends on zoom.
class LegendPreview {
public:
  enum class Detail { Full, Markers };
  using Snapshot = std::shared_ptr<const SymbolDefinitionSnapshot>;
  using Capture = std::function<Snapshot(const layouts::LegendResolvedItem &, SymbolViewKind)>;
  LegendPreview(wxSize logical, std::vector<layouts::LegendResolvedItem> items,
                layouts::LayoutLegendDefinition legend, Snapshot symbols = {},
                Detail detail = Detail::Full);
  ~LegendPreview();
  bool Step(wxSize size, double zoom, const Capture &capture);
  wxImage TakeImage();
  const layouts::composition::LegendCompositionPlan &Plan() const;
  Snapshot Symbols() const;
private:
  struct State;
  std::unique_ptr<State> state_;
};

wxImage RenderLegendImage(const wxSize &size, const wxSize &logicalSize,
    double renderZoom, const std::vector<layouts::LegendResolvedItem> &items,
    const layouts::LayoutLegendDefinition &legend,
    const SymbolDefinitionSnapshot *symbols,
    layouts::composition::LegendCompositionPlan *composedPlan = nullptr);
} // namespace gui
