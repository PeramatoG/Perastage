// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tableprinter.h"
#include "fixturetable/fixture_table_columns.h"
#include "table_column_indices.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <unordered_set>

namespace TablePrinter {
struct ExportField {
  const char *id;
  const char *legacyLabel;
  std::string_view priorId{};
};

inline std::span<const ExportField> ExportFields(TableType type) {
  static constexpr std::array<ExportField, FixtureTableColumns::Count()> fixtures{{
      {"fixture.id", "Fixture ID"},
      {"object.name", "Name"},
      {"fixture.type", "Type"},
      {"layer.name", "Layer"},
      {"position.name", "Hang Pos"},
      {"dmx.universe", "Universe"},
      {"dmx.channel", "Channel"},
      {"dmx.mode", "Mode"},
      {"dmx.footprint", "Ch Count"},
      {"resource.gdtf", "Model file"},
      {"transform.position.x", "Pos X"},
      {"transform.position.y", "Pos Y"},
      {"transform.position.z", "Pos Z"},
      {"transform.rotation.roll", "Roll (X)"},
      {"transform.rotation.pitch", "Pitch (Y)"},
      {"transform.rotation.yaw", "Yaw (Z)"},
      {"electrical.power", "Power (W)"},
      {"physical.weight", "Weight"},
      {"fixture.category", "Category"},
      {"fixture.type_color", "Type Color"},
      {"fixture.color_filter", "Color Filter"},
  }};
  static constexpr std::array<ExportField, TableColumnIndices::Count<TrussTableColumns::Column>()> trusses{{
      {"object.name", "Name"},
      {"layer.name", "Layer"},
      {"resource.model", "Model File"},
      {"position.name", "Hang Pos"},
      {"transform.position.x", "Pos X"},
      {"transform.position.y", "Pos Y"},
      {"transform.position.z", "Pos Z"},
      {"transform.rotation.roll", "Roll (X)"},
      {"transform.rotation.pitch", "Pitch (Y)"},
      {"transform.rotation.yaw", "Yaw (Z)"},
      {"truss.manufacturer", "Manufacturer"},
      {"truss.model", "Model"},
      {"physical.length", "Length"},
      {"physical.width", "Width"},
      {"physical.height", "Height"},
      {"physical.weight", "Weight"},
      {"rigging.load", "Load"},
  }};
  static constexpr std::array<ExportField, TableColumnIndices::Count<SupportTableColumns::Column>()> supports{{
      {"support.id", "Hoist ID", "hoist.id"},
      {"object.name", "Name"},
      {"support.type", "Type", "hoist.type"},
      {"hoist.function", "Function"},
      {"hoist.motor", "Motor"},
      {"hoist.dummy_preset", "Dummy Preset"},
      {"layer.name", "Layer"},
      {"position.name", "Hang Pos"},
      {"transform.position.x", "Pos X"},
      {"transform.position.y", "Pos Y"},
      {"transform.position.z", "Pos Z"},
      {"transform.rotation.roll", "Roll (X)"},
      {"transform.rotation.pitch", "Pitch (Y)"},
      {"transform.rotation.yaw", "Yaw (Z)"},
      {"support.chain_length", "Chain Length", "hoist.chain_length"},
      {"rigging.capacity", "Capacity"},
      {"physical.weight", "Weight"},
      {"rigging.load", "Load"},
  }};
  static constexpr std::array<ExportField, TableColumnIndices::Count<SceneObjectTableColumns::Column>()> sceneobjects{{
      {"object.name", "Name"},
      {"layer.name", "Layer"},
      {"resource.model", "Model File"},
      {"transform.position.x", "Pos X"},
      {"transform.position.y", "Pos Y"},
      {"transform.position.z", "Pos Z"},
      {"transform.rotation.roll", "Roll (X)"},
      {"transform.rotation.pitch", "Pitch (Y)"},
      {"transform.rotation.yaw", "Yaw (Z)"},
  }};
  switch (type) {
  case TableType::Fixtures: return fixtures;
  case TableType::Trusses: return trusses;
  case TableType::Supports: return supports;
  case TableType::SceneObjects: return sceneobjects;
  }
  return {};
}

struct ExportColumn {
  int modelIndex;
  wxString title;
};

inline std::vector<ExportColumn> DescribeExportColumns(
    const std::vector<wxString> &modelTitles, const std::vector<int> &selected) {
  std::vector<ExportColumn> columns;
  columns.reserve(selected.size());
  for (const int index : selected) {
    if (index < 0 || static_cast<std::size_t>(index) >= modelTitles.size()) return {};
    columns.push_back({index, modelTitles[index]});
  }
  return columns;
}

// Historical localized labels from the shipped catalogs. Kept separate from
// current gettext strings so switching the application language does not change migration.
inline std::span<const std::string_view> LegacyTranslations(std::string_view label) {
  if (label == "Capacity") {
    static constexpr std::string_view names[] = {"Capacidad", "Capacité", "Tragfähigkeit", "额定载荷"};
    return names;
  }
  if (label == "Category") {
    static constexpr std::string_view names[] = {"Categoría", "Catégorie", "Kategorie", "类别"};
    return names;
  }
  if (label == "Ch Count") {
    static constexpr std::string_view names[] = {"Kanalanzahl", "N.º de canales", "Nb de canaux", "通道数"};
    return names;
  }
  if (label == "Chain Length") {
    static constexpr std::string_view names[] = {"Kettenlänge", "Longitud de cadena", "Longueur de chaîne", "链条长度"};
    return names;
  }
  if (label == "Channel") {
    static constexpr std::string_view names[] = {"Canal", "Kanal", "通道"};
    return names;
  }
  if (label == "Color Filter") {
    static constexpr std::string_view names[] = {"Farbfilter", "Filtre de couleur", "Filtro de color", "滤色片"};
    return names;
  }
  if (label == "Dummy Preset") {
    static constexpr std::string_view names[] = {"Dummy-Voreinstellung", "Preajuste simulado", "Préréglage fictif", "虚拟预设"};
    return names;
  }
  if (label == "Fixture ID") {
    static constexpr std::string_view names[] = {"ID del aparato", "ID du projecteur", "Scheinwerfer-ID", "灯具 ID"};
    return names;
  }
  if (label == "Function") {
    static constexpr std::string_view names[] = {"Fonction", "Función", "Funktion", "功能"};
    return names;
  }
  if (label == "Hang Pos") {
    static constexpr std::string_view names[] = {"Hängeposition", "Posición de cuelgue", "Position d’accroche", "吊挂位置"};
    return names;
  }
  if (label == "Height") {
    static constexpr std::string_view names[] = {"Altura", "Hauteur", "Höhe", "高度"};
    return names;
  }
  if (label == "Hoist ID") {
    static constexpr std::string_view names[] = {
        "Support ID", "ID del soporte", "ID du support", "Aufhängungs-ID", "支撑件 ID",
        "ID del motor", "ID du palan", "Kettenzug-ID", "电动葫芦 ID"};
    return names;
  }
  if (label == "Layer") {
    static constexpr std::string_view names[] = {"Calque", "Capa", "Ebene", "图层"};
    return names;
  }
  if (label == "Length") {
    static constexpr std::string_view names[] = {"Longitud", "Longueur", "Länge", "长度"};
    return names;
  }
  if (label == "Load") {
    static constexpr std::string_view names[] = {"Carga", "Charge", "Last", "负载"};
    return names;
  }
  if (label == "Manufacturer") {
    static constexpr std::string_view names[] = {"Fabricant", "Fabricante", "Hersteller", "制造商"};
    return names;
  }
  if (label == "Mode") {
    static constexpr std::string_view names[] = {"Modo", "Modus", "模式"};
    return names;
  }
  if (label == "Model") {
    static constexpr std::string_view names[] = {"Modell", "Modelo", "Modèle", "型号"};
    return names;
  }
  if (label == "Model File") {
    static constexpr std::string_view names[] = {"Archivo de modelo", "Fichier du modèle", "Modelldatei", "模型文件"};
    return names;
  }
  if (label == "Model file") {
    static constexpr std::string_view names[] = {"Archivo de modelo", "Fichier du modèle", "Modelldatei", "模型文件"};
    return names;
  }
  if (label == "Motor") {
    static constexpr std::string_view names[] = {"Moteur", "电机"};
    return names;
  }
  if (label == "Name") {
    static constexpr std::string_view names[] = {"Nom", "Nombre", "名称"};
    return names;
  }
  if (label == "Pitch (Y)") {
    static constexpr std::string_view names[] = {"Tangage (Y)", "俯仰 (Y)"};
    return names;
  }
  if (label == "Pos X") {
    static constexpr std::string_view names[] = {"位置 X"};
    return names;
  }
  if (label == "Pos Y") {
    static constexpr std::string_view names[] = {"位置 Y"};
    return names;
  }
  if (label == "Pos Z") {
    static constexpr std::string_view names[] = {"位置 Z"};
    return names;
  }
  if (label == "Power (W)") {
    static constexpr std::string_view names[] = {"Leistung (W)", "Potencia (W)", "Puissance (W)", "功率 (W)"};
    return names;
  }
  if (label == "Roll (X)") {
    static constexpr std::string_view names[] = {"Roulis (X)", "横滚 (X)"};
    return names;
  }
  if (label == "Type") {
    static constexpr std::string_view names[] = {"Tipo", "Typ", "类型"};
    return names;
  }
  if (label == "Type Color") {
    static constexpr std::string_view names[] = {"Color del tipo", "Couleur du type", "Typfarbe", "类型颜色"};
    return names;
  }
  if (label == "Universe") {
    static constexpr std::string_view names[] = {"DMX 域", "Univers", "Universo", "Universum"};
    return names;
  }
  if (label == "Weight") {
    static constexpr std::string_view names[] = {"Gewicht", "Gewicht (kg)", "Peso", "Peso (kg)", "Poids", "Poids (kg)", "重量", "重量 (kg)"};
    return names;
  }
  if (label == "Width") {
    static constexpr std::string_view names[] = {"Anchura", "Breite", "Largeur", "宽度"};
    return names;
  }
  if (label == "Yaw (Z)") {
    static constexpr std::string_view names[] = {"Lacet (Z)", "偏航 (Z)"};
    return names;
  }
  return {};
}

inline wxString NormalizeLegacyTitle(wxString value) {
  value.Trim().Trim(false);
  value.MakeLower();
  for (const auto *suffix : {" (m)", " (ft)", " (kg)", " (lb)"})
    if (value.EndsWith(suffix))
      return value.Left(value.length() - wxString(suffix).length());
  return value;
}

inline std::vector<int> ResolveExportPreferences(TableType type,
    const std::vector<wxString> &titles, const std::vector<std::string> &saved) {
  const auto fields = ExportFields(type);
  if (fields.size() != titles.size()) return {};
  std::vector<int> result;
  std::unordered_set<int> used;
  const auto append = [&](int modelColumn) {
    if (modelColumn >= 0 && used.insert(modelColumn).second)
      result.push_back(modelColumn);
  };
  for (const auto &key : saved) {
    const auto semanticField = std::find_if(fields.begin(), fields.end(),
        [&](const auto &field) {
          return key == field.id || (!field.priorId.empty() && key == field.priorId);
        });
    if (semanticField != fields.end()) {
      append(static_cast<int>(semanticField - fields.begin()));
      continue;
    }
    const auto title = NormalizeLegacyTitle(wxString::FromUTF8(key));
    std::string_view alias;
    if (key == "position" && type != TableType::SceneObjects) alias = "position.name";
    else if (key == "id" && type == TableType::Fixtures) alias = "fixture.id";
    else if (key == "id" && type == TableType::Supports) alias = "support.id";
    else if (key == "type" && type == TableType::Trusses) alias = "truss.model";
    int match = wxNOT_FOUND;
    for (std::size_t i = 0; i < fields.size(); ++i) {
      const auto &field = fields[i];
      const auto matchesTitle = [&](std::string_view other) {
        return title == NormalizeLegacyTitle(wxString::FromUTF8(other.data(), other.size()));
      };
      const auto translations = LegacyTranslations(field.legacyLabel);
      if (alias == field.id || matchesTitle(field.legacyLabel) ||
          title == NormalizeLegacyTitle(titles[i]) ||
          std::any_of(translations.begin(), translations.end(), matchesTitle)) {
        if (match != wxNOT_FOUND) { match = wxNOT_FOUND; break; }
        match = static_cast<int>(i);
      }
    }
    append(match);
  }
  return result;
}
} // namespace TablePrinter
