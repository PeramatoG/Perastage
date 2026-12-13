/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "layoutlegendeditdialog.h"
#include "document_font_choice.h"

#include "layout_content_dialog.h"
#include "configmanager.h"
#include "guiconfigservices.h"
#include <wx/spinctrl.h>
#include <unordered_map>

namespace {
enum GridColumn {
  kColType = 0,
  kColVisible,
  kColBottom,
  kColFront,
  kColSide,
  kColCustomName,
  kColCount,
};

wxString BoolCellValue(bool value) {
  // wxGrid bool editor expects "1" for true and empty string for false.
  // Using "0" can trigger assertions in debug wxWidgets builds.
  return value ? "1" : "";
}
}

LayoutLegendEditDialog::LayoutLegendEditDialog(
    wxWindow *parent, const layouts::LayoutDefinition &page, const layouts::LayoutLegendDefinition &legend,
    const std::vector<SharedLayoutLegendItem> &availableItems)
    : wxDialog(parent, wxID_ANY, _("Edit Legend"), wxDefaultPosition,
               wxSize(860, 520), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
  options_ = legend.options;
  // Retain unavailable rows, manual order and overrides across source edits.
  std::unordered_map<std::string, bool> seen;
  for (const auto &item : legend.itemSettings) {
    rows_.push_back({item.typeName, item.visible, item.showBottomSymbol,
                     item.showFrontSymbol, item.showSideSymbol, item.customName});
    seen[item.typeName] = true;
  }
  for (const auto &item : availableItems)
    if (!item.diagnostic && !seen.contains(item.typeName))
      rows_.push_back({item.typeName});

  initialRows_ = rows_;
  authoredRows_ = legend.itemSettings.size();
  auto *mainSizer = new wxBoxSizer(wxVERTICAL);
  auto *sources = new wxBoxSizer(wxHORIZONTAL);
  auto *source = new wxChoice(this, wxID_ANY);
  source->Append(_("Entire project"));
  source->Append(_("Linked viewport"));
  source->Append(_("Custom filters"));
  if (options_.source == layouts::LegendSource::Unknown)
    source->Append(_("Unknown source"));
  source->SetSelection(static_cast<int>(options_.source));
  auto *views = new wxChoice(this, wxID_ANY);
  views->Append(options_.viewport.id > 0 ? _("Source viewport is missing") : _("Choose a 2D viewport"));
  views->SetSelection(0);
  std::vector<int> ids{0};
  for (const auto &view : page.view2dViews) {
    const int index = views->Append(wxString::Format(_("2D View #%d"), view.id));
    ids.push_back(view.id);
    if (!options_.ambiguous && view.id == options_.viewport.id) views->SetSelection(index);
  }
  auto *filters = new wxButton(this, wxID_ANY, _("Content filters"));
  auto sync = [this, source, views, filters] {
    options_.source = static_cast<layouts::LegendSource>(source->GetSelection());
    views->Enable(options_.source == layouts::LegendSource::Viewport);
    filters->Enable(options_.source == layouts::LegendSource::Custom);
  };
  sync();
  source->Bind(wxEVT_CHOICE, [sync](wxCommandEvent &) { sync(); });
  views->Bind(wxEVT_CHOICE, [this, ids](wxCommandEvent &event) {
    options_.viewport.id = ids.at(event.GetSelection());
    options_.ambiguous = false;
  });
  filters->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
    EditLayoutContent(this, GetDefaultGuiConfigServices().LegacyConfigManager().GetScene(),
                      options_.filter);
  });
  sources->Add(source, 1, wxRIGHT, 8);
  sources->Add(views, 1, wxRIGHT, 8);
  sources->Add(filters);
  mainSizer->Add(sources, 0, wxEXPAND | wxALL, 10);

  auto *columns = new wxBoxSizer(wxHORIZONTAL);
  auto column = [&](const wxString &name, bool layouts::LegendOptions::*field) {
    auto *check = new wxCheckBox(this, wxID_ANY, name);
    check->SetValue(options_.*field);
    check->Bind(wxEVT_CHECKBOX, [this, field](wxCommandEvent &event) {
      options_.*field = event.IsChecked();
    });
    columns->Add(check, 0, wxRIGHT, 12);
  };
  column(_("Quantity"), &layouts::LegendOptions::quantity);
  column(_("Manufacturer"), &layouts::LegendOptions::manufacturer);
  column(_("DMX mode"), &layouts::LegendOptions::mode);
  column(_("Total quantity"), &layouts::LegendOptions::total);
  mainSizer->Add(columns, 0, wxLEFT | wxRIGHT, 10);
  auto *sizes = new wxBoxSizer(wxHORIZONTAL);
  auto size = [&](const wxString &name, double layouts::LegendOptions::*field, int limit) {
    sizes->Add(new wxStaticText(this, wxID_ANY, name), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    auto *spin = new wxSpinCtrlDouble(this, wxID_ANY, {}, wxDefaultPosition,
        FromDIP(wxSize(84, -1)), wxSP_ARROW_KEYS, 0, limit, options_.*field, 1);
    spin->SetDigits(1);
    sizes->Add(spin, 0, wxRIGHT, 12);
    Bind(wxEVT_BUTTON, [this, spin, field](wxCommandEvent &event) {
      options_.*field = spin->GetValue() < 1 ? 0 : spin->GetValue();
      event.Skip();
    }, wxID_OK);
  };
  size(_("Text size (pt)"), &layouts::LegendOptions::textSize, 72);
  size(_("Row height (pt)"), &layouts::LegendOptions::rowHeight, 500);
  sizes->Add(new wxStaticText(this, wxID_ANY, _("0 = automatic")), 0, wxALIGN_CENTER_VERTICAL);
  mainSizer->Add(sizes, 0, wxALL, 10);
  fontChoice_ = new gui::DocumentFontChoice(this, legend.fontFamily);
  mainSizer->Add(gui::DocumentFontRow(this, fontChoice_), 0, wxEXPAND | wxALL, 10);


  showChannelColumnCheck_ =
      new wxCheckBox(this, wxID_ANY, _("Show channel count column"));
  showChannelColumnCheck_->SetValue(legend.showChannelColumn);
  mainSizer->Add(showChannelColumnCheck_, 0, wxALL, 10);

  grid_ = new wxGrid(this, wxID_ANY);
  grid_->CreateGrid(0, kColCount);
  grid_->EnableEditing(true);
  grid_->SetColLabelValue(kColType, "Type");
  grid_->SetColLabelValue(kColVisible, "Visible");
  grid_->SetColLabelValue(kColBottom, "Bottom");
  grid_->SetColLabelValue(kColFront, "Front");
  grid_->SetColLabelValue(kColSide, "Side");
  grid_->SetColLabelValue(kColCustomName, "Custom name");
  grid_->SetColFormatBool(kColVisible);
  grid_->SetColFormatBool(kColBottom);
  grid_->SetColFormatBool(kColFront);
  grid_->SetColFormatBool(kColSide);
  grid_->SetColSize(kColType, 240);
  grid_->SetColSize(kColVisible, 80);
  grid_->SetColSize(kColBottom, 80);
  grid_->SetColSize(kColFront, 80);
  grid_->SetColSize(kColSide, 80);
  grid_->SetColSize(kColCustomName, 220);
  PopulateGrid();

  mainSizer->Add(grid_, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);

  wxBoxSizer *moveSizer = new wxBoxSizer(wxHORIZONTAL);
  wxButton *upButton = new wxButton(this, wxID_ANY, _("Move Up"));
  wxButton *downButton = new wxButton(this, wxID_ANY, _("Move Down"));
  moveSizer->Add(upButton, 0, wxRIGHT, 8);
  moveSizer->Add(downButton, 0);
  mainSizer->Add(moveSizer, 0, wxLEFT | wxRIGHT | wxTOP, 10);

  mainSizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0,
                 wxEXPAND | wxALL, 10);

  upButton->Bind(wxEVT_BUTTON,
                 [this](wxCommandEvent &) { MoveSelectedRow(-1); });
  downButton->Bind(wxEVT_BUTTON,
                   [this](wxCommandEvent &) { MoveSelectedRow(1); });
  Bind(wxEVT_BUTTON,
       [this](wxCommandEvent &event) {
         if (event.GetId() == wxID_OK)
           SaveFromGrid();
         event.Skip();
       });

  SetSizerAndFit(mainSizer);
  CentreOnParent();
}

bool LayoutLegendEditDialog::GetShowChannelColumn() const {
  return showChannelColumnCheck_ ? showChannelColumnCheck_->GetValue() : true;
}

std::vector<layouts::LayoutLegendDefinition::ItemSettings>
LayoutLegendEditDialog::GetItemSettings() const {
  std::vector<layouts::LayoutLegendDefinition::ItemSettings> settings;
  settings.reserve(rows_.size());
  for (const auto &row : rows_) {
    layouts::LayoutLegendDefinition::ItemSettings item;
    item.typeName = row.typeName;
    item.visible = row.visible;
    item.showBottomSymbol = row.showBottomSymbol;
    item.showFrontSymbol = row.showFrontSymbol;
    item.showSideSymbol = row.showSideSymbol;
    item.customName = row.customName;
    settings.push_back(std::move(item));
  }
  if (rows_ == initialRows_) settings.resize(authoredRows_);
  return settings;
}

void LayoutLegendEditDialog::PopulateGrid() {
  if (!grid_)
    return;
  const int currentRows = grid_->GetNumberRows();
  if (currentRows > 0)
    grid_->DeleteRows(0, currentRows);
  if (!rows_.empty())
    grid_->AppendRows(static_cast<int>(rows_.size()));

  for (int row = 0; row < static_cast<int>(rows_.size()); ++row) {
    const RowData &data = rows_[static_cast<size_t>(row)];
    grid_->SetCellValue(row, kColType, wxString::FromUTF8(data.typeName));
    grid_->SetReadOnly(row, kColType, true);
    grid_->SetCellValue(row, kColVisible, BoolCellValue(data.visible));
    grid_->SetCellValue(row, kColBottom, BoolCellValue(data.showBottomSymbol));
    grid_->SetCellValue(row, kColFront, BoolCellValue(data.showFrontSymbol));
    grid_->SetCellValue(row, kColSide, BoolCellValue(data.showSideSymbol));
    grid_->SetCellValue(row, kColCustomName, wxString::FromUTF8(data.customName));
  }
}

void LayoutLegendEditDialog::MoveSelectedRow(int delta) {
  if (!grid_)
    return;
  SaveFromGrid();
  const int row = grid_->GetGridCursorRow();
  if (row < 0 || row >= static_cast<int>(rows_.size()))
    return;
  const int target = row + delta;
  if (target < 0 || target >= static_cast<int>(rows_.size()))
    return;
  std::swap(rows_[static_cast<size_t>(row)], rows_[static_cast<size_t>(target)]);
  PopulateGrid();
  grid_->SetGridCursor(target, grid_->GetGridCursorCol());
  grid_->MakeCellVisible(target, grid_->GetGridCursorCol());
}

void LayoutLegendEditDialog::SaveFromGrid() {
  if (!grid_)
    return;
  if (grid_->IsCellEditControlShown())
    grid_->HideCellEditControl();
  grid_->SaveEditControlValue();

  for (int row = 0; row < static_cast<int>(rows_.size()); ++row) {
    RowData &data = rows_[static_cast<size_t>(row)];
    data.visible = !grid_->GetCellValue(row, kColVisible).IsEmpty();
    data.showBottomSymbol = !grid_->GetCellValue(row, kColBottom).IsEmpty();
    data.showFrontSymbol = !grid_->GetCellValue(row, kColFront).IsEmpty();
    data.showSideSymbol = !grid_->GetCellValue(row, kColSide).IsEmpty();
    data.customName = std::string(grid_->GetCellValue(row, kColCustomName).utf8_string());
  }
}

std::string LayoutLegendEditDialog::GetFontFamily() const {
  return fontChoice_->GetReference();
}
