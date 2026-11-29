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
#pragma once

#include <vector>
#include <string>

class wxWindow;
class wxString;
class wxDataViewListCtrl;
class ConfigManager;

namespace TablePrinter {
enum class TableType { Fixtures, Trusses, Supports, SceneObjects };
void Print(wxWindow* parent, wxDataViewListCtrl* table, TableType type,
           ConfigManager &cfg, const std::vector<wxString> &modelTitles);
void ExportCSV(wxWindow* parent, wxDataViewListCtrl* table, TableType type,
               ConfigManager &cfg, const std::vector<wxString> &modelTitles);
}
