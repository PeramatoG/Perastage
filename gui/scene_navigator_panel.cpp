// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_panel.h"
#include "summarypanel.h"
#include "viewer2dpanel.h"
#include "viewer3dpanel.h"

#include "configmanager.h"
#include "guiconfigservices.h"
#include "layerpanel.h"
#include "mainwindow.h"
#include "scene_navigator_tabs.h"

#include <array>
#include <wx/notebook.h>
#include <wx/sizer.h>

namespace {
constexpr auto kNavigatorTabKey = "ui_scene_navigator_tab";
constexpr std::array kTabNames{"layers", "classes", "groups", "positions"};
} // namespace

SceneNavigatorPanel::SceneNavigatorPanel(MainWindow &owner, ConfigManager &config,
                                         IGuiPreferencesService &preferences)
    : wxPanel(&owner), config_(config), epoch_(config.GetSceneEpoch()) {
  using gui::organization::DefinitionTab;
  using gui::organization::GroupTab;
  using perastage::organization::OrganizationKind;
  notebook_ = new wxNotebook(this, wxID_ANY);
  layers_ = new LayerPanel(notebook_, true, &config_, gui::InitialPopulationPolicy::Deferred, true);
  classes_ = new DefinitionTab(notebook_, owner, config_, preferences, OrganizationKind::Class);
  groups_ = new GroupTab(notebook_, owner, config_);
  positions_ = new DefinitionTab(notebook_, owner, config_, preferences, OrganizationKind::Position);
  notebook_->AddPage(layers_, _("Layers"), true);
  notebook_->AddPage(classes_, _("Classes"));
  notebook_->AddPage(groups_, _("Groups"));
  notebook_->AddPage(positions_, _("Positions"));
  positions_->SetToolTip(_("Hang Positions"));
  auto *layout = new wxBoxSizer(wxVERTICAL);
  layout->Add(notebook_, 1, wxEXPAND);
  SetSizer(layout);

  if (const auto saved = preferences.GetValue(kNavigatorTabKey))
    for (std::size_t page = 0; page < kTabNames.size(); ++page)
      if (*saved == kTabNames[page])
        notebook_->ChangeSelection(page);
  notebook_->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this, &preferences](wxBookCtrlEvent &event) {
    const auto page = event.GetSelection();
    if (page >= 0 && static_cast<std::size_t>(page) < kTabNames.size())
      preferences.SetValue(kNavigatorTabKey, kTabNames[page]);
    QueueRefresh();
    event.Skip();
  });
  Bind(wxEVT_SHOW, [this](wxShowEvent &event) {
    if (event.IsShown())
      QueueRefresh();
    event.Skip();
  });
  listener_ = config_.SubscribeChanges([this](ConfigManager::Change change) {
    if (change == ConfigManager::Change::Scene) {
      definitionsDirty_ = groupsDirty_ = true;
      if (epoch_ == config_.GetSceneEpoch())
        layers_->RefreshAccessFlags();
      QueueRefresh();
    } else if (change == ConfigManager::Change::SceneAccess) {
      layers_->RefreshAccessFlags();
      classes_->RefreshAccessFlags();
      positions_->RefreshAccessFlags();
      if (notebook_->GetCurrentPage() == groups_)
        groups_->UpdateActions();
      if (auto *summary = SummaryPanel::Instance())
        summary->RefreshFixtureVisibilityStyles();
      if (auto *viewer = Viewer2DPanel::Instance(); viewer && viewer->IsShownOnScreen())
        viewer->Refresh(false);
      if (auto *viewer = Viewer3DPanel::Instance(); viewer && viewer->IsShownOnScreen())
        viewer->Refresh(false);
    } else if (change == ConfigManager::Change::Selection &&
               notebook_->GetCurrentPage() != layers_) {
      QueueRefresh();
    }
  });
}

SceneNavigatorPanel::~SceneNavigatorPanel() {
  config_.UnsubscribeChanges(listener_);
  if (LayerPanel::Instance() == layers_)
    LayerPanel::SetInstance(nullptr);
}

void SceneNavigatorPanel::ShowPositions() {
  notebook_->SetSelection(notebook_->FindPage(positions_));
  notebook_->SetFocus();
  QueueRefresh();
}

void SceneNavigatorPanel::QueueRefresh() {
  if (pending_ || !IsShown())
    return;
  pending_ = true;
  CallAfter([this] {
    pending_ = false;
    RefreshCurrentPage();
  });
}

void SceneNavigatorPanel::RefreshCurrentPage() {
  if (!IsShownOnScreen())
    return;
  const bool replaced = epoch_ != config_.GetSceneEpoch();
  if (replaced) {
    epoch_ = config_.GetSceneEpoch();
    classes_->SetRows({}, true);
    positions_->SetRows({}, true);
    groups_->Reset();
    definitionsDirty_ = groupsDirty_ = true;
  }
  auto *page = notebook_->GetCurrentPage();
  if (page == groups_) {
    if (groupsDirty_) {
      groupsDirty_ = false;
      groups_->Reload();
    } else {
      groups_->UpdateActions();
    }
  } else if (page == classes_ || page == positions_) {
    if (definitionsDirty_) {
      definitionsDirty_ = false;
      auto membership = perastage::organization::BuildMembership(config_.GetScene());
      classes_->SetRows(std::move(membership.classes), false);
      positions_->SetRows(std::move(membership.positions), false);
    } else {
      classes_->UpdateActions();
      positions_->UpdateActions();
    }
  }
}
