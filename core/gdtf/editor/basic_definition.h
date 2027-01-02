#pragma once

#include "standalone_save.h"
#include "inspection/gdtf_inspection.h"
#include "runtime_storage.h"

namespace gdtf {
enum class BasicProfile { Passive, Dimmer, DimmerRgb };

struct BasicRequest {
  BasicProfile profile = BasicProfile::Dimmer;
  std::string manufacturer, name, shortName, longName, description;
  double lengthMm = 0, widthMm = 0, heightMm = 0;
  std::optional<float> weightKg;
};

// A draft owns its preview archive. A clone also remembers which external
// file must never be replaced, even through an alias.
struct NewDefinition {
  runtime_storage::TemporaryWorkspace workspace{"gdtf-draft"};
  std::filesystem::path original;
  std::string revision;
};

struct DefinitionResult {
  std::optional<GdtfEditSession> session;
  perastage::inspection::GdtfInspectionResult inspection;
  std::string version;
  std::string error;
};

DefinitionResult GenerateBasicDefinition(const BasicRequest &request);
DefinitionResult DuplicateDefinition(const GdtfEditSession &source, const std::string &version);
bool HasEmptyModeCollection(const GdtfDocument &document);
std::string CheckDefinition(const perastage::inspection::GdtfInspectionResult &report);
} // namespace gdtf
