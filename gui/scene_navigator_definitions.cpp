// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_navigator_tabs.h"

#include "colorstore.h"
#include "configmanager.h"
#include "mainwindow.h"
#include "rigging_extra_weight_settings.h"
#include "scene_table_columns.h"
#include "table_presentation_controls.h"
#include "tables/model_columns.h"

#include <algorithm>
#include <wx/bmpbuttn.h>
#include <wx/dataview.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>
#include <wx/textdlg.h>
#include <wx/wupdlock.h>

namespace gui::organization {
using namespace domain;
namespace {

auto Identity(const Definition &row) {
  return std::pair{row.membership, row.reference.uuid};
}

} // namespace

DefinitionTab::DefinitionTab(wxWindow *parent, MainWindow &owner, ConfigManager &config,
                             IGuiPreferencesService &preferences, OrganizationKind kind)
    : wxPanel(parent), owner_(owner), config_(config), kind_(kind) {
  auto *layout = new wxBoxSizer(wxVERTICAL);
  const auto tableId = kind_ == OrganizationKind::Class ? perastage::tables::Id::Classes
                                                       : perastage::tables::Id::Positions;
  search_ = new wxSearchCtrl(this, wxID_ANY);
  search_->SetDescriptiveText(_("Search"));
  search_->ShowCancelButton(true);
  layout->Add(search_, 0, wxEXPAND | wxALL, FromDIP(4));
  list_ = new wxDataViewListCtrl(this, wxID_ANY);
  auto *store = new ColorfulDataViewListStore();
  list_->AssociateModel(store);
  store->DecRef();
  using Field = OrganizationTableColumns::Column;
  store->SetColumnSortMode(static_cast<unsigned>(Field::Members), DataViewSort::Mode::Integer);
  store->SetColumnSortMode(static_cast<unsigned>(Field::Name), DataViewSort::Mode::NaturalText);
  scene_tables::AppendColumns(*list_, tableId, scene_tables::Labels(tableId), true);
  scene_tables::AddTablePresentationControls(*layout, *list_, tableId, preferences);
  layout->Add(list_, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(4));
  details_ = new wxStaticText(this, wxID_ANY, {}, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  layout->Add(details_, 0, wxEXPAND | wxALL, FromDIP(4));
  actions_ = AddActionBar(*this, *layout, _("Add"), _("Delete"),
      [this] { Run(Add); }, [this] { Run(Rename); }, [this] { Run(Delete); },
      [this] { ShowActions(true); });
  SetSizer(layout);

  search_->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { Rebuild(); });
  search_->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent &) { search_->Clear(); });
  list_->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent &) {
    if (!rebuilding_) {
      if (const auto *row = Selected())
        selection_ = Identity(*row);
      UpdateActions();
    }
  });
  list_->Bind(wxEVT_DATAVIEW_ITEM_CONTEXT_MENU, [this](wxDataViewEvent &event) {
    if (event.GetItem().IsOk())
      list_->Select(event.GetItem());
    ShowActions();
  });
  list_->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, [this](wxDataViewEvent &) { Run(Rename); });
}

void DefinitionTab::SetRows(std::vector<Definition> rows, bool reset) {
  if (reset) {
    selection_.reset();
    search_->ChangeValue({});
  }
  rows_ = std::move(rows);
  std::ranges::sort(rows_, [](const auto &lhs, const auto &rhs) {
    if (lhs.membership != rhs.membership)
      return lhs.membership < rhs.membership;
    return DefinitionLabel(lhs).CmpNoCase(DefinitionLabel(rhs)) < 0;
  });
  needsRebuild_ = true;
  if (IsShownOnScreen())
    Rebuild();
}

void DefinitionTab::Rebuild() {
  needsRebuild_ = false;
  wxWindowUpdateLocker lock(list_);
  rebuilding_ = true;
  list_->DeleteAllItems();
  const auto filter = search_->GetValue().Lower();
  for (std::size_t index = 0; index < rows_.size(); ++index) {
    const auto &row = rows_[index];
    const auto label = DefinitionLabel(row);
    const auto fullId = wxString::FromUTF8(row.reference.uuid);
    if (!filter.empty() && !label.Lower().Contains(filter) && !fullId.Lower().Contains(filter))
      continue;
    wxVector<wxVariant> cells;
    cells.push_back(label);
    cells.push_back(wxString::Format("%zu", row.members.size() + row.retainedMembers));
    cells.push_back(row.membership == Membership::Definition || row.membership == Membership::Missing
                        ? fullId : wxString{});
    list_->AppendItem(cells, static_cast<wxUIntPtr>(index));
    if (selection_ == Identity(row))
      list_->SelectRow(list_->GetItemCount() - 1);
  }
  rebuilding_ = false;
  UpdateActions();
}

const Definition *DefinitionTab::Selected() const {
  const auto item = list_->GetSelection();
  if (!item.IsOk())
    return nullptr;
  const auto index = list_->GetItemData(item);
  return index < rows_.size() ? &rows_[index] : nullptr;
}

void DefinitionTab::UpdateActions() {
  if (needsRebuild_) {
    if (IsShownOnScreen())
      Rebuild();
    return;
  }
  const auto *selected = Selected();
  const bool definition = selected && selected->membership == Membership::Definition;
  actions_.rename->Enable(definition);
  actions_.remove->Enable(definition && selected->members.empty() && !selected->retainedMembers);
  wxString details;
  if (const auto *row = Selected()) {
    if (row->membership == Membership::Definition || row->membership == Membership::Missing)
      details = wxString::FromUTF8(row->reference.uuid);
    if (row->retainedMembers) {
      if (!details.empty())
        details += ", ";
      details += wxString::Format(_("Retained MVR references: %zu"), row->retainedMembers);
    }
  } else {
    details = _("Select a definition to manage its members");
  }
  details_->SetLabel(details);
  details_->SetToolTip(details);
}

void DefinitionTab::ShowActions(bool fromButton) {
  const auto *selected = Selected();
  const bool definition = selected && selected->membership == Membership::Definition;
  const bool anySelected = !config_.GetSelectedFixtures().empty() || !config_.GetSelectedTrusses().empty() ||
      !config_.GetSelectedSupports().empty() || !config_.GetSelectedSceneObjects().empty() ||
      !config_.GetSelectedGroupObjects().empty();
  wxMenu menu;
  menu.Append(static_cast<int>(wxID_HIGHEST) + Summary + 1, _("View Members..."));
  menu.Enable(static_cast<int>(wxID_HIGHEST) + Summary + 1, selected != nullptr);
  menu.Append(static_cast<int>(wxID_HIGHEST) + SelectMembers + 1, _("Select Members"), _("Replace the scene selection with editable members"));
  menu.Append(static_cast<int>(wxID_HIGHEST) + Assign + 1, _("Assign Scene Selection"), _("Select eligible objects in the scene and a destination here"));
  menu.Enable(static_cast<int>(wxID_HIGHEST) + SelectMembers + 1, selected && !selected->members.empty());
  const bool eligible = kind_ == OrganizationKind::Class ||
      (config_.GetSelectedSceneObjects().empty() && config_.GetSelectedGroupObjects().empty());
  menu.Enable(static_cast<int>(wxID_HIGHEST) + Assign + 1, anySelected && eligible && selected &&
      (definition || selected->membership == Membership::Unassigned));
  menu.Bind(wxEVT_MENU, [this](wxCommandEvent &event) {
    Run(static_cast<Action>(event.GetId() - wxID_HIGHEST - 1));
  }, static_cast<int>(wxID_HIGHEST) + Summary + 1, static_cast<int>(wxID_HIGHEST) + Assign + 1);
  AddSceneVisibilityActions(menu, config_);
  PopupMenu(&menu, fromButton ? actions_.menu->GetRect().GetBottomLeft() : wxDefaultPosition);
}

void DefinitionTab::Run(Action action) {
  const auto epoch = config_.GetSceneEpoch();
  const auto revision = config_.GetRenderRevision();
  const auto *selected = Selected();
  if (action != Add && !selected)
    return;
  const auto ref = selected ? selected->reference : OrganizationReference{kind_, {}};
  if (action == Summary || action == SelectMembers || action == Assign) {
    auto snapshot = BuildMembership(config_.GetScene());
    const auto &rows = kind_ == OrganizationKind::Class ? snapshot.classes : snapshot.positions;
    const auto row = std::ranges::find(rows, Identity(*selected), Identity);
    if (row == rows.end())
      return;
    if (action == Summary)
      ShowMembers(*this, config_.GetScene(), DefinitionLabel(*row), row->members, row->retainedMembers);
    else if (action == SelectMembers)
      owner_.RefreshAfterToolSelectionUpdate(MakeSelection(row->members));
    else if (row->membership == Membership::Definition || row->membership == Membership::Unassigned) {
      const auto typed = SelectedObjects({config_.GetSelectedFixtures(), config_.GetSelectedTrusses(),
          config_.GetSelectedSupports(), config_.GetSelectedSceneObjects(), config_.GetSelectedGroupObjects()});
      gui::organization::Assign(this, config_, ref, typed);
    }
    return;
  }
  if (action != Add && selected->membership != Membership::Definition)
    return;
  if (action == Delete) {
    if (kind_ == OrganizationKind::Position) {
      const auto extra = RiggingExtraWeightSettings::ResolveEntries(config_.GetScene(),
          RiggingExtraWeightSettings::ParseEntries(config_.GetValue(RiggingExtraWeightSettings::ConfigKey())));
      const PositionKey key{PositionState::Resolved, ref.uuid};
      if (extra.storageKeys.contains(key) || extra.blocked.contains(key)) {
        wxMessageBox(_("Remove or resolve this hang position's extra weight before deleting it."),
                     _("Hang Positions"), wxOK | wxICON_INFORMATION, this);
        return;
      }
    }
    if (wxMessageBox(_("Delete the selected definition?"), _("Scene Navigator"),
                     wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES ||
        config_.GetSceneEpoch() != epoch || config_.GetRenderRevision() != revision)
      return;
    Edit(this, config_, _("Delete definition"),
        [&](MvrScene &scene, const BeforeChange &before) { return EraseUnused(scene, ref, before); });
    return;
  }

  wxTextEntryDialog dialog(this, _("Name"), action == Add ? _("Add definition") : _("Rename definition"),
                           selected && action == Rename ? wxString::FromUTF8(selected->name.value_or("")) : wxString{});
  if (dialog.ShowModal() != wxID_OK || config_.GetSceneEpoch() != epoch ||
      config_.GetRenderRevision() != revision)
    return;
  const auto name = std::string(dialog.GetValue().Trim().Trim(false).ToUTF8());
  auto extras = RiggingExtraWeightSettings::ParseEntries(config_.GetValue(RiggingExtraWeightSettings::ConfigKey()));
  std::optional<std::string> updatedExtras;
  if (kind_ == OrganizationKind::Position && action == Rename) {
    const auto resolved = RiggingExtraWeightSettings::ResolveEntries(config_.GetScene(), extras);
    if (resolved.blocked.contains({PositionState::Resolved, ref.uuid})) {
      wxMessageBox(_("Resolve the ambiguous extra weight in Rigging before renaming this hang position."),
                   _("Hang Positions"), wxOK | wxICON_WARNING, this);
      return;
    }
    if (RiggingExtraWeightSettings::BindLegacyEntry(config_.GetScene(), extras, ref.uuid))
      updatedExtras = RiggingExtraWeightSettings::SerializeEntries(extras);
  }
  const auto result = Edit(this, config_, action == Add ? _("Add definition") : _("Rename definition"),
      [&](MvrScene &scene, const BeforeChange &before) {
        return action == Add ? domain::Create(scene, kind_, name, before)
                             : domain::Rename(scene, ref, name, before);
      }, [&] {
        if (updatedExtras)
          config_.SetValue(RiggingExtraWeightSettings::ConfigKey(), *updatedExtras);
      });
  if (result.status == Status::Changed) {
    selection_ = std::pair{Membership::Definition, result.uuid};
    if (action == Rename)
      owner_.RefreshAfterPublishedSceneUpdate(false);
  }
}

} // namespace gui::organization
