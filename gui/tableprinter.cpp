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
#include "tableprinter.h"
#include "table_export_columns.h"
#include "columnselectiondialog.h"
#include "configmanager.h"
#include <wx/dataview.h>
#include <wx/html/htmprint.h>
#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <algorithm>
#include "csv_table_export.h"
#include "scene_table_columns.h"
#include <wx/button.h>
#include <wx/checklst.h>
#include <wx/dirdlg.h>
#include <wx/stattext.h>
#include <wx/sizer.h>

namespace TablePrinter {

namespace {
std::vector<int> SelectExportFields(wxWindow *parent, TableType type, ConfigManager &cfg,
                                    const std::vector<wxString> &titles) {
    const auto fields = ExportFields(type);
    std::vector<std::string> labels;
    for (const auto &field : fields) {
        if (field.modelIndex < 0 || static_cast<std::size_t>(field.modelIndex) >= titles.size())
            return {};
        labels.emplace_back(titles[field.modelIndex].ToUTF8());
    }
    std::vector<std::string> saved;
    switch (type) {
    case TableType::Fixtures: saved = cfg.GetFixturePrintColumns(); break;
    case TableType::Trusses: saved = cfg.GetTrussPrintColumns(); break;
    case TableType::Supports: saved = cfg.GetSupportPrintColumns(); break;
    case TableType::SceneObjects: saved = cfg.GetSceneObjectPrintColumns(); break;
    default: break;
    }
    std::vector<int> initial;
    for (int modelIndex : ResolveExportPreferences(type, titles, saved)) {
        const auto field = std::find_if(fields.begin(), fields.end(), [&](const auto &binding) {
            return binding.modelIndex == modelIndex;
        });
        if (field != fields.end())
            initial.push_back(static_cast<int>(field - fields.begin()));
    }
    if (initial.empty()) {
        for (std::size_t i = 0; i < fields.size(); ++i)
            if (std::string_view(fields[i].id) != "class.reference" &&
                std::string_view(fields[i].id) != "group.reference")
                initial.push_back(static_cast<int>(i));
    }
    ColumnSelectionDialog dialog(parent, labels, initial);
    if (dialog.ShowModal() != wxID_OK)
        return {};
    auto selected = dialog.GetSelectedColumns();
    if (selected.empty())
        return {};
    saved.clear();
    for (int &column : selected) {
        if (column < 0 || static_cast<std::size_t>(column) >= fields.size())
            return {};
        saved.emplace_back(fields[column].id);
        column = fields[column].modelIndex;
    }
    switch (type) {
    case TableType::Fixtures: cfg.SetFixturePrintColumns(saved); break;
    case TableType::Trusses: cfg.SetTrussPrintColumns(saved); break;
    case TableType::Supports: cfg.SetSupportPrintColumns(saved); break;
    case TableType::SceneObjects: cfg.SetSceneObjectPrintColumns(saved); break;
    default: break;
    }
    return selected;
}
} // namespace

void Print(wxWindow *parent, wxDataViewListCtrl *table, TableType type,
           ConfigManager &cfg, const std::vector<wxString> &modelTitles) {
    if (!table || !table->GetStore())
        return;
    const auto titles = modelTitles;
    const auto fields = DescribeExportColumns(modelTitles, SelectExportFields(parent, type, cfg, titles));
    if (fields.empty())
        return;

    static wxHtmlEasyPrinting printer("Table Printer", parent);
    printer.SetParentWindow(parent);
    printer.SetStandardFonts(8, "Helvetica", "Courier");
    auto *pageSetup = printer.GetPageSetupData();
    pageSetup->SetMarginTopLeft(wxPoint(5, 5));
    pageSetup->SetMarginBottomRight(wxPoint(5, 5));

    auto EscapeHtml = [](const wxString &text) {
        wxString s(text);
        s.Replace("&", "&amp;");
        s.Replace("<", "&lt;");
        s.Replace(">", "&gt;");
        s.Replace("\"", "&quot;");
        return s;
    };

    wxString html;
    html << "<html><body style=\"margin:5px;\">";
    html << "<table border=\"1\" cellspacing=\"0\" cellpadding=\"2\" style=\"border-collapse:collapse;\">";

    html << "<tr bgcolor=\"#C8C8C8\">";
    for (const auto &field : fields)
        html << "<th style=\"white-space:nowrap;\">" << EscapeHtml(field.title) << "</th>";
    html << "</tr>";

    for (unsigned int r = 0; r < table->GetItemCount(); ++r) {
        html << wxString::Format("<tr bgcolor=\"%s\">", (r % 2 == 0) ? "#F2F2F2" : "#FFFFFF");
        for (const auto &field : fields) {
            wxVariant val;
            table->GetValue(val, r, field.modelIndex);
            html << "<td style=\"white-space:nowrap;\">" << EscapeHtml(val.GetString()) << "</td>";
        }
        html << "</tr>";
    }

    html << "</table></body></html>";

    printer.PreviewText(html);
}

void ExportCSV(wxWindow *parent, wxDataViewListCtrl *table, TableType type,
               ConfigManager &cfg, const std::vector<wxString> &modelTitles, const std::string &project) {
    if (!table || !table->GetStore())
        return;
    const auto titles = modelTitles;
    const auto selected = SelectExportFields(parent, type, cfg, titles);
    if (selected.empty())
        return;

    wxFileDialog saveDlg(parent, _("Export CSV"), "", CsvName(type, wxString::FromUTF8(project)), "CSV files (*.csv)|*.csv|All files (*.*)|*.*",
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (saveDlg.ShowModal() != wxID_OK)
        return;

    const auto fields = DescribeExportColumns(modelTitles, selected);
    if (fields.empty())
        return;

    if (!WriteCsv(saveDlg.GetPath(), *table, fields)) {
        wxMessageBox(_("Failed to save file."), _("Export CSV"), wxOK | wxICON_ERROR, parent);
        return;
    }
    wxMessageBox(_("CSV exported successfully."), _("Export CSV"), wxOK | wxICON_INFORMATION, parent);
}

void ChooseCsvTables(wxWindow *parent, ConfigManager &cfg, const std::string &project,
                     const std::vector<CsvTable> &tables) {
    wxDialog dialog(parent, wxID_ANY, _("Export CSV"));
    auto *layout = new wxBoxSizer(wxVERTICAL);
    auto *list = new wxCheckListBox(&dialog, wxID_ANY);
    for (const auto &table : tables)
        list->Check(list->Append(gui::scene_tables::Title(table.type)), table.active);
    const int gap = dialog.FromDIP(8);
    layout->Add(new wxStaticText(&dialog, wxID_ANY, _("Multiple tables include all project rows and columns.")),
                0, wxALL, gap);
    layout->Add(list, 1, wxEXPAND | wxLEFT | wxRIGHT, gap);
    auto *buttons = new wxBoxSizer(wxHORIZONTAL);
    auto *all = new wxButton(&dialog, wxID_ANY, _("Select All"));
    auto *none = new wxButton(&dialog, wxID_ANY, _("Deselect All"));
    buttons->Add(all, 0, wxRIGHT, gap);
    buttons->Add(none);
    layout->Add(buttons, 0, wxALL, gap);
    layout->Add(dialog.CreateButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, gap);
    dialog.SetSizerAndFit(layout);
    const auto refresh = [&] {
        wxArrayInt checked;
        dialog.FindWindow(wxID_OK)->Enable(list->GetCheckedItems(checked) > 0);
    };
    list->Bind(wxEVT_CHECKLISTBOX, [&](wxCommandEvent &) { refresh(); });
    for (auto *button : {all, none})
        button->Bind(wxEVT_BUTTON, [&, button](wxCommandEvent &) {
            for (unsigned i = 0; i < list->GetCount(); ++i) list->Check(i, button == all);
            refresh();
        });
    refresh();
    if (dialog.ShowModal() != wxID_OK) return;
    wxArrayInt checked;
    if (!list->GetCheckedItems(checked)) return;
    if (checked.size() == 1) {
        const auto &t = tables.at(checked[0]);
        return ExportCSV(parent, t.control, t.type, cfg, t.titles, project);
    }
    wxDirDialog directory(parent, _("Export CSV"));
    if (directory.ShowModal() != wxID_OK) return;
    wxString existing, written, failed;
    const auto path = [&](const CsvTable &t) {
        return wxFileName(directory.GetPath(), CsvName(t.type, wxString::FromUTF8(project))).GetFullPath();
    };
    for (int index : checked) {
        const auto file = path(tables.at(index));
        if (wxFileExists(file)) existing += file + "\n";
    }
    if (!existing.empty() &&
        wxMessageBox(_("Replace existing files?") + wxString("\n") + existing,
                     _("Export CSV"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, parent) != wxYES)
        return;
    for (int index : checked) {
        const auto &t = tables.at(index);
        std::vector<int> columns;
        for (const auto &field : ExportFields(t.type)) columns.push_back(field.modelIndex);
        const auto file = path(t);
        const bool ok = t.control && WriteCsv(file, *t.control, DescribeExportColumns(t.titles, columns));
        (ok ? written : failed) += file + "\n";
    }
    wxString message;
    if (!written.empty()) message = _("CSV exported successfully.") + wxString("\n") + written;
    if (!failed.empty()) message += _("Failed to save file.") + wxString("\n") + failed;
    wxMessageBox(message, _("Export CSV"), wxOK | (failed.empty() ? wxICON_INFORMATION : wxICON_ERROR), parent);
}
} // namespace TablePrinter
