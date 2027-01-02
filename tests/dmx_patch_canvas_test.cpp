/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/dmx_patch_canvas.h"
#include "patch/dmx_patch_gesture.h"
#include "patch/viewport_patch_workspace.h"
#include "patch/break_editor.h"
#include <wx/choice.h>
#include <wx/textctrl.h>
#include <cassert>
#include <wx/app.h>
#include <wx/aui/aui.h>
#include <wx/frame.h>
#include <wx/sizer.h>
class PatchTestApp final : public wxApp { public: bool OnInit() override { return true; } };
wxIMPLEMENT_APP_NO_MAIN(PatchTestApp);
void Flush() { wxTheApp->ProcessPendingEvents(); wxYield(); }
void CheckBreakControls(wxWindow *parent) {
  wxPanel host(parent);
  auto *grid = new wxFlexGridSizer(2, 5, 5);
  host.SetSizer(grid);
  Fixture f;
  f.address = "1.42";
  f.dmxAddresses = FixtureDmxAddresses{{{"7", "513"}, {"0", "1.42"}}};
  dmx_patch::Allocation source;
  source.known = true;
  source.declared = {"0", "7", "19"};
  source.offsets = {{"0", {1}}, {"7", {1, 4}}, {"19", {1}}};
  const auto view = dmx_patch::InspectBreaks(f, source);
  gui::patching::BreakFields fields;
  fields.Add(&host, grid, view, "Universe", "Channel");
  auto *selector = dynamic_cast<wxChoice *>(grid->GetItem(size_t(1))->GetWindow());
  auto *u = dynamic_cast<wxTextCtrl *>(grid->GetItem(size_t(3))->GetWindow());
  auto *c = dynamic_cast<wxTextCtrl *>(grid->GetItem(size_t(5))->GetWindow());
  assert(selector && selector->IsShown() && selector->GetCount() == 3);
  assert(u && c && c->GetValue() == "42");
  auto select = [&](int index) {
    selector->SetSelection(index);
    wxCommandEvent event(wxEVT_CHOICE, selector->GetId());
    event.SetInt(index);
    selector->GetEventHandler()->ProcessEvent(event);
  };
  select(1);
  assert(!fields.Dirty() && u->GetValue() == "2" && c->GetValue() == "1");
  c->ChangeValue("7");
  select(2);
  assert(fields.Dirty() && u->GetValue().empty() && c->GetValue().empty());
  select(1);
  assert(c->GetValue() == "7" && fields.Stage(f));
  assert(f.address == "1.42" && f.dmxAddresses->entries.front().value == "519");
  assert(f.dmxAddresses->entries.back().value == "1.42");
  Fixture ordinary;
  ordinary.address = "2.5";
  auto one = dmx_patch::InspectBreaks(ordinary, {});
  fields.Accept(one);
  assert(!selector->IsShown() && !fields.Dirty() && c->GetValue() == "5");
  fields.ForSelection({one, view});
  assert(selector->IsShown() && u->GetValue().empty());
  select(1);
  assert(!u->IsEnabled() && !c->IsEnabled() && !fields.Dirty());
}
int main(int argc, char **argv) {
  assert(wxEntryStart(argc, argv));
  assert(wxTheApp->CallOnInit());
  auto *frame = new wxFrame(nullptr, wxID_ANY, "DMX Patch smoke", wxDefaultPosition, wxSize(1200, 800));
  CheckBreakControls(frame);
  wxAuiManager manager(frame);
  auto *three = new ViewportPatchWorkspace(frame);
  auto *two = new ViewportPatchWorkspace(frame);
  auto *threeView = new wxPanel(three); three->SetViewport(threeView);
  auto *twoView = new wxPanel(two); two->SetViewport(twoView);
  manager.AddPane(three, wxAuiPaneInfo().Name("3DViewport").Center().MinSize(200, 180));
  manager.AddPane(two, wxAuiPaneInfo().Name("2DViewport").Center().Hide());
  auto *sidebar = new wxPanel(frame);
  manager.AddPane(sidebar, wxAuiPaneInfo().Name("LayerPanel").Right().BestSize(200, 400));
  const auto legacyPerspective = manager.SavePerspective();
  manager.Update(); frame->Show(); Flush();
  auto *patch = new DmxPatchCanvas(frame);
  auto snapshot = std::make_shared<dmx_patch::Snapshot>();
  snapshot->universe = 70000;
  snapshot->fixtures["a"] = {"Long fixture name continuing across rows", "1", "Stage", "#224488"};
  snapshot->fixtures["b"] = {"Overlap", "2", {}, "#CCEEAA"};
  for (int i = 0; i < 180; ++i) snapshot->cells[i].occupants.push_back({"a", 1, i + 1, 0, "Red", "Red"});
  snapshot->cells[0].occupants.push_back({"b", 1, 1, 0, "Dimmer", "Intensity"});
  // One name for a fixture across wraps; gaps and overlap transitions cannot
  // cause a repeated name or introduce false fixture starts/ends.
  dmx_patch_ui::GridBlocks blocks(*snapshot);
  assert(blocks.NamesAt(0).size() == 2 && blocks.NamesAt(16).empty());
  assert(blocks.Starts(0) && !blocks.Starts(16) && blocks.Ends(179));
  assert(!blocks.Ends(15));
  auto sparse = *snapshot;
  sparse.cells[60].occupants.clear();
  dmx_patch_ui::GridBlocks sparseBlocks(sparse);
  assert(sparseBlocks.NamesAt(61).empty() && !sparseBlocks.Starts(61));
  sparse.cells[180].provisional.push_back({"a", 0, 181, 0, "Dimmer", "Intensity"});
  dmx_patch_ui::GridBlocks previewBlocks(sparse);
  assert(previewBlocks.Ends(180) && !previewBlocks.Ends(179));
  snapshot->cells[180].provisional.push_back({"a", 0, 181, 0, "Dimmer", "Intensity"});
  patch->SetSnapshot(snapshot);
  patch->SetHighlights({{"a", wxColour(0, 255, 255)}, {"b", wxColour(170, 220, 0)}});
  assert(patch->Highlights().size() == 2);
  three->AttachPatch(patch, frame->FromDIP(240)); Flush();
  assert(three->HasPatch() && patch->GetParent() == three);
  assert(patch->GetSize().x < frame->GetClientSize().x);
  int width = patch->CellSize().x, height = patch->CellSize().y;
  const int originalColumns = patch->ColumnCount();
  assert(width < patch->FromDIP(68));
  assert(patch->AddressAt(wxPoint(1, 1))->channel == 1);
  assert(patch->FixturesAt(wxPoint(1, 1)) == (std::vector<std::string>{"a", "b"}));
  bool picked = false;
  patch->SetPickHandler([&](const auto &ids, bool shift, bool control) {
    picked = ids == std::vector<std::string>{"a", "b"} && shift && !control;
  });
  wxMouseEvent click(wxEVT_LEFT_DOWN); click.SetPosition(wxPoint(1, 1)); click.SetShiftDown(true);
  patch->GetEventHandler()->ProcessEvent(click);
  assert(picked);
  std::vector<std::string> hoverEvents;
  patch->SetHoverHandler([&](const auto &uuid) { hoverEvents.push_back(uuid); });
  wxMouseEvent motion(wxEVT_MOTION); motion.SetPosition(wxPoint(1, 1));
  patch->GetEventHandler()->ProcessEvent(motion);
  motion.SetPosition(wxPoint(width + 1, 1)); patch->GetEventHandler()->ProcessEvent(motion);
  assert(hoverEvents == std::vector<std::string>{"a"});
  patch->SetSnapshot(snapshot);
  assert(hoverEvents == std::vector<std::string>{"a"});
  wxMouseEvent leave(wxEVT_LEAVE_WINDOW); patch->GetEventHandler()->ProcessEvent(leave);
  assert(hoverEvents == (std::vector<std::string>{"a", ""}));
  assert(patch->AddressAt(wxPoint(width + 1, height + 1))->channel == originalColumns + 2);
  frame->SetSize(800, 800); Flush();
  assert(patch->Highlights().at("a") == wxColour(0, 255, 255));
  patch->SetHighlights({}); Flush();
  assert(patch->Highlights().empty());
  assert(patch->ColumnCount() < originalColumns);
  width = patch->CellSize().x; height = patch->CellSize().y;
  assert(patch->AddressAt(wxPoint(width + 1, height + 1))->channel == patch->ColumnCount() + 2);
  patch->Scroll(0, 8); Flush();
  const auto top = patch->CalcUnscrolledPosition(wxPoint(1, 1));
  assert(patch->AddressAt(wxPoint(1, 1))->channel == (top.y / height) * patch->ColumnCount() + 1);
  assert(!patch->AddressAt(wxPoint(1, -1)));
  assert(!patch->AddressAt(wxPoint(1, patch->GetClientSize().y)));
  const auto hit = patch->AddressAt(wxPoint(1, 1));
  dmx_patch::Plan plan;
  plan.spans.push_back({"a", *hit, 4, true});
  {
    using namespace dmx_patch_ui;
    auto origin = [&](wxWindow *w, bool modified = false) {
      return Locate(w, patch, twoView, threeView, sidebar, modified);
    };
    assert(origin(patch) == Origin::Grid && origin(twoView) == Origin::View2D);
    assert(origin(threeView) == Origin::View3D && origin(new wxPanel(sidebar)) == Origin::Table);
    assert(!origin(patch, true) && !origin(frame));
    Gesture drag;
    const Revision now{1, 2, 3, 4};
    drag.revision = now;
    drag.press = wxPoint(2, 2);
    assert(!drag.Dragging({4, 4}, 4, 4) && drag.Dragging({6, 2}, 4, 4));
    assert(!drag.Active(now, false, true) && !drag.Active(now, true, false));
    assert(drag.Active(now, true, true));
    drag.destination = hit;
    drag.plan = plan;
    assert(drag.CanDrop(now, hit, hit->universe));
    assert(!drag.CanDrop(now, {}, hit->universe));
    assert(!drag.CanDrop(now, hit, hit->universe + 1));
    for (Revision stale : {Revision{0,2,3,4}, {1,1,3,4}, {1,2,2,4}, {1,2,3,5}})
      assert(!drag.CanDrop(stale, hit, hit->universe));
  }
  patch->ShowPlan(&plan); Flush();
  assert(patch->AddressAt(wxPoint(1, 1)) == hit);
  patch->ShowPlan(nullptr);
  // Last partial row must not expose semantic channels beyond 512.
  dmx_patch_ui::GridGeometry layout{13, 52, 46};
  assert(layout.Hit(0, 39 * 46) == 508);
  assert(!layout.Hit(5 * 52, 39 * 46));
  auto &local = three->PaneManager();
  auto &pane = local.GetPane("DmxPatch");
  assert(pane.HasCloseButton() && pane.HasMaximizeButton());
  local.MaximizePane(pane); local.Update(); Flush();
  assert(pane.IsMaximized() && !threeView->IsShownOnScreen());
  local.RestorePane(pane); local.Update(); Flush();
  assert(threeView->IsShownOnScreen());
  three->SetPatchHeight(frame->FromDIP(180)); Flush();
  assert(three->PatchHeight() >= frame->FromDIP(100));
  three->DetachPatch(); patch->Hide(); patch->Reparent(frame); Flush();
  assert(!three->HasPatch());
  assert(threeView->IsShownOnScreen() && threeView->GetSize().y > frame->FromDIP(300));
  manager.GetPane("3DViewport").Hide(); manager.GetPane("2DViewport").Show(); manager.Update();
  two->AttachPatch(patch, frame->FromDIP(180)); Flush();
  assert(two->HasPatch() && patch->GetParent() == two);
  // Old AUI perspectives still address the same panes, with no new global dock.
  two->DetachPatch(); patch->Hide(); patch->Reparent(frame);
  assert(manager.LoadPerspective(legacyPerspective)); Flush();
  assert(manager.GetPane("3DViewport").IsShown() && !manager.GetPane("2DViewport").IsShown());
  three->AttachPatch(patch, frame->FromDIP(180)); Flush();
  assert(three->HasPatch());
  wxAuiManagerEvent close(wxEVT_AUI_PANE_CLOSE);
  close.SetManager(&three->PaneManager()); close.SetPane(&three->PaneManager().GetPane("DmxPatch"));
  three->GetEventHandler()->ProcessEvent(close); Flush();
  assert(!three->HasPatch());
  manager.UnInit(); frame->Destroy(); Flush();
  wxTheApp->OnExit(); wxEntryCleanup();
}
