// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "outline_icon.h"

#include <wx/dataview.h>
#include <wx/dc.h>
#include <utility>

namespace gui {

inline const wxEventTypeTag<wxDataViewEvent> EVT_ACCESS_TOGGLE(wxNewEventType());

inline wxColour MutedAccessColour(const wxColour &foreground, const wxColour &background) {
  const auto blend = [](auto fg, auto bg) { return (fg * 7 + bg * 3) / 10; };
  return wxColour(blend(foreground.Red(), background.Red()),
                  blend(foreground.Green(), background.Green()),
                  blend(foreground.Blue(), background.Blue()));
}

// Choose state colours with sufficient contrast on light and dark surfaces.
inline wxColour AccessStateColour(bool editability, const wxColour &background) {
  const int luminance = (299 * background.Red() + 587 * background.Green() +
                         114 * background.Blue()) / 1000;
  if (editability)
    return luminance < 128 ? wxColour(235, 180, 85) : wxColour(145, 85, 0);
  return luminance < 128 ? wxColour(245, 125, 125) : wxColour(170, 45, 45);
}

inline constexpr int kAccessColumnWidthDip = 36;

inline const char *AccessIconName(bool editability, bool enabled) {
  return editability ? (enabled ? "lock-open" : "lock")
                     : (enabled ? "eye" : "eye-off");
}

class AccessToggleRenderer final : public wxDataViewCustomRenderer {
public:
  AccessToggleRenderer(bool editability, wxString onLabel, wxString offLabel, bool activeLayer = false)
      : wxDataViewCustomRenderer("bool", activeLayer ? wxDATAVIEW_CELL_INERT : wxDATAVIEW_CELL_ACTIVATABLE, wxALIGN_CENTER),
        editability_(editability), onLabel_(std::move(onLabel)), offLabel_(std::move(offLabel)), activeLayer_(activeLayer) {}

  bool SetValue(const wxVariant &value) override {
    if (value.GetType() != "bool")
      return false;
    enabled_ = value.GetBool();
    return true;
  }

  bool GetValue(wxVariant &value) const override {
    value = wxVariant(enabled_);
    return true;
  }

  wxSize GetSize() const override {
    auto *column = GetOwner();
    auto *view = column ? column->GetOwner() : nullptr;
    return view ? view->FromDIP(wxSize(20, 20)) : wxSize(20, 20);
  }

  bool Render(wxRect rect, wxDC *dc, int state) override {
    auto *view = GetOwner()->GetOwner();
    const bool selected = (state & wxDATAVIEW_CELL_SELECTED) != 0;
    const auto foreground = selected ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT)
                                     : view->GetForegroundColour();
    const auto background = selected ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT)
                                     : view->GetBackgroundColour();
    if (!GetEnabled()) {
      // Disabled access cells represent virtual rows, not hidden or locked scopes.
      wxDCClipper clip(*dc, rect);
      dc->SetPen(wxPen(MutedAccessColour(foreground, background), view->FromDIP(1)));
      const int half = view->FromDIP(4);
      const int x = rect.x + rect.width / 2;
      const int y = rect.y + rect.height / 2;
      dc->DrawLine(x - half, y, x + half, y);
      return true;
    }
    if (activeLayer_) {
      if (!enabled_)
        return true;
      const int luminance = (299 * background.Red() + 587 * background.Green() +
                             114 * background.Blue()) / 1000;
      const auto green = luminance < 128 ? wxColour(100, 220, 135) : wxColour(25, 125, 55);
      wxDCClipper clip(*dc, rect);
      dc->SetPen(wxPen(green, view->FromDIP(2)));
      const int x = rect.x + rect.width / 2;
      const int y = rect.y + rect.height / 2;
      dc->DrawLine(x - view->FromDIP(6), y, x - view->FromDIP(2), y + view->FromDIP(4));
      dc->DrawLine(x - view->FromDIP(2), y + view->FromDIP(4), x + view->FromDIP(6), y - view->FromDIP(5));
      return true;
    }
    const auto color = enabled_ ? foreground : AccessStateColour(editability_, background);
    const char *icon = AccessIconName(editability_, enabled_);
    const auto bitmap = LoadOutlineIcon(icon, enabled_ ? wxART_TICK_MARK : wxART_CROSS_MARK, color)
                            .GetBitmapFor(view);
    if (!bitmap.IsOk())
      return false;
    const auto size = bitmap.GetLogicalSize();
    wxDCClipper clip(*dc, rect);
    dc->DrawBitmap(bitmap, rect.x + (rect.width - size.x) / 2,
                   rect.y + (rect.height - size.y) / 2, true);
    return true;
  }

  bool ActivateCell(const wxRect &, wxDataViewModel *model, const wxDataViewItem &item,
                    unsigned int column, const wxMouseEvent *) override {
    auto *viewColumn = GetOwner();
    auto *view = viewColumn ? viewColumn->GetOwner() : nullptr;
    if (!view || view->GetModel() != model || viewColumn->GetModelColumn() != column ||
        !item.IsOk() || !model->IsEnabled(item, column))
      return false;
    // Carry the actual column so native view order cannot retarget the action.
    wxDataViewEvent event(EVT_ACCESS_TOGGLE, view, viewColumn, item);
    return view->GetEventHandler()->ProcessEvent(event);
  }

#if wxUSE_ACCESSIBILITY
  wxString GetAccessibleDescription() const override {
    return GetEnabled() ? (enabled_ ? onLabel_ : offLabel_) : wxString("-");
  }
#endif

private:
  bool editability_;
  wxString onLabel_;
  wxString offLabel_;
  bool activeLayer_ = false;
  bool enabled_ = true;
};

} // namespace gui
