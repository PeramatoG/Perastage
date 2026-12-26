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
#include "runtime_storage.h"
#include "truss_gdtf_builder.h"
#include "archive_entry_path.h"
#include "archive_zip_transfer.h"
#include "wx_path_utils.h"
#include "filesystem_path_utils.h"
#include "gdtf_mutation_audit.h"
#include "geometry_bounds_resolver.h"
#include "truss_dimension_resolution.h"

#include "json.hpp"
#include "logger.h"

#include <tinyxml2.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

uint64_t Fnv1a64(const std::string &value, uint64_t seed) {
  uint64_t hash = 1469598103934665603ull ^ seed;
  for (unsigned char c : value) {
    hash ^= static_cast<uint64_t>(c);
    hash *= 1099511628211ull;
  }
  return hash;
}

std::string BytesToUuid(const std::array<uint8_t, 16> &bytes) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(36);
  for (size_t i = 0; i < bytes.size(); ++i) {
    if (i == 4 || i == 6 || i == 8 || i == 10)
      out.push_back('-');
    out.push_back(kHex[(bytes[i] >> 4) & 0x0F]);
    out.push_back(kHex[bytes[i] & 0x0F]);
  }
  return out;
}

std::string BuildDeterministicUuid(const std::string &seed) {
  const uint64_t a = Fnv1a64(seed, 0x9e3779b97f4a7c15ull);
  const uint64_t b = Fnv1a64(seed, 0xc2b2ae3d27d4eb4full);
  std::array<uint8_t, 16> bytes{};
  for (int i = 0; i < 8; ++i)
    bytes[i] = static_cast<uint8_t>((a >> (56 - i * 8)) & 0xFFu);
  for (int i = 0; i < 8; ++i)
    bytes[8 + i] = static_cast<uint8_t>((b >> (56 - i * 8)) & 0xFFu);
  bytes[6] = static_cast<uint8_t>((bytes[6] & 0x0Fu) | 0x50u);
  bytes[8] = static_cast<uint8_t>((bytes[8] & 0x3Fu) | 0x80u);
  return BytesToUuid(bytes);
}

struct TrussSourceData {
  std::string manufacturer;
  std::string model;
  float lengthMm = 0.0f;
  float widthMm = 0.0f;
  float heightMm = 0.0f;
  float weightKg = 0.0f;
  fs::path geometryPath;
  fs::path symbolPath;
  std::string typeKey;
  std::optional<float> tubeDiameterMm, tubeWallMm;
  bool nativePipe = false;
  std::string description;
  std::string crossSectionType = "TrussFramework";
  std::string crossSection;
  std::string revisionText;
  bool deterministicPublication = false;
  Truss::DimensionSource dimensionSource = Truss::DimensionSource::Unknown;
  bool legacyMetadataContext = false;
};

static std::string Trim(std::string value) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(),
                                          [&](unsigned char c) { return !isSpace(c); }));
  value.erase(std::find_if(value.rbegin(), value.rend(),
                           [&](unsigned char c) { return !isSpace(c); })
                  .base(),
              value.end());
  return value;
}

// Converts Perastage truss dimensions from millimeters to GDTF meters.
static float MillimetersToGdtfMeters(float millimeters) {
  return millimeters / 1000.0f;
}

static std::string Slug(const std::string &input, const std::string &fallback) {
  std::string out;
  out.reserve(input.size());
  bool lastUnderscore = false;
  for (unsigned char c : input) {
    if (std::isalnum(c) != 0) {
      out.push_back(static_cast<char>(std::tolower(c)));
      lastUnderscore = false;
    } else if (!lastUnderscore) {
      out.push_back('_');
      lastUnderscore = true;
    }
  }
  while (!out.empty() && out.front() == '_')
    out.erase(out.begin());
  while (!out.empty() && out.back() == '_')
    out.pop_back();
  return out.empty() ? fallback : out;
}

static bool WriteZipFile(const fs::path &zipPath,
                         const std::vector<std::pair<std::string, fs::path>> &entries,
                         std::string *outError) {
  wxFileOutputStream output(zipPath.string());
  if (!output.IsOk()) {
    if (outError)
      *outError = "Failed to open destination file";
    return false;
  }

  wxZipOutputStream zip(output);
  for (const auto &[archiveName, sourcePath] : entries) {
    auto *entry = new wxZipEntry(archiveName);
    entry->SetDateTime(wxDateTime(1, wxDateTime::Jan, 1980));
    entry->SetMethod(wxZIP_METHOD_DEFLATE);
    if (!zip.PutNextEntry(entry)) {
      if (outError)
        *outError = "Failed to create archive entry: " + archiveName;
      return false;
    }
    std::ifstream in(sourcePath, std::ios::binary);
    if (!in.is_open()) {
      if (outError)
        *outError = "Failed to read source file: " + sourcePath.string();
      return false;
    }
    char buffer[4096];
    while (in.good()) {
      in.read(buffer, sizeof(buffer));
      std::streamsize read = in.gcount();
      if (read > 0)
        zip.Write(buffer, read);
    }
    if (in.bad() || !zip.IsOk() || !zip.CloseEntry()) {
      if (outError)
        *outError = "Failed to copy archive entry: " + archiveName;
      return false;
    }
  }
  if (!zip.Close() || !output.Close()) {
    if (outError)
      *outError = "Failed to finalize generated GDTF archive";
    return false;
  }
  return true;
}

static bool ReadLegacyGtruss(const fs::path &gtrussPath, const fs::path &tempDir,
                            TrussSourceData &out, std::string *outError) {
  using namespace perastage::archive;
  wxFileInputStream input(WxPathUtils::WxStringFromFilesystemPath(gtrussPath));
  if (!input.IsOk()) {
    if (outError) *outError = "Failed to open legacy truss archive";
    return false;
  }
  zip::BoundedZip reader(input, GdtfLimits);
  zip::DiskHeadroom disk(tempDir);
  std::string metadata, geometryName, symbolName;
  const auto fail = [&] {
    if (outError)
      *outError = zip::TransferMessage(reader.Good() ? zip::TransferStatus::WriteError : reader.Status());
    return false;
  };

  while (auto entry = reader.Next()) {
    if (entry->IsDir()) continue;
    const auto name = NormalizeEntrySeparators(entry->GetName(wxPATH_UNIX).ToStdString(wxConvUTF8));
    if (IsUnsafeNormalizedEntryPath(name)) {
      if (outError) *outError = "Legacy truss archive contains an unsafe path.";
      return false;
    }
    const auto entryPath = PathUtils::PathFromUtf8(name);
    const auto ext = entryPath.extension().string();
    if (entryPath.filename() == "Truss.json") {
      metadata.clear();
      if (!reader.Read([&](const char *bytes, std::size_t count) {
        metadata.append(bytes, count);
        return true;
      }, 4 * MiB)) return fail();
      continue;
    }
    if (ext != ".glb" && ext != ".3ds" && ext != ".svg") continue;
    const auto target = tempDir / entryPath.filename();
    if (!IsContainedExtractionPath(tempDir, target)) return fail();
    std::error_code error;
    if (fs::exists(target, error) || error) return fail();
    std::ofstream outFile(target, std::ios::binary);
    if (!outFile || !zip::TransferFile(reader, outFile, disk, [](const char *, std::size_t) {}))
      return fail();
    if (ext == ".svg") symbolName = target.string();
    else geometryName = target.string();
  }
  if (!reader.Good()) return fail();

  if (metadata.empty() || geometryName.empty()) {
    if (outError)
      *outError = "Legacy archive is missing Truss.json or geometry";
    return false;
  }

  json parsed = json::parse(metadata, nullptr, false);
  if (parsed.is_discarded()) {
    if (outError)
      *outError = "Invalid Truss.json metadata";
    return false;
  }

  out.manufacturer = parsed.value("Manufacturer", "");
  out.model = parsed.value("Model", parsed.value("Name", ""));
  out.lengthMm = parsed.value("Length_mm", 0.0f);
  out.widthMm = parsed.value("Width_mm", 0.0f);
  out.heightMm = parsed.value("Height_mm", 0.0f);
  out.weightKg = parsed.value("Weight_kg", 0.0f);
  out.geometryPath = geometryName;
  out.dimensionSource = Truss::DimensionSource::PerastageMetadata;
  out.legacyMetadataContext = true;
  if (!symbolName.empty())
    out.symbolPath = symbolName;
  return true;
}

// Builds a deterministic fixture type UUID for generated truss GDTF data and logs the generated mapping.
static std::string BuildStableFixtureTypeId(const TrussSourceData &data) {
  std::ostringstream seed;
  seed << "perastage-truss-type:v2|" << data.typeKey << '|'
       << Slug(data.manufacturer, "manufacturer") << '|'
       << Slug(data.model, "model") << '|'
       << Slug(data.crossSectionType, "cross_section_type") << '|'
       << Slug(data.crossSection, "cross_section") << '|'
       << (data.nativePipe ? data.typeKey : Slug(data.geometryPath.generic_string(), "geometry")) << '|'
       << Slug(data.symbolPath.generic_string(), "symbol") << '|'
       << std::fixed << std::setprecision(3) << data.lengthMm << '|'
       << std::fixed << std::setprecision(3) << data.widthMm << '|'
       << std::fixed << std::setprecision(3) << data.heightMm << '|'
       << std::fixed << std::setprecision(3) << data.weightKg;
  const std::string fixtureTypeId = BuildDeterministicUuid(seed.str());
  Logger::Instance().Log(
      Logger::Level::Info,
      "Truss GDTF FixtureTypeID generated typeKey='" + data.typeKey +
          "' fixtureTypeId='" + fixtureTypeId + "'");
  return fixtureTypeId;
}

// Builds a valid GDTF 1.2 description.xml for a generated truss fixture type.
static std::string BuildDescriptionXml(const TrussSourceData &data) {
  tinyxml2::XMLDocument doc;
  auto *decl = doc.NewDeclaration("xml version=\"1.0\" encoding=\"UTF-8\"");
  doc.InsertEndChild(decl);

  auto *root = doc.NewElement("GDTF");
  root->SetAttribute("DataVersion", "1.2");
  doc.InsertEndChild(root);

  auto *fixtureType = doc.NewElement("FixtureType");
  const std::string fixtureName = data.model.empty() ? "Truss" : data.model;
  const std::string manufacturer =
      Trim(data.manufacturer).empty() ? "Unknown" : Trim(data.manufacturer);
  fixtureType->SetAttribute("Name", fixtureName.c_str());
  fixtureType->SetAttribute("ShortName", fixtureName.c_str());
  fixtureType->SetAttribute("LongName", fixtureName.c_str());
  fixtureType->SetAttribute("Manufacturer", manufacturer.c_str());
  if (data.nativePipe || !data.description.empty())
    fixtureType->SetAttribute("Description", data.description.c_str());
  fixtureType->SetAttribute("FixtureTypeID", BuildStableFixtureTypeId(data).c_str());
  root->InsertEndChild(fixtureType);

  auto *attributes = doc.NewElement("AttributeDefinitions");
  auto *activationGroups = doc.NewElement("ActivationGroups");
  auto *featureGroups = doc.NewElement("FeatureGroups");
  auto *attributesNode = doc.NewElement("Attributes");
  attributes->InsertEndChild(activationGroups);
  attributes->InsertEndChild(featureGroups);
  attributes->InsertEndChild(attributesNode);
  fixtureType->InsertEndChild(attributes);

  if (data.weightKg > 0.0f) {
    auto *physical = doc.NewElement("PhysicalDescriptions");
    auto *properties = doc.NewElement("Properties");
    auto *weight = doc.NewElement("Weight");
    weight->SetAttribute("Value", data.weightKg);
    properties->InsertEndChild(weight);
    physical->InsertEndChild(properties);
    fixtureType->InsertEndChild(physical);
  }

  auto *models = doc.NewElement("Models");
  auto *mainModel = doc.NewElement("Model");
  mainModel->SetAttribute("Name", "Main");
  mainModel->SetAttribute("Length", MillimetersToGdtfMeters(data.lengthMm));
  mainModel->SetAttribute("Width", MillimetersToGdtfMeters(data.widthMm));
  mainModel->SetAttribute("Height", MillimetersToGdtfMeters(data.heightMm));
  mainModel->SetAttribute("PrimitiveType", "Base");
  mainModel->SetAttribute("File", "main");
  models->InsertEndChild(mainModel);
  fixtureType->InsertEndChild(models);

  auto *geometries = doc.NewElement("Geometries");
  auto *structure = doc.NewElement("Structure");
  const std::string trussCrossSection =
      Trim(data.crossSection).empty() ? "GenericTruss" : Trim(data.crossSection);
  structure->SetAttribute("Name", "Root");
  structure->SetAttribute("Model", "Main");
  structure->SetAttribute("StructureType", "Detail");
  const std::string crossSectionType = data.crossSectionType == "Tube" ? "Tube" : "TrussFramework";
  structure->SetAttribute("CrossSectionType", crossSectionType.c_str());
  if (crossSectionType == "TrussFramework")
    structure->SetAttribute("TrussCrossSection", trussCrossSection.c_str());
  if (crossSectionType == "Tube" && data.tubeDiameterMm) {
    structure->SetAttribute("CrossSectionHeight", MillimetersToGdtfMeters(*data.tubeDiameterMm));
    if (data.tubeWallMm)
      structure->SetAttribute("CrossSectionWallThickness", MillimetersToGdtfMeters(*data.tubeWallMm));
  }
  geometries->InsertEndChild(structure);
  if (data.nativePipe) {
    // The published XSD derives Structure from GeometryReference. Reference
    // the actual model definition, leaving optional LinkedGeometry absent.
    auto *body = doc.NewElement("Geometry");
    body->SetAttribute("Name", "Body");
    body->SetAttribute("Model", "Main");
    geometries->InsertEndChild(body);
    structure->SetAttribute("Geometry", "Body");
  }
  fixtureType->InsertEndChild(geometries);

  auto *dmxModes = doc.NewElement("DMXModes");
  auto *mode = doc.NewElement("DMXMode");
  mode->SetAttribute("Name", "Default");
  mode->SetAttribute("Geometry", "Root");
  auto *dmxChannels = doc.NewElement("DMXChannels");
  mode->InsertEndChild(dmxChannels);
  auto *relations = doc.NewElement("Relations");
  mode->InsertEndChild(relations);
  auto *ftMacros = doc.NewElement("FTMacros");
  mode->InsertEndChild(ftMacros);
  dmxModes->InsertEndChild(mode);
  fixtureType->InsertEndChild(dmxModes);

  GdtfMutationAudit::AppendRevision(
      fixtureType, doc,
      data.revisionText.empty() ? "Generated canonical Perastage truss GDTF"
                                : data.revisionText,
      GdtfMutationAudit::BuildPerastageModifiedBy(), 0, "",
      GdtfMutationAudit::RevisionPolicy::SkipEquivalentAction,
      !data.deterministicPublication);

  tinyxml2::XMLPrinter printer;
  doc.Print(&printer);
  return printer.CStr();
}

// Builds a truss GDTF archive from normalized source data.
static bool BuildFromSourceData(TrussSourceData data,
                                const fs::path &outGdtfPath,
                                std::string *outError) {
  const std::string ext = data.geometryPath.extension().string();
  if (ext != ".glb" && ext != ".3ds") {
    if (outError)
      *outError = "Only .glb and .3ds truss geometry is supported";
    return false;
  }

  const auto bounds = GeometryBoundsResolver::Resolve(data.geometryPath, outError);
  if (bounds) {
    Truss dimensions;
    dimensions.lengthMm = data.lengthMm;
    dimensions.widthMm = data.widthMm;
    dimensions.heightMm = data.heightMm;
    dimensions.localGeometryBounds = bounds;
    dimensions.dimensionSource = data.dimensionSource;
    ResolveTrussDimensionsFromGeometry(dimensions, data.legacyMetadataContext);
    data.lengthMm = dimensions.lengthMm;
    data.widthMm = dimensions.widthMm;
    data.heightMm = dimensions.heightMm;
  }
  if (!std::isfinite(data.lengthMm) || data.lengthMm <= 0.0f ||
      !std::isfinite(data.widthMm) || data.widthMm <= 0.0f ||
      !std::isfinite(data.heightMm) || data.heightMm <= 0.0f) {
    if (outError && outError->empty())
      *outError = "Truss geometry dimensions are missing or invalid";
    return false;
  }

  fs::path tmpDir = runtime_storage::GetPerastageOperationRoot() /
                    ("truss-gdtf-" + Slug(outGdtfPath.stem().string(), "truss"));
  std::error_code ec;
  fs::remove_all(tmpDir, ec);
  fs::create_directories(tmpDir, ec);

  fs::path descPath = tmpDir / "description.xml";
  std::ofstream descOut(descPath);
  if (!descOut.is_open()) {
    if (outError)
      *outError = "Failed to write description.xml";
    return false;
  }
  descOut << BuildDescriptionXml(data);
  descOut.close();

  std::vector<std::pair<std::string, fs::path>> entries;
  entries.push_back({"description.xml", descPath});

  if (ext == ".glb") {
    entries.push_back({"models/gltf/main.glb", data.geometryPath});
  } else {
    entries.push_back({"models/3ds/main.3ds", data.geometryPath});
  }

  if (!data.symbolPath.empty() && data.symbolPath.extension() == ".svg")
    entries.push_back({"models/svg/main.svg", data.symbolPath});

  fs::create_directories(outGdtfPath.parent_path(), ec);
  return WriteZipFile(outGdtfPath, entries, outError);
}

} // namespace

// Converts a legacy .gtruss archive into a Perastage-authored GDTF archive.
bool ConvertLegacyGtrussToGdtf(const fs::path &gtrussPath,
                               const fs::path &outGdtfPath,
                               std::string *outError) {
  TrussSourceData source;
  runtime_storage::TemporaryWorkspace workspace("legacy-truss", false);
  if (!workspace.IsValid()) {
    if (outError) *outError = "Could not create legacy truss workspace.";
    return false;
  }
  if (!ReadLegacyGtruss(gtrussPath, workspace.Path(), source, outError))
    return false;
  return BuildFromSourceData(source, outGdtfPath, outError);
}

// Builds a Perastage-authored GDTF archive for one truss instance.
bool BuildTrussGdtfFromInstance(const Truss &truss, const fs::path &outGdtfPath,
                                std::string *outError) {
  return BuildTrussGdtfFromInstance(truss, outGdtfPath, outError, {});
}

// Builds a Perastage-authored GDTF archive with an explicit revision summary.
bool BuildTrussGdtfFromInstance(const Truss &truss, const fs::path &outGdtfPath,
                                std::string *outError,
                                const std::string &revisionText,
                                bool deterministicPublication) {
  TrussSourceData source;
  source.manufacturer = truss.manufacturer;
  source.model = truss.model.empty() ? truss.name : truss.model;
  source.lengthMm = truss.lengthMm;
  source.widthMm = truss.widthMm;
  source.heightMm = truss.heightMm;
  source.weightKg = truss.weightKg;
  source.typeKey = truss.perastageTypeKey;
  source.description = truss.gdtfDescription;
  source.crossSectionType = truss.crossSectionType.empty() ? "TrussFramework" : truss.crossSectionType;
  source.crossSection = truss.crossSection;
  source.tubeDiameterMm = truss.tubeDiameterMm;
  source.tubeWallMm = truss.tubeWallMm;
  source.nativePipe = truss.nativePipe.has_value();
  source.revisionText = revisionText;
  source.deterministicPublication = deterministicPublication;
  source.dimensionSource = truss.dimensionSource;
  source.legacyMetadataContext =
      truss.dimensionSource == Truss::DimensionSource::PerastageMetadata &&
      truss.sourceRepresentation != Truss::GeometryRepresentation::PublicGdtf;

  auto pickGeometry = [&](const std::string &path) {
    fs::path p = PathUtils::PathFromUtf8(path);
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if ((ext == ".glb" || ext == ".3ds") && fs::exists(p)) {
      source.geometryPath = p;
      return true;
    }
    if (ext == ".svg" && fs::exists(p)) {
      source.symbolPath = p;
      return false;
    }
    return false;
  };

  if (!pickGeometry(truss.symbolFile))
    pickGeometry(truss.modelFile);

  if (source.geometryPath.empty()) {
    fs::path modelArchive = PathUtils::PathFromUtf8(truss.modelFile);
    std::string ext = modelArchive.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".gtruss" && fs::exists(modelArchive))
      return ConvertLegacyGtrussToGdtf(modelArchive, outGdtfPath, outError);
  }

  if (source.geometryPath.empty()) {
    if (outError)
      *outError = "No truss geometry file found";
    return false;
  }

  return BuildFromSourceData(source, outGdtfPath, outError);
}
