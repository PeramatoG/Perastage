/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/interactive_patch.h"
#include <wx/window.h>

namespace dmx_patch_ui {
enum class Origin { Grid, View2D, View3D, Table };
inline std::optional<Origin> Locate(wxWindow *source, wxWindow *grid, wxWindow *two,
                                    wxWindow *three, wxWindow *table, bool modified) {
  if (!source || modified) return {};
  if (source == grid) return Origin::Grid;
  if (source == two) return Origin::View2D;
  if (source == three) return Origin::View3D;
  if (table && (source == table || table->IsDescendant(source))) return Origin::Table;
  return {};
}
struct Revision {
  size_t epoch, scene, selection, access;
  bool operator==(const Revision &) const = default;
};
struct Gesture {
  Revision revision;
  wxPoint press;
  std::vector<std::string> hits, ordered;
  std::optional<dmx_patch::Prepared> prepared;
  std::optional<dmx_patch::Address> destination;
  dmx_patch::Plan plan;

  bool Dragging(wxPoint screen, int dx, int dy) const {
    const auto delta = screen - press;
    return std::abs(delta.x) >= dx || std::abs(delta.y) >= dy;
  }
  bool Active(Revision now, bool captured, bool visible) const {
    return captured && visible && now == revision;
  }
  bool CanDrop(Revision now, std::optional<dmx_patch::Address> cell,
               dmx_patch::Universe universe) const {
    return now == revision && cell && cell == destination &&
           cell->universe == universe && plan.Changed();
  }
};
} // namespace dmx_patch_ui
