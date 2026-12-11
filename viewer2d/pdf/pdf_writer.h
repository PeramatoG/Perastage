#pragma once

#include "background_stop_token.h"
#include "pdf_objects.h"

#include <filesystem>
#include <string>
#include <vector>

namespace layout_pdf_internal {

bool WritePdfDocument(const std::filesystem::path &outputPath,
                      const std::vector<PdfObject> &objects,
                      size_t catalogObjectIndex, std::string &error,
                      perastage::BackgroundStopToken stop = {});

} // namespace layout_pdf_internal
