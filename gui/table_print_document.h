// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "scene_table_columns.h"
#include "table_export_columns.h"

namespace TablePrinter {
class PrintDocument {
public:
  bool Append(const TableSource &source, const std::vector<ExportColumn> &fields) {
    if (!source.control || !source.control->GetStore() || fields.empty()) return false;
    const auto title = Escape(gui::scene_tables::Title(source.type));
    // Keep wide tables readable and repeat the first column for row identification.
    constexpr size_t columnsPerPage = 6;
    for (size_t start = 1; start == 1 || start < fields.size(); start += columnsPerPage - 1) {
      if (!body.empty()) body << "<div style=\"page-break-before:always\"></div>";
      body << "<h2>" << title << "</h2>"
           << "<table border=\"1\" cellspacing=\"0\" cellpadding=\"2\"><tr bgcolor=\"#C8C8C8\">";
      const auto end = std::min(fields.size(), start + columnsPerPage - 1);
      const auto each = [&](auto write) {
        write(fields.front());
        for (size_t i = start; i < end; ++i) write(fields[i]);
      };
      each([&](const auto &field) { body << "<th>" << Escape(field.title) << "</th>"; });
      body << "</tr>";
      for (unsigned row = 0; row < source.control->GetItemCount(); ++row) {
        body << (row % 2 ? "<tr>" : "<tr bgcolor=\"#F2F2F2\">");
        each([&](const auto &field) {
          body << "<td>" << Escape(CellText(*source.control, row, field.modelIndex)) << "</td>";
        });
        body << "</tr>";
      }
      body << "</table>";
    }
    return true;
  }

  wxString Html() const { return "<html><body>" + body + "</body></html>"; }

private:
  static wxString Escape(wxString text) {
    text.Replace("&", "&amp;");
    text.Replace("<", "&lt;");
    text.Replace(">", "&gt;");
    text.Replace("\"", "&quot;");
    return text;
  }
  wxString body;
};
} // namespace TablePrinter
