// This file is part of Perastage. License: GPL-3.0-or-later.
#include "dimension_table.h"

#include "dimension_project.h"
#include "dimension_properties.h"
#include "guiconfigservices.h"
#include "mainwindow.h"
#include "scene_table_columns.h"
#include "table_presentation_controls.h"
#include "../viewer_common/dimension_snapshot.h"

#include <wx/dataview.h>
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
  explicit Store(ConfigManager &config) : config(config) {}
  ConfigManager &config;
  std::vector<dimensions::LinearDimension> records;

  bool SetValueByRow(const wxVariant &value, unsigned row, unsigned column) override {
    if (row >= records.size() || value.GetType() != "string") return false;
    wxVariant previous;
    GetValueByRow(previous, row, column);
    if (previous == value) return true;
    const std::array ids{records[row].id};
    return dimension_properties::Apply(config, ids, column, value.GetString()) &&
           wxDataViewListStore::SetValueByRow(value, row, column);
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
    return wxDataViewListStore::Compare(first, second, column, ascending);
  }
};

class Table final : public wxPanel {
public:
  Table(wxWindow &parent, IGuiConfigServices &services)
      : wxPanel(&parent), config_(services.LegacyConfigManager()),
        view_(new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_MULTIPLE)),
        store_(new Store(config_)) {
    auto *sizer = new wxBoxSizer(wxVERTICAL);
    view_->AssociateModel(store_);
    store_->DecRef();
    scene_tables::AppendColumns(*view_, kTable, scene_tables::Labels(kTable, {}), true);
    scene_tables::AddTablePresentationControls(*sizer, *view_, kTable, services.Preferences());
    sizer->Add(view_, 1, wxEXPAND);
    SetSizer(sizer);
    view_->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent &) {
      if (syncing_ || !IsShownOnScreen()) return;
      wxDataViewItemArray selected;
      view_->GetSelections(selected);
      std::vector<std::string> ids;
      for (const auto &item : selected) ids.push_back(store_->Record(item).id);
      if (!ids.empty() && !config_.GetOrderedSelection().empty())
        if (auto *main = MainWindow::Instance()) main->RefreshAfterToolSelectionUpdate({});
      config_.SetSelectedDimensions(std::move(ids));
    });
    view_->Bind(wxEVT_DATAVIEW_ITEM_START_EDITING, [this](wxDataViewEvent &event) {
      if (!dimensions::Editable(config_, store_->Record(event.GetItem()))) event.Veto();
    });
    view_->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, [this](wxDataViewEvent &event) {
      if (!event.GetItem().IsOk()) return;
      const auto *column = event.GetDataViewColumn();
      if (!column) return;
      const auto &record = store_->Record(event.GetItem());
      const std::array ids{record.id};
      const auto snapshot = config_.GetValue(dimensions::kProjectKey);
      const auto epoch = config_.GetSceneEpoch();
      const auto current = [&] {
        return config_.GetSceneEpoch() == epoch && config_.GetValue(dimensions::kProjectKey) == snapshot;
      };
      const auto field = column->GetModelColumn();
      if (dimensions::Editable(config_, record) && field == fields::Layer) {
        const auto sheet = dimension_properties::Read(config_, ids);
        const auto &options = std::get<properties::ReferenceChoice>(sheet.sections.front().rows[1].value);
        wxArrayString choices;
        for (const auto &option : options.options) choices.Add(option.label);
        wxSingleChoiceDialog dialog(this, _("Layer"), _("Dimension Properties"), choices);
        if (dialog.ShowModal() == wxID_OK && current()) {
          const auto &option = options.options[dialog.GetSelection()];
          if (option.id) dimension_properties::Apply(config_, ids, field, properties::ReferenceSelection{*option.id});
        }
      } else if (dimensions::Editable(config_, record) && (field == fields::TextColor || field == fields::LineColor)) {
        const auto color = field == fields::TextColor ? record.textColor : record.lineColor;
        wxColourData data;
        data.SetColour(wxColour(color[0], color[1], color[2]));
        wxColourDialog dialog(this, &data);
        if (dialog.ShowModal() == wxID_OK && current())
          dimension_properties::Apply(config_, ids, field, dialog.GetColourData().GetColour());
      } else if (column->GetRenderer()->GetMode() != wxDATAVIEW_CELL_EDITABLE) {
        if (auto *main = MainWindow::Instance()) main->ShowSceneObjectProperties();
      }
    });
    subscription_ = config_.SubscribeChanges([this](ConfigManager::Change change) {
      using Change = ConfigManager::Change;
      if (change == Change::TransformPreview || change == Change::LayoutDocument) return;
      QueueRefresh(change != Change::Selection);
    });
    QueueRefresh(true);
  }

  ~Table() override { config_.UnsubscribeChanges(subscription_); }

private:
  void QueueRefresh(bool rebuild) {
    rebuild_ |= rebuild;
    if (pending_) return;
    pending_ = true;
    CallAfter([this] {
      pending_ = false;
      syncing_ = true;
      if (std::exchange(rebuild_, false)) {
        view_->DeleteAllItems();
        store_->records = viewer_common::DimensionSnapshot(config_).records;
        for (std::size_t row = 0; row < store_->records.size(); ++row) {
          wxVector<wxVariant> cells;
          for (int field = 0; field < fields::Count; ++field)
            cells.push_back(wxVariant(dimension_properties::CellText(config_, store_->records[row], field)));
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

wxPanel *CreateDimensionTable(wxWindow &parent, IGuiConfigServices &services) {
  return new Table(parent, services);
}
} // namespace gui
