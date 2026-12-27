// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "table_export_columns.h"
#include "filesystem_path_utils.h"
#include <wx/dataview.h>
#include <wx/filename.h>
#include <wx/file.h>
#include <filesystem>

namespace TablePrinter {
inline wxString CsvName(TableType id, wxString project) {
  project.Replace("\\", "/");
  auto base = project.AfterLast('/');
  if (base.Contains(".")) base = base.BeforeLast('.');
  for (auto character : base)
    if (character < 32 || wxString("<>:\"/\\|?*").Find(character) != wxNOT_FOUND)
      character = '_';
  while (base.EndsWith(".") || base.EndsWith(" ")) base.RemoveLast();
  if (base.empty()) base = "untitled";
  const auto prefix = id == TableType::SceneObjects ? "objects" :
                      id == TableType::VideoDevices ? "video" : GetSchema(id).key;
  return wxString::FromUTF8(prefix) + "_" + base + ".csv";
}

inline wxString CsvEscape(wxString cell) {
  cell.Replace("\"", "\"\"");
  if (cell.find_first_of(",\"\r\n") != wxString::npos)
    return "\"" + cell + "\"";
  return cell;
}

// Publish only after every UTF-8 row has been written and closed successfully.
inline bool WriteCsv(const wxString &path, wxDataViewListCtrl &table,
                     const std::vector<ExportColumn> &fields) {
  if (fields.empty() || !table.GetStore()) return false;
  wxFile output;
  const auto temp = wxFileName::CreateTempFileName(path + ".tmp", &output);
  if (temp.empty()) return false;
  const auto writeRow = [&](int row) {
    wxString line;
    for (const auto &field : fields) {
      if (&field != &fields.front()) line += ",";
      wxString cell = field.title;
      if (row >= 0) {
        wxVariant value;
        table.GetValue(value, row, field.modelIndex);
        if (value.IsType("wxDataViewIconText")) {
          wxDataViewIconText icon;
          icon << value;
          cell = icon.GetText();
        } else {
          cell = value.GetString();
        }
      }
      line += CsvEscape(cell);
    }
    return output.Write(line + "\n", wxConvUTF8);
  };
  bool ok = writeRow(-1);
  for (unsigned row = 0; ok && row < table.GetItemCount(); ++row)
    ok = writeRow(row);
  ok = output.Close() && ok;
  if (ok) {
    std::error_code error;
    std::filesystem::rename(PathUtils::PathFromUtf8(temp.ToStdString(wxConvUTF8)),
                            PathUtils::PathFromUtf8(path.ToStdString(wxConvUTF8)), error);
    if (!error) return true;
  }
  wxRemoveFile(temp);
  return false;
}
} // namespace TablePrinter
