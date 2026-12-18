#pragma once
#include <unordered_set>
#include <wx/event.h>
#include <wx/string.h>
#include "viewer2doffscreenrenderer.h"
class wxStatusBar;

class MainWindow : public wxEvtHandler {
public:
  Viewer2DOffscreenRenderer renderer;
  bool deferred = false;
  int refreshes = 0, layoutRefreshes = 0;
  void RefreshAutomaticSymbolViewer() { ++refreshes; }
  void RefreshAutomaticLayoutSymbols(const std::unordered_set<std::string> &) {
    ++layoutRefreshes;
  }
  bool ShouldDeferAutomaticSceneWork() const { return deferred; }
  Viewer2DOffscreenRenderer *GetOffscreenRenderer() { return &renderer; }
  wxStatusBar *GetStatusBar() { return nullptr; }
  void SetStatusText(const wxString &, int) {}
  void RefreshAfterFixtureSymbolUpdate() { ++refreshes; }
};
