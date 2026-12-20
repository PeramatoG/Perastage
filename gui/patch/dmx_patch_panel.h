/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/dmx_patch_snapshot.h"
#include "scene_grouping.h"
#include "fixturetable/fixture_table_highlight_event.h"
#include "patch/dmx_patch_gesture.h"
#include "fixture_network_service.h"
#include "mouse_capture_ownership.h"
#include <wx/eventfilter.h>
#include <wx/timer.h>
#include <wx/panel.h>
#include <wx/weakref.h>
#include <filesystem>
#include <functional>
class ConfigManager;
class wxComboBox;
class wxStaticText;
class wxBitmapButton;
class wxCheckBox;
class DmxPatchCanvas;
class wxPopupTransientWindow;
class wxPopupWindow;
class DmxPatchPanel : public wxPanel, private wxEventFilter {
public:
  using SelectionPublisher = std::function<void(const scene_grouping::ObjectSelection &, bool)>;
  DmxPatchPanel(wxWindow *parent, ConfigManager &config, SelectionPublisher publish,
                std::function<void()> changed);
  ~DmxPatchPanel() override;
  void RefreshSnapshot();
  void SetInteractive(bool enabled);
  bool Interactive() const { return interactive_; }
  void CancelGesture();
private:
  struct CachedDocument {
    std::filesystem::file_time_type modified;
    std::uintmax_t size = 0;
    std::shared_ptr<const gdtf::GdtfModeChannelDocument> document;
    std::optional<fixture_network::WireNames> wires;
    bool checkedWires = false;
  };
  using Revision = dmx_patch_ui::Revision;
  using Gesture = dmx_patch_ui::Gesture;
  Revision Current() const;
  int FilterEvent(wxEvent &event) override;
  bool Press(wxWindow *source, const wxMouseEvent &mouse);
  void Motion(wxPoint screen);
  void Drop(wxPoint screen);
  void EdgeScroll(wxTimerEvent &);
  bool ResourcesCurrent() const;
  ui::MouseCaptureOwner capture_{*this, "DMX Patch"};
  std::optional<Gesture> gesture_;
  wxTimer scrollTimer_;
  wxPopupWindow *badge_ = nullptr;
  wxStaticText *caption_ = nullptr;
  std::function<void()> changed_;
  bool interactive_ = false;
  void QueueRefresh();
  void ShowDiagnostics();
  void DisplayUniverse(const wxString &value);
  void OnHostShow(wxShowEvent &event);
  void OnHoverHighlight(wxThreadEvent &event);
  void RefreshHighlights();
  void PickFixtures(const std::vector<std::string> &uuids, bool shift, bool control, bool record = true);
  std::shared_ptr<const gdtf::GdtfModeChannelDocument> Resolve(const Fixture &fixture);
  ConfigManager &config_;
  SelectionPublisher publishSelection_;
  std::size_t subscription_ = 0;
  bool queued_ = false, stale_ = true;
  dmx_patch::Universe universe_ = 1;
  bool projectKnown_ = false;
  std::string projectBase_;
  std::map<std::string, CachedDocument> cache_;
  std::map<std::string, std::string> paths_;
  wxComboBox *universeControl_;
  wxStaticText *status_;
  DmxPatchCanvas *canvas_;
  wxBitmapButton *warnings_;
  wxCheckBox *compatibility_;
  std::shared_ptr<const dmx_patch::Snapshot> snapshot_;
  gui::FixtureHoverHighlight hoverHighlight_;
  wxWindow *host_ = nullptr;
  std::set<dmx_patch::Universe> listedUniverses_;
  wxWeakRef<wxPopupTransientWindow> diagnosticsPopup_;
};
