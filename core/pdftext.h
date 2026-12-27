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
#include "background_stop_token.h"

#include <string>
#include <vector>

struct PdfTextFragment {
  std::string text;
  double x = 0.0;
  double y = 0.0;
  double advance = 0.0;
  double left = 0.0;
  double right = 0.0;
  double bottom = 0.0;
  double top = 0.0;
  bool hasBoundingBox = false;
};

struct PdfTextExtractionResult {
  bool success = false;
  std::string text;
  std::string error;
  std::vector<std::vector<PdfTextFragment>> pages;
};

PdfTextExtractionResult ExtractPdfTextWithResult(const std::string &path, const perastage::BackgroundStopToken &stop = {});
std::string ReconstructPdfText(std::vector<PdfTextFragment> fragments);
std::string ExtractPdfText(const std::string &path, const perastage::BackgroundStopToken &stop = {});
