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
#include "dimensions/DimensionComposition.h"
#include "background_stop_token.h"
#include <atomic>
#include "layouts/LayoutScaleComposition.h"
#include "typography/text_block.h"
#include "layouts/LegendContent.h"

#include "canvas2d.h"
#include "symbolcache.h"
#include "symbols/PerastageSvgSymbol.h"
#include "LayoutCollection.h"
#include "viewer2dpanel.h"
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

using PdfLegendSvgKey = std::tuple<std::string, std::string, SymbolViewKind>;
using PdfLegendSvgSnapshot =
    std::map<PdfLegendSvgKey, std::shared_ptr<const PerastageSvgSymbolData>>;

constexpr double kMmToPt = 72.0 / 25.4;

// Options describing the paper size and orientation for the PDF export. A3
// portrait is used by default but callers can override the values to support
// additional formats and orientations later on.
struct Viewer2DPrintOptions {
  double pageWidthPt = 297.0 * kMmToPt;  // A3 portrait width
  double pageHeightPt = 420.0 * kMmToPt; // A3 portrait height
  double marginPt = 36.0;                // Half an inch margin for readability
  // Layout output/document page ratios; all Layout frames remain original points.
  // Uniform fit is applied once per complete drawing group. Invalid ratios fail.
  double layoutScaleX = 1.0;
  double layoutScaleY = 1.0;
  bool landscape = false;
  bool compressStreams = true;
  int floatPrecision = 3;
  bool useSimplifiedFootprints = true;
  bool printIncludeGrid = true;
  std::shared_ptr<const typography::FontCatalog> fontCatalog;
  perastage::BackgroundStopToken stop;
  // A prepared snapshot, including misses, removes all live GDTF lookups.
  std::shared_ptr<const PdfLegendSvgSnapshot> legendSvgSnapshot;
  std::shared_ptr<std::atomic_size_t> layoutSymbolsWritten;
  std::vector<dimensions::LinearDimension> dimensions;
  Units::DistanceUnitSystem dimensionUnits = Units::DistanceUnitSystem::Metric;
};

struct Viewer2DExportResult {
  bool success = false;
  std::string message;
  size_t perastageSymbolInstances = 0;
  size_t fallbackSymbolInstances = 0;
  std::vector<std::string> fontDiagnostics;
  std::vector<std::string> scaleDiagnostics;
  size_t eventTableTextSubstitutions = 0;
  std::vector<std::string> eventTableTextDiagnostics;
  size_t legendTextSubstitutions = 0;
  std::vector<std::string> legendTextDiagnostics;
};

struct LayoutViewExportData {
  CommandBuffer buffer;
  Viewer2DViewState viewState;
  layouts::ViewportFramePoints frame;
  int zIndex = 0;
  bool drawFrame = true;
  std::shared_ptr<const SymbolDefinitionSnapshot> symbolSnapshot;
  layouts::LayoutElementAppearance appearance;
  std::vector<dimensions::LinearDimension> dimensions;
};

using LayoutLegendItem = layouts::LegendResolvedItem;

struct LayoutLegendExportData {
  // Original document-space frame; page scale is applied after composition.
  layouts::Layout2DViewFrame frame;
  std::vector<LayoutLegendItem> items;
  int zIndex = 0;
  bool showChannelColumn = true;
  std::shared_ptr<const SymbolDefinitionSnapshot> symbolSnapshot = nullptr;
  std::string fontFamily;
  layouts::LayoutElementAppearance appearance;
  layouts::LegendOptions options;
};

struct LayoutEventTableExportData {
  layouts::Layout2DViewFrame frame;
  std::array<std::string, 7> fields;
  int zIndex = 0;
  std::string fontFamily;
  layouts::LayoutElementAppearance appearance;
};

struct LayoutTextExportData : typography::TextBlock {
  layouts::Layout2DViewFrame frame;
  int zIndex = 0;
  bool solidBackground = true;
  bool drawFrame = true;
  layouts::LayoutElementAppearance appearance;
};

struct LayoutScaleExportData {
  layouts::LayoutScaleAnnotation annotation;
  layouts::ScaleMapping mapping;
  Units::DistanceUnitSystem units = Units::DistanceUnitSystem::Metric;
  std::string diagnostic;
};

struct LayoutImageExportData {
  layouts::Layout2DViewFrame frame;
  int zIndex = 0;
  int pixelWidth = 0;
  int pixelHeight = 0;
  // RGB24 pixels (row-major, top-left origin).
  std::vector<unsigned char> pixels;
  layouts::LayoutElementAppearance appearance;
};

// Writes the captured 2D drawing commands to a vector PDF that mirrors the
// current viewport state. Returns structured information so callers can surface
// meaningful errors to the user.
Viewer2DExportResult ExportViewer2DToPdf(
    const CommandBuffer &buffer, const Viewer2DViewState &viewState,
    const Viewer2DPrintOptions &options,
    const std::filesystem::path &outputPath,
    std::shared_ptr<const SymbolDefinitionSnapshot> symbolSnapshot = nullptr);

// Writes a document-space Layout to one uniformly fitted vector PDF page.
// Captured view mappings and legacy text placement use original frame dimensions.
Viewer2DExportResult ExportLayoutToPdf(
    const std::vector<LayoutViewExportData> &views,
    const std::vector<LayoutLegendExportData> &legends,
    const std::vector<LayoutEventTableExportData> &tables,
    const std::vector<LayoutTextExportData> &texts,
    const std::vector<LayoutImageExportData> &images,
    const Viewer2DPrintOptions &options,
    const std::filesystem::path &outputPath,
    const std::vector<LayoutScaleExportData> &scales = {});
