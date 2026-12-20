/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/dmx_patch_panel.h"
#include "patch/dmx_patch_canvas.h"
#include "patch/patch_order.h"
#include "configmanager.h"
#include "fixture_label_access.h"
#include "fixturetablepanel.h"
#include "filesystem_path_utils.h"
#include "position_selection.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"
#include <wx/dataview.h>
#include <wx/popupwin.h>
#include <wx/settings.h>
#include <wx/stattext.h>
#include <wx/utils.h>
#include <wx/textctrl.h>

namespace {
wxString Reason(dmx_patch::Rejection error) {
  using enum dmx_patch::Rejection;
  switch (error) {
  case None: return _("Ready to patch");
  case Missing: return _("No fixture selected");
  case Locked: return _("The selection contains protected scene elements.");
  case UnknownMode: return _("Missing or ambiguous GDTF mode");
  case Unresolved: return _("Unresolved physical offsets");
  case NoPrimary: return _("No primary DMX channels");
  case TooLarge: return _("Footprint exceeds 512 channels");
  case InvalidAssignment: return _("Cannot preserve the DMX assignments");
  case Network: return _("Cannot verify network geometry");
  case FirstOverflow: return _("First fixture exceeds this universe");
  case Range: return _("Universe outside editable range");
  case Uncertain: return _("Unverified channel occupancy");
  }
  return {};
}
wxString AddressText(dmx_patch::Address address) {
  return wxString::FromUTF8(std::to_string(address.universe) + "." + std::to_string(address.channel));
}
}

DmxPatchPanel::Revision DmxPatchPanel::Current() const {
  return {config_.GetSceneEpoch(), config_.GetRenderRevision(),
          config_.GetSelectionRevision(), config_.GetSceneAccessRevision()};
}

void DmxPatchPanel::SetInteractive(bool enabled) {
  if (interactive_ == enabled) return;
  interactive_ = enabled;
  if (enabled) wxEvtHandler::AddFilter(this);
  else {
    wxEvtHandler::RemoveFilter(this);
    CancelGesture();
  }
}

void DmxPatchPanel::CancelGesture() {
  if (!gesture_) return;
  gesture_.reset();
  scrollTimer_.Stop();
  if (capture_.IsOwned()) capture_.Release("patch");
  if (badge_) badge_->Hide();
  canvas_->ShowPlan(nullptr);
}

// Intercept only internal fixture presses. No external data format or drop
// target is registered, so native file drops continue to reach the frame.
int DmxPatchPanel::FilterEvent(wxEvent &event) {
  const auto type = event.GetEventType();
  if (gesture_) {
    if ((type == wxEVT_CHAR_HOOK || type == wxEVT_KEY_DOWN) &&
        static_cast<wxKeyEvent &>(event).GetKeyCode() == WXK_ESCAPE) {
      CancelGesture();
      return Event_Processed;
    }
    if (type == wxEVT_CLOSE_WINDOW || type == wxEVT_RIGHT_DOWN || type == wxEVT_MIDDLE_DOWN ||
        (type == wxEVT_ACTIVATE_APP && !static_cast<wxActivateEvent &>(event).GetActive())) {
      CancelGesture();
      return Event_Skip;
    }
    if (type == wxEVT_MOTION || type == wxEVT_LEFT_UP) {
      auto &mouse = static_cast<wxMouseEvent &>(event);
      auto *window = dynamic_cast<wxWindow *>(mouse.GetEventObject());
      if (!window || !gesture_->Active(Current(), HasCapture(), IsShownOnScreen())) {
        CancelGesture();
        return Event_Skip;
      }
      const auto screen = window->ClientToScreen(mouse.GetPosition());
      if (type == wxEVT_LEFT_UP) Drop(screen);
      else if (mouse.LeftIsDown()) Motion(screen);
      else CancelGesture();
      return Event_Processed;
    }
  }
  if (type != wxEVT_LEFT_DOWN || gesture_ || !IsShownOnScreen() || !IsEnabled() ||
      wxWindow::GetCapture()) return Event_Skip;
  auto &mouse = static_cast<wxMouseEvent &>(event);
  auto *source = dynamic_cast<wxWindow *>(event.GetEventObject());
  if (!source || mouse.MiddleIsDown() || mouse.RightIsDown())
    return Event_Skip;
  return Press(source, mouse) ? Event_Processed : Event_Skip;
}

bool DmxPatchPanel::Press(wxWindow *source, const wxMouseEvent &mouse) {
  using dmx_patch_ui::Origin;
  auto *two = Viewer2DPanel::Instance();
  auto *three = Viewer3DPanel::Instance();
  auto *panel = FixtureTablePanel::Instance();
  auto *table = panel ? panel->GetTableCtrl() : nullptr;
  const auto origin = dmx_patch_ui::Locate(source, canvas_, two, three, table, mouse.HasAnyModifiers());
  if (!origin || dynamic_cast<wxTextCtrl *>(source)) return false;
  const auto screen = source->ClientToScreen(mouse.GetPosition());
  std::vector<std::string> hits;
  if (*origin == Origin::Grid) {
    hits = canvas_->FixturesAt(canvas_->ScreenToClient(screen));
  } else if (*origin == Origin::View2D) {
    if (auto id = two->PickPatchFixture(two->ScreenToClient(screen))) hits.push_back(*id);
  } else if (*origin == Origin::View3D) {
    if (auto id = three->PickPatchFixture(three->ScreenToClient(screen))) hits.push_back(*id);
  } else {
    wxDataViewItem item;
    wxDataViewColumn *column = nullptr;
    table->HitTest(table->ScreenToClient(screen), item, column);
    if (item.IsOk()) {
      const auto id = panel->UuidForItem(item);
      if (!id.empty()) hits.push_back(id);
    }
  }
  if (hits.empty()) return false;
  if (*origin == Origin::Table) table->SetFocus();
  else source->SetFocus();
  if (stale_ || !snapshot_ || !capture_.TryAcquire("patch")) return true;
  gesture_.emplace();
  gesture_->revision = Current();
  gesture_->press = screen;
  gesture_->hits = std::move(hits);
  return true;
}

void DmxPatchPanel::Motion(wxPoint screen) {
  if (!gesture_->prepared) {
    const auto threshold = [&](wxSystemMetric metric) {
      return std::max(FromDIP(3), wxSystemSettings::GetMetric(metric, this));
    };
    if (!gesture_->Dragging(screen, threshold(wxSYS_DRAG_X), threshold(wxSYS_DRAG_Y))) return;
    const auto order = [&] {
      return dmx_patch::OrderedFixtures(config_.GetScene(), position_selection::SelectionFrom(config_),
                                        config_.GetOrderedSelection());
    };
    auto ids = order();
    const auto hits = gesture_->hits;
    if (std::none_of(hits.begin(), hits.end(), [&](const auto &id) {
          return std::find(ids.begin(), ids.end(), id) != ids.end();
        })) {
      // Selection synchronization can notify subscribers immediately.
      auto pending = std::move(*gesture_);
      gesture_.reset();
      PickFixtures(hits, false, false, false);
      gesture_ = std::move(pending);
      if (!interactive_ || !HasCapture() || stale_ || gesture_->revision.epoch != Current().epoch) {
        CancelGesture();
        return;
      }
      ids = order();
      gesture_->revision = Current();
    }
    gesture_->ordered = std::move(ids);
    gesture_->prepared = dmx_patch::Prepare(config_.GetScene(), *snapshot_, gesture_->ordered,
        gui::CanEditFixtureSelection(config_, gesture_->ordered), [&](const Fixture &f) {
          const auto path = paths_.find(f.gdtfSpec);
          if (path == paths_.end() || !cache_.contains(path->second)) return false;
          return bool(fixture_network::CheckReferences(f, cache_.at(path->second).wires));
        });
    if (!badge_) {
      badge_ = new wxPopupWindow(this, wxBORDER_SIMPLE);
      caption_ = new wxStaticText(badge_, wxID_ANY, "", FromDIP(wxPoint(6, 4)));
    }
    scrollTimer_.Start(65);
  }
  auto &drag = *gesture_;
  const auto address = canvas_->AddressAt(canvas_->ScreenToClient(screen));
  if (!badge_->IsShown() || address != drag.destination) {
    drag.destination = address;
    drag.plan = address ? drag.prepared->At(*address) : dmx_patch::Plan{};
    canvas_->ShowPlan(address ? &drag.plan : nullptr);
    wxString text = wxString::Format(_("Primary DMX | %d selected"), int(drag.ordered.size()));
    const auto reason = address ? drag.plan.error : drag.prepared->error;
    if (address) {
      text += "   " + AddressText(*address);
      if (!drag.plan.spans.empty()) {
        const auto &last = drag.plan.spans.back();
        text += " - " + AddressText({last.start.universe, last.start.channel + last.width - 1});
      }
    }
    if (address || reason != dmx_patch::Rejection::None) text += "\n" + Reason(reason);
    const bool overlap = drag.plan.conflict && reason == dmx_patch::Rejection::None;
    if (overlap) text += " - " + _("Channel already occupied");
    if (overlap || reason == dmx_patch::Rejection::Uncertain)
      text += " " + AddressText(*drag.plan.conflict);
    caption_->SetLabel(text);
    caption_->SetForegroundColour(*wxWHITE);
    badge_->SetBackgroundColour(reason != dmx_patch::Rejection::None ? wxColour(150, 36, 36) :
        overlap ? wxColour(143, 84, 0) : address ? wxColour(12, 106, 76) : wxColour(43, 48, 57));
    caption_->SetBackgroundColour(badge_->GetBackgroundColour());
    caption_->SetSize(caption_->GetBestSize());
    badge_->SetClientSize(caption_->GetSize() + FromDIP(wxSize(12, 8)));
    badge_->Refresh();
  }
  badge_->Move(screen - wxPoint(badge_->GetSize().x / 2, badge_->GetSize().y + FromDIP(12)));
  if (!badge_->IsShown()) badge_->Show();
}

void DmxPatchPanel::EdgeScroll(wxTimerEvent &) {
  if (!gesture_ || !gesture_->prepared) return;
  if (!gesture_->Active(Current(), HasCapture(), IsShownOnScreen())) {
    CancelGesture();
    return;
  }
  const auto screen = wxGetMousePosition();
  const auto point = canvas_->ScreenToClient(screen);
  if (!canvas_->GetClientRect().Contains(point)) return;
  const int edge = FromDIP(18);
  const int direction = point.y < edge ? -1 : point.y >= canvas_->GetClientSize().y - edge ? 1 : 0;
  if (direction) {
    const auto pos = canvas_->GetViewStart();
    canvas_->Scroll(pos.x, std::max(0, pos.y + direction));
    Motion(screen);
  }
}

bool DmxPatchPanel::ResourcesCurrent() const {
  for (const auto &[path, cached] : cache_) {
    const auto file = PathUtils::PathFromUtf8(path);
    std::error_code error;
    if (std::filesystem::last_write_time(file, error) != cached.modified || error ||
        std::filesystem::file_size(file, error) != cached.size || error) return false;
  }
  return true;
}

void DmxPatchPanel::Drop(wxPoint screen) {
  if (!gesture_->prepared) {
    auto hits = gesture_->hits;
    CancelGesture();
    PickFixtures(hits, false, false);
    return;
  }
  const auto address = canvas_->AddressAt(canvas_->ScreenToClient(screen));
  auto drag = std::move(*gesture_);
  CancelGesture();
  if (stale_ || !interactive_ || !drag.CanDrop(Current(), address, universe_) ||
      wxFindWindowAtPoint(screen) != canvas_ ||
      !gui::CanEditFixtureSelection(config_, drag.ordered)) return;
  if (!ResourcesCurrent()) {
    stale_ = true;
    QueueRefresh();
    return;
  }
  if (dmx_patch::Commit(config_, drag.plan)) changed_();
}
