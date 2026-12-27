// This file is part of Perastage. License: GPL-3.0-or-later.
#include "dimension_table.h"

#include "dimension_project.h"
#include "dimension_properties.h"
#include "dataview_sort_utils.h"
#include "document_font_choice.h"
#include "guiconfigservices.h"
#include "mainwindow.h"
#include "scene_table_columns.h"
#include "table_presentation_controls.h"
#include "../viewer_common/dimension_snapshot.h"

#include <wx/dataview.h>
#include <wx/dialog.h>
#include <wx/choicdlg.h>
#include <wx/colordlg.h>
#include <wx/intl.h>
#include <wx/sizer.h>

namespace gui {
namespace {
namespace fields = dimensions::fields;
constexpr auto kTable = perastage::tables::Id::Dimensions;

class Store final : public wxDataViewListStore {
public:
  Store(ConfigManager &config, wxDataViewListCtrl &view) : config(config), view(view) {}
  ConfigManager &config;
  wxDataViewListCtrl &view;
  std::vector<dimensions::LinearDimension> records;
  std::size_t epoch = 0, generation = 0;
  std::vector<std::string> editing;
  std::string activeId;

  std::vector<std::string> Targets(const wxDataViewItem &item) const {
    if (!item.IsOk() || epoch != config.GetSceneEpoch() ||
        generation != viewer_common::DimensionSnapshot(config).generation) return {};
    wxDataViewItemArray selected;
    view.GetSelections(selected);
    if (selected.Index(item) == wxNOT_FOUND) { selected.clear(); selected.push_back(item); }
    std::vector<std::string> ids;
    for (const auto &target : selected) {
      const auto &record = Record(target);
      if (!dimensions::Editable(config, record)) return {};
      ids.push_back(record.id);
    }
    return ids;
  }

  bool BeginEdit(const wxDataViewItem &item) {
    editing = Targets(item);
    if (editing.empty()) return false;
    activeId = Record(item).id;
    return true;
  }

  bool SetValueByRow(const wxVariant &value, unsigned row, unsigned column) override {
    if (row >= records.size()) return false;
    const auto ids = Targets(GetItem(row));
    if (ids.empty()) return false;
    // The Dimensions notification rebuilds all dependent cells from the document.
    if (column == fields::Visible && value.GetType() == "bool")
      return dimension_properties::Apply(config, ids, column, value.GetBool());
    const auto *binding = perastage::tables::FindModelColumn(perastage::tables::GetSchema(kTable), column);
    if (!binding || binding->edit != perastage::tables::Edit::Direct || value.GetType() != "string")
      return false;
    if (activeId != Record(GetItem(row)).id || ids != editing) return false;
    wxVariant previous;
    GetValueByRow(previous, row, column);
    if (previous == value) return true;
    return dimension_properties::Apply(config, ids, column, value.GetString());
  }
  const dimensions::LinearDimension &Record(const wxDataViewItem &item) const {
    return records[GetItemData(item)];
  }

  int Compare(const wxDataViewItem &first, const wxDataViewItem &second,
              unsigned column, bool ascending) const override {
    const auto *binding = perastage::tables::FindModelColumn(perastage::tables::GetSchema(kTable), column);
    if (binding && binding->sort == perastage::tables::Sort::Decimal) {
      const auto a = dimension_properties::SortNumber(Record(first), column);
      const auto b = dimension_properties::SortNumber(Record(second), column);
      if (a != b) return (a < b) == ascending ? -1 : 1;
    }
    if (binding && binding->sort == perastage::tables::Sort::NaturalText) {
      wxVariant a, b;
      GetValue(a, first, column);
      GetValue(b, second, column);
      const int order = column == fields::Visible ? int(a.GetBool()) - int(b.GetBool())
          : DataViewSort::CompareNaturalText(a.GetString(), b.GetString());
      if (order) return ascending ? order : -order;
    }
    const int tie = Record(first).id.compare(Record(second).id);
    return ascending ? tie : -tie;
  }
};

class Table final : public wxPanel {
public:
  Table(wxWindow &parent, IGuiConfigServices &services)
      : wxPanel(&parent), config_(services.LegacyConfigManager()),
        view_(new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_MULTIPLE)),
        store_(new Store(config_, *view_)) {
    auto *sizer = new wxBoxSizer(wxVERTICAL);
    view_->AssociateModel(store_);
    store_->DecRef();
    scene_tables::AppendColumns(*view_, kTable, Labels(), true);
    scene_tables::AddTablePresentationControls(*sizer, *view_, kTable, services.Preferences());
    sizer->Add(view_, 1, wxEXPAND);
    SetSizer(sizer);
    view_->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent &) {
      if (syncing_ || !IsShownOnScreen()) return;
      wxDataViewItemArray selected;
      view_->GetSelections(selected);
      std::vector<std::string> ids;
      for (const auto &item : selected) ids.push_back(store_->Record(item).id);
      auto *main = MainWindow::Instance();
      const bool reveal = !ids.empty() && ids != config_.GetSelectedDimensions();
      if (main && !ids.empty() && !config_.GetOrderedSelection().empty())
        main->RefreshAfterToolSelectionUpdate({});
      config_.SetSelectedDimensions(std::move(ids));
      if (main && reveal) main->ShowSceneObjectProperties();
    });
    view_->Bind(wxEVT_DATAVIEW_ITEM_START_EDITING, [this](wxDataViewEvent &event) {
      if (!store_->BeginEdit(event.GetItem())) event.Veto();
    });
    view_->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, [this](wxDataViewEvent &event) {
      if (!event.GetItem().IsOk()) return;
      const auto *column = event.GetDataViewColumn();
      if (!column) return;
      const auto field = column->GetModelColumn();
      const auto ids = store_->Targets(event.GetItem());
      if (ids.empty() || field == fields::Visible || column->GetRenderer()->GetMode() == wxDATAVIEW_CELL_EDITABLE)
        return;
      const auto record = store_->Record(event.GetItem());
      const auto snapshot = config_.GetValue(dimensions::kProjectKey);
      const auto epoch = config_.GetSceneEpoch();
      const auto selection = config_.GetSelectionRevision();
      const auto current = [&] {
        return config_.GetSceneEpoch() == epoch && config_.GetSelectionRevision() == selection &&
               config_.GetValue(dimensions::kProjectKey) == snapshot;
      };
      if (field == fields::Font) {
        wxDialog dialog(this, wxID_ANY, _("Font family"));
        auto *choice = new DocumentFontChoice(&dialog, record.font);
        auto *layout = new wxBoxSizer(wxVERTICAL);
        layout->Add(DocumentFontRow(&dialog, choice), 0, wxEXPAND | wxALL, FromDIP(8));
        layout->Add(dialog.CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, FromDIP(8));
        dialog.SetSizerAndFit(layout);
        if (dialog.ShowModal() == wxID_OK && current())
          dimension_properties::Apply(config_, ids, field, properties::Font{choice->GetReference(), false, false});
      } else if (field == fields::TextColor || field == fields::LineColor) {
        const auto color = field == fields::TextColor ? record.textColor : record.lineColor;
        wxColourData data;
        data.SetColour(wxColour(color[0], color[1], color[2]));
        wxColourDialog dialog(this, &data);
        if (dialog.ShowModal() == wxID_OK && current())
          dimension_properties::Apply(config_, ids, field, dialog.GetColourData().GetColour());
      } else if (field == fields::Uuid) {
        if (auto *main = MainWindow::Instance()) main->ShowSceneObjectProperties();
      } else {
        const auto sheet = dimension_properties::Read(config_, std::span(&record.id, 1));
        for (const auto &section : sheet.sections) for (const auto &row : section.rows) {
          if (row.id != static_cast<int>(field) || !row.editable) continue;
          wxArrayString choices;
          int initial = 0;
          const auto *reference = std::get_if<properties::ReferenceChoice>(&row.value);
          if (reference) {
            for (const auto &option : reference->options) {
              if (option.id == reference->selected) initial = static_cast<int>(choices.size());
              choices.Add(option.label);
            }
          } else if (const auto *choice = std::get_if<properties::Choice>(&row.value)) {
            for (const auto &option : choice->options) choices.Add(option);
            initial = choice->selected;
          } else return;
          wxSingleChoiceDialog dialog(this, row.label, _("Dimension Properties"), choices);
          dialog.SetSelection(initial);
          if (dialog.ShowModal() != wxID_OK || !current()) return;
          const auto selected = dialog.GetSelection();
          if (selected < 0) return;
          if (reference) {
            const auto &option = reference->options[selected];
            if (option.id) dimension_properties::Apply(config_, ids, field, properties::ReferenceSelection{*option.id});
          } else {
            dimension_properties::Apply(config_, ids, field, properties::Choice{{}, selected});
          }
          return;
        }
      }
    });
    subscription_ = config_.SubscribeChanges([this](ConfigManager::Change change) {
      using Change = ConfigManager::Change;
      if (change == Change::TransformPreview || change == Change::LayoutDocument) return;
      QueueRefresh(change != Change::Selection);
    });
    QueueRefresh(true);
  }

  wxDataViewListCtrl *Control() const { return view_; }
  ~Table() override { config_.UnsubscribeChanges(subscription_); }

private:
  std::vector<wxString> Labels() const {
    return scene_tables::Labels(kTable, Units::ParseDistanceUnitSystem(
        config_.GetValue("ui_distance_unit_system")));
  }

  void QueueRefresh(bool rebuild) {
    rebuild_ |= rebuild;
    if (pending_) return;
    pending_ = true;
    CallAfter([this] {
      pending_ = false;
      syncing_ = true;
      if (std::exchange(rebuild_, false)) {
        const auto labels = Labels();
        for (unsigned i = 0; i < view_->GetColumnCount(); ++i) {
          auto *column = view_->GetColumn(i);
          if (column->GetModelColumn() == fields::Distance)
            column->SetTitle(labels.at(fields::Distance));
        }
        view_->DeleteAllItems();
        store_->epoch = config_.GetSceneEpoch();
        const auto &snapshot = viewer_common::DimensionSnapshot(config_);
        store_->generation = snapshot.generation;
        store_->records = snapshot.records;
        store_->editing.clear();
        for (std::size_t row = 0; row < store_->records.size(); ++row) {
          wxVector<wxVariant> cells;
          for (int field = 0; field < fields::Count; ++field)
            cells.push_back(field == fields::Visible ? wxVariant(store_->records[row].visible) :
                wxVariant(dimension_properties::CellText(config_, store_->records[row], field)));
          view_->AppendItem(cells, row);
        }
      }
      const auto selected = config_.GetSelectedDimensions();
      wxDataViewItemArray items;
      for (std::size_t row = 0; row < store_->records.size(); ++row)
        if (std::ranges::find(selected, store_->records[row].id) != selected.end())
          items.push_back(view_->RowToItem(row));
      view_->SetSelections(items);
      syncing_ = false;
    });
  }

  ConfigManager &config_;
  wxDataViewListCtrl *view_;
  Store *store_;
  std::size_t subscription_ = 0;
  bool pending_ = false, rebuild_ = false, syncing_ = false;
};
} // namespace

wxDataViewListCtrl *DimensionTableCtrl(wxPanel &panel) {
  return static_cast<Table &>(panel).Control();
}

wxPanel *CreateDimensionTable(wxWindow &parent, IGuiConfigServices &services) {
  return new Table(parent, services);
}
} // namespace gui
