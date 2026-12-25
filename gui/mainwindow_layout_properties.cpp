// This file is part of Perastage. License: GPL-3.0-or-later.
#include "mainwindow.h"
#include "layoutviewpresets.h"

#include "LayoutManager.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include "layout_properties_provider.h"
#include <algorithm>
#include "layout_content_dialog.h"
#include "layoutpanel.h"
#include "layoutviewerpanel.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

namespace {
constexpr auto kPane = "LayoutProperties";
constexpr auto kVisibilityKey = "ui_layout_properties_visible";
constexpr auto kPerspectiveKey = "ui_layout_mode_perspective";

auto &Manager() { return layouts::LayoutManager::Get(); }

void StorePreference(IGuiConfigServices &services, const char *key, const std::string &value) {
  auto &config = services.LegacyConfigManager();
  const auto before = config.CaptureDirtyState();
  services.Preferences().SetValue(key, value);
  config.RestoreDirtyState(before);
}
} // namespace

void MainWindow::CreateLayoutProperties() {
  struct State {
    gui::layoutproperties::Context context;
    size_t generation = 0;
  };
  const auto state = std::make_shared<State>();
  const auto getContext = [this] {
    const auto units = Units::ParseDistanceUnitSystem(
        guiConfigServices->Preferences().GetValue("ui_distance_unit_system"));
    return gui::layoutproperties::Context{
        layoutModeActive ? activeLayoutName : std::string{},
        layoutViewerPanel->SelectedElements(), Manager().Revision(), units};
  };
  const auto commit = [this](const gui::layoutproperties::Context &context,
                             int id, const gui::properties::Value &value) {
    using namespace gui::layoutproperties;
    const auto property = static_cast<Property>(id);
    if (property == Advanced) return layoutViewerPanel->EditSelectedProperties();
    if (property == Content) {
      if (context.selection.size() == 1 && context.selection.front().kind == layouts::LayoutElementKind::Legend) {
        const auto *page = FindPage(Manager().GetLayouts(), context.page);
        if (!page) return false;
        const auto item = std::ranges::find(page->legendViews, context.selection.front().id,
                                            &layouts::LayoutLegendDefinition::id);
        if (item == page->legendViews.end() || item->options.source != layouts::LegendSource::Custom)
          return false;
        auto draft = *item;
        if (!EditLayoutContent(this, guiConfigServices->LegacyConfigManager().GetScene(), draft.options.filter) ||
            Manager().Revision() != context.revision || !Manager().UpdateLayoutLegend(context.page, draft))
          return false;
        if (const auto *updated = FindPage(Manager().GetLayouts(), context.page))
          layoutViewerPanel->SetLayoutDefinition(*updated);
        return true;
      }
      if (context.selection.size() != 1 || context.selection.front().kind != layouts::LayoutElementKind::View2D)
        return false;
      auto *selected = layoutViewerPanel->GetEditableView();
      if (!selected || selected->id != context.selection.front().id) return false;
      auto draft = *selected;
      if (!EditLayoutContent(this, guiConfigServices->LegacyConfigManager().GetScene(), draft.layers) ||
          Manager().Revision() != context.revision || !Manager().UpdateLayout2DView(context.page, draft))
        return false;
      if (const auto *page = FindPage(Manager().GetLayouts(), context.page))
        layoutViewerPanel->SetLayoutDefinition(*page);
      return true;
    }
    if (!Edit(Manager(), context, property, value)) return false;
    if (context.revision == Manager().Revision()) return true;

    if (property == Name) {
      auto name = std::get<wxString>(value);
      name.Trim().Trim(false);
      activeLayoutName = name.utf8_string();
      layoutPanel->SetCurrentLayout(activeLayoutName);
      layoutPanel->ReloadLayouts();
      return true;
    }
    for (const auto &page : Manager().GetLayouts().Items()) {
      if (page.name != context.page) continue;
      if (property == GridStep) {
        layoutViewerPanel->SetGridStep(page.gridStepMm);
        return true;
      }
      const bool outline = property >= Frame && property <= OutlineWidth;
      const auto kind = context.selection.empty() ? layouts::LayoutElementKind::None
                                                  : context.selection.front().kind;
      const bool overlayOnly = outline && kind != layouts::LayoutElementKind::Legend &&
                               kind != layouts::LayoutElementKind::EventTable;
      const bool stacking = property == StackPosition || property == BringFront || property == SendBack;
      layoutViewerPanel->ApplyInspectorSnapshot(page, property == X || property == Y ||
                                                      stacking || overlayOnly);
      break;
    }
    return true;
  };
  layoutPropertiesPanel = new gui::properties::Panel(this,
      [state, getContext] {
        const auto context = getContext();
        if (state->context != context) {
          state->context = context;
          ++state->generation;
        }
        const auto &collection = Manager().GetLayouts();
        auto sheet = gui::layoutproperties::Build(gui::layoutproperties::FindPage(collection, context.page),
                                                  context);
        sheet.generation = state->generation;
        return sheet;
      },
      [this, state, getContext, commit](int id, const gui::properties::Value &value) {
        const auto context = getContext();
        if (state->context != context || layout2DViewEditing) return false;
        return commit(context, id, value);
      });
  auiManager->AddPane(layoutPropertiesPanel, wxAuiPaneInfo()
      .Name(kPane).Caption(_("Properties")).Right().Layer(0).Row(1).Position(0)
      .BestSize(FromDIP(wxSize(320, 500))).MinSize(FromDIP(wxSize(215, 160)))
      .CloseButton(true).Floatable(true).Resizable(true).Hide());
  layoutViewerPanel->SetLayoutSelectionHandler([this] { RefreshLayoutProperties(); });
  layoutPropertiesSubscription = guiConfigServices->LegacyConfigManager().SubscribeChanges(
      [this, hadDimensions = false](ConfigManager::Change change) mutable {
        if (change == ConfigManager::Change::LayoutDocument) RefreshLayoutProperties();
        if (change == ConfigManager::Change::Selection) {
          const bool hasDimensions = !guiConfigServices->LegacyConfigManager().GetSelectedDimensions().empty();
          if (hasDimensions || hadDimensions) {
            if (viewportPanel) viewportPanel->Refresh();
            if (viewport2DPanel) viewport2DPanel->Refresh();
          }
          hadDimensions = hasDimensions;
        }
        if (change == ConfigManager::Change::Dimensions) {
          if (layoutViewerPanel) layoutViewerPanel->Refresh();
          if (viewportPanel) viewportPanel->Refresh();
          if (viewport2DPanel) viewport2DPanel->Refresh();
        }
      });
}

void MainWindow::RefreshLayoutProperties() {
  if (layoutModeActive && layoutPropertiesPanel && auiManager->GetPane(kPane).IsShown())
    layoutPropertiesPanel->RequestRefresh();
}

void MainWindow::OnToggleLayoutProperties(wxCommandEvent &) {
  if (!layoutModeActive || !auiManager) return;
  auto &pane = auiManager->GetPane(kPane);
  pane.Show(!pane.IsShown());
  SaveLayoutPropertiesVisibility(pane.IsShown());
  auiManager->Update();
  UpdateViewMenuChecks();
  RefreshLayoutProperties();
}

void MainWindow::SaveLayoutPropertiesVisibility(bool shown) {
  StorePreference(*guiConfigServices, kVisibilityKey, shown ? "1" : "0");
}

void MainWindow::RestoreLayoutPropertiesVisibility(bool layoutMode) {
  const bool shown = guiConfigServices->Preferences().GetValue(kVisibilityKey).value_or("1") != "0";
  auiManager->GetPane(kPane).Show(layoutMode && shown);
}

void MainWindow::SaveLayoutWorkspacePerspective() {
  if (auiManager && layoutModeActive)
    StorePreference(*guiConfigServices, kPerspectiveKey, NormalizeAuiPerspective(auiManager->SavePerspective().utf8_string()));
}
