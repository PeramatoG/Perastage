// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mainwindow.h"

#include "guiconfigservices.h"
#include "layout_scale_properties.h"
#include "layoutviewerpanel.h"
#include "mainwindow_command_ids.h"
#include <wx/choicdlg.h>
#include <wx/msgdlg.h>

void MainWindow::OnLayoutAddScale(wxCommandEvent &event) {
  if (!layoutModeActive || activeLayoutName.empty() || !layoutViewerPanel) return;
  auto &manager = layouts::LayoutManager::Get();
  const auto pageName = activeLayoutName;
  const auto revision = manager.Revision();
  const auto *page = gui::layoutproperties::FindPage(manager.GetLayouts(), pageName);
  if (!page) return;
  using layouts::LayoutElementKind;
  const auto &selection = layoutViewerPanel->SelectedElements();
  const auto sources = gui::layoutproperties::GetScaleSources(*page, 0);
  if (sources.ids.size() < 2) {
    wxMessageBox(_("A 2D viewport with a valid drawing scale is required."), _("Scale annotation"),
                 wxOK | wxICON_INFORMATION, this);
    return;
  }
  int source = sources.ids.size() == 2 ? 1 : 0;
  for (auto selected = selection.rbegin(); selected != selection.rend() && !source; ++selected) {
    if (selected->kind != LayoutElementKind::View2D) continue;
    const auto found = std::ranges::find(sources.ids, selected->id);
    if (found != sources.ids.end()) source = static_cast<int>(found - sources.ids.begin());
  }
  if (!source) {
    wxArrayString choices;
    for (std::size_t i = 1; i < sources.choice.options.size(); ++i)
      choices.Add(sources.choice.options[i]);
    wxSingleChoiceDialog dialog(this, _("Choose a 2D viewport"), _("Scale annotation"), choices);
    if (dialog.ShowModal() != wxID_OK || revision != manager.Revision() || pageName != activeLayoutName)
      return;
    source = dialog.GetSelection() + 1;
    if (source <= 0) return;
  }

  layouts::LayoutScaleAnnotation item;
  item.source.id = sources.ids[source];
  item.presentation = event.GetId() == ID_View_Layout_ScaleLabel ? layouts::ScalePresentation::Label
                                                                : layouts::ScalePresentation::Bar;
  const auto view = std::ranges::find(page->view2dViews, item.source.id, &layouts::Layout2DViewDefinition::id);
  const auto frame = layouts::ResolveViewportFrame(*view);
  const auto mapping = layouts::ResolveScaleViewport(*view);
  const auto units = Units::ParseDistanceUnitSystem(
      GetDefaultGuiConfigServices().Preferences().GetValue("ui_distance_unit_system"));
  item.distanceMeters = layouts::DefaultScaleDistance(
      std::clamp(frame.width / 3, 28.0, page->pageSetup.PageWidthPt() / 4), mapping.pointsPerMeter, units);
  item.x = std::clamp(frame.x + 8, 8.0, page->pageSetup.PageWidthPt() / 2);
  item.y = std::clamp(frame.y + frame.height - 32, 8.0, page->pageSetup.PageHeightPt() - 32);
  if (const auto id = manager.AddScaleAnnotation(pageName, item)) {
    if (const auto *updated = gui::layoutproperties::FindPage(manager.GetLayouts(), pageName)) {
      layoutViewerPanel->SelectScaleAnnotation(*id);
      layoutViewerPanel->ApplyInspectorSnapshot(*updated, true);
    }
  }
}
