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
#include <fstream>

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
               ConfigManager &cfg, const std::vector<wxString> &modelTitles) {
    if (!table || !table->GetStore())
        return;
    const auto titles = modelTitles;
    const auto selected = SelectExportFields(parent, type, cfg, titles);
    if (selected.empty())
        return;

    wxFileDialog saveDlg(parent, _("Export CSV"), "", "", "CSV files (*.csv)|*.csv|All files (*.*)|*.*",
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (saveDlg.ShowModal() != wxID_OK)
        return;

    const auto fields = DescribeExportColumns(modelTitles, selected);
    if (fields.empty())
        return;

    std::ofstream file(saveDlg.GetPath().ToUTF8().data());
    if (!file)
    {
        wxMessageBox(_("Failed to save file."), _("Export CSV"), wxOK | wxICON_ERROR, parent);
        return;
    }

    auto EscapeCSV = [](const wxString& text)
    {
        wxString s(text);
        s.Replace("\"", "\"\"");
        if (s.Contains(",") || s.Contains("\"") || s.Contains("\n") || s.Contains("\r"))
            s = "\"" + s + "\"";
        return std::string(s.ToUTF8());
    };

    for (size_t i = 0; i < fields.size(); ++i)
    {
        if (i)
            file << ",";
        file << EscapeCSV(fields[i].title);
    }
    file << "\n";

    for (unsigned int r = 0; r < table->GetItemCount(); ++r)
    {
        for (size_t i = 0; i < fields.size(); ++i)
        {
            if (i)
                file << ",";
            wxVariant val;
            table->GetValue(val, r, fields[i].modelIndex);
            file << EscapeCSV(val.GetString());
        }
        file << "\n";
    }

    file.close();
    wxMessageBox(_("CSV exported successfully."), _("Export CSV"), wxOK | wxICON_INFORMATION, parent);
}

} // namespace TablePrinter

