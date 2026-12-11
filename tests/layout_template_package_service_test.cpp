#include "wx_path_utils.h"
#include "LayoutTemplatePackageService.h"
#include "LayoutTemplateSerializer.h"
#include "LayoutScaleComposition.h"
#include "LayoutImageResourceRegistry.h"
#include "runtime_storage.h"
#include "support/zip_test_utils.h"
#include "support/archive_entry_test_utils.h"
#include "json.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <wx/filename.h>
#include <wx/init.h>
#include <wx/wfstream.h>
class wxZipStreamLink;
#include <wx/zipstrm.h>

namespace fs = std::filesystem;

namespace {

// Converts a filesystem path to UTF-8 text.
std::string ToUtf8(const fs::path &path) {
  const auto text = path.u8string();
  return std::string(text.begin(), text.end());
}

// Writes bytes to a test-owned file path.
void WriteFile(const fs::path &path, const std::string &bytes) {
  fs::create_directories(path.parent_path());
  std::ofstream out(path, std::ios::binary);
  out << bytes;
}

// Builds a minimal layout definition for package roundtrip tests.
layouts::LayoutDefinition BuildLayout() {
  layouts::LayoutDefinition layout;
  layout.name = "Unicode Layout ø";
  return layout;
}


// Writes one ZIP entry using explicit Unix path semantics.
void WriteZipEntry(wxZipOutputStream &zip, const std::string &name,
                   const std::string &content, bool directory = false) {
  auto *entry = new wxZipEntry();
  entry->SetName(wxString::FromUTF8(name.c_str()), wxPATH_UNIX);
  assert(zip.PutNextEntry(entry));
  if (!directory)
    zip.Write(content.data(), content.size());
  assert(zip.CloseEntry());
}

// Writes a handcrafted package for archive validation tests.
void WritePackageZip(const fs::path &path,
                     const std::vector<std::pair<std::string, std::string>> &entries) {
  wxFFileOutputStream output(ToUtf8(path));
  wxZipOutputStream zip(output);
  for (const auto &[name, content] : entries)
    WriteZipEntry(zip, name, content, !name.empty() && name.back() == '/');
  assert(zip.Close());
}

// Builds a minimal valid package entry set for archive validation tests.
std::vector<std::pair<std::string, std::string>> MinimalPackageEntries() {
  layouts::LayoutDefinition layout = BuildLayout();
  const std::string manifest = R"({
  "format": "perastage-layout-package",
  "packageVersion": 1,
  "layoutSchemaVersion": 1,
  "entryPoint": "layout.json",
  "createdWith": "Perastage"
})";
  return {{"manifest.json", manifest},
          {"layout.json", layouts::ToTemplateDocument({layout}).dump(2)}};
}

// Writes a package fixture while preserving every requested raw ZIP name byte.
void WriteRawPackageZip(
    const fs::path &path,
    const std::vector<std::pair<std::string, std::string>> &entries) {
  std::string error;
  assert(tests::archive::WriteStoredZipWithRawNames(ToUtf8(path), entries,
                                                    error));
  assert(error.empty());
}

// Verifies one unsafe raw name is stored identically and rejected before wx parsing.
void AssertUnsafeRawArchiveName(const fs::path &dir, const std::string &caseName,
                                const std::string &rawName) {
  const fs::path package = dir / (caseName + ".pslayout");
  auto entries = MinimalPackageEntries();
  entries.push_back({rawName, "bad"});
  WriteRawPackageZip(package, entries);
  std::string inspectionError;
  const auto centralNames = tests::archive::ReadRawCentralDirectoryEntryNames(
      ToUtf8(package), inspectionError);
  assert(inspectionError.empty());
  const auto localNames = tests::archive::ReadRawLocalHeaderEntryNames(
      ToUtf8(package), inspectionError);
  assert(inspectionError.empty());
  assert(centralNames == localNames);
  assert(centralNames.back() == rawName);
  std::string validationError;
  assert(!layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(package), &validationError));
  assert(validationError.find("unsafe raw archive entry") != std::string::npos);
}

// Verifies packages without images can be round-tripped.
void TestRoundTripWithoutImages(const fs::path &dir) {
  layouts::LayoutDefinition layout = BuildLayout();
  auto &view = layout.view2dViews.emplace_back();
  view.id = 8;
  view.scaleMode = layouts::ViewportScaleMode::Fixed;
  view.physicalScale = layouts::PhysicalViewport{73.25};
  view.frame = {10, 20, 160, 240};
  layouts::LayoutScaleAnnotation scale;
  scale.id = 1;
  scale.source.id = view.id;
  scale.distanceMeters = 2.5;
  layout.scaleAnnotations.push_back(scale);
  scale.id = 2;
  scale.source.id = 9;
  layout.scaleAnnotations.push_back(scale);
  const fs::path package = dir / "no_images.pslayout";
  std::string error;
  assert(layouts::LayoutTemplatePackageService::ExportPackage(
      layout, ToUtf8(package), &error));
  layouts::LayoutTemplateImportResult imported;
  assert(layouts::LayoutTemplatePackageService::ImportFile(
      ToUtf8(package), imported, &error));
  assert(imported.layout.name == layout.name);
  assert(imported.layout.imageViews.empty());
  assert(imported.layout.scaleAnnotations == layout.scaleAnnotations);
  assert(layouts::ResolveScaleAnnotation(imported.layout, imported.layout.scaleAnnotations[0]).status ==
         layouts::ScaleStatus::Resolved);
  assert(layouts::ResolveScaleAnnotation(imported.layout, imported.layout.scaleAnnotations[1]).status ==
         layouts::ScaleStatus::MissingViewport);
}

// Verifies image bytes are packaged once and local paths are removed.
void TestImagePortabilityAndDeduplication(const fs::path &dir) {
  const fs::path imagePath = dir / "source image.png";
  WriteFile(imagePath, "same-image-bytes");
  layouts::LayoutDefinition layout = BuildLayout();
  layouts::LayoutImageDefinition image;
  image.id = 1;
  image.imagePath = ToUtf8(imagePath);
  image.originalImagePath = ToUtf8(imagePath);
  layout.imageViews.push_back(image);
  image.id = 2;
  layout.imageViews.push_back(image);

  const fs::path package = dir / "with_images.pslayout";
  std::string error;
  assert(layouts::LayoutTemplatePackageService::ExportPackage(
      layout, ToUtf8(package), &error));
  const auto entries = tests::zip::ReadEntries(package);
  int imageEntryCount = 0;
  std::string allText;
  std::string packagedImagePath;
  for (const auto &entry : entries) {
    allText += entry.name + "\n" + entry.payload + "\n";
    if (!entry.isDirectory &&
        entry.name.rfind("resources/layout_images/", 0) == 0) {
      ++imageEntryCount;
      packagedImagePath = entry.name;
      assert(entry.payload == "same-image-bytes");
    }
  }
  assert(imageEntryCount == 1);
  assert(packagedImagePath != "resources/layout_images/");

  bool foundCanonicalImage = false;
  std::string layoutJson;
  for (const auto &entry : entries) {
    assert(entry.name.find('\\') == std::string::npos);
    if (!entry.isDirectory &&
        entry.name.rfind("resources/layout_images/", 0) == 0) {
      foundCanonicalImage = true;
    }
    if (entry.name == "layout.json" && !entry.isDirectory)
      layoutJson = entry.payload;
  }
  assert(foundCanonicalImage);
  const auto document = nlohmann::json::parse(layoutJson);
  const auto &images = document.at("layouts").at(0).at("imageViews");
  assert(images.size() == 2);
  for (const auto &packagedImage : images) {
    assert(packagedImage.at("projectResource").get<std::string>() ==
           packagedImagePath);
    assert(packagedImage.find("originalPath") == packagedImage.end());
    assert(packagedImage.dump().find(ToUtf8(imagePath)) == std::string::npos);
  }
  assert(layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(package), &error));
  assert(allText.find(ToUtf8(imagePath)) == std::string::npos);
  assert(allText.find("originalPath") == std::string::npos);

  fs::remove(imagePath);
  layouts::LayoutTemplateImportResult imported;
  assert(layouts::LayoutTemplatePackageService::ImportFile(
      ToUtf8(package), imported, &error));
  assert(imported.layout.imageViews.size() == 2);
  for (const auto &importedImage : imported.layout.imageViews) {
    assert(fs::exists(fs::path(importedImage.imagePath)));
    assert(importedImage.projectResourcePath == packagedImagePath);
  }
}

// Verifies a layout image directory entry is not treated as an image payload.
void TestImageDirectoryIsNotAFile(const fs::path &dir) {
  const fs::path package = dir / "directory_control.zip";
  WritePackageZip(package, {{"resources/layout_images/", ""}});
  const auto entries = tests::zip::ReadEntries(package);
  assert(entries.size() == 1);
  assert(entries.front().name == "resources/layout_images/");
  assert(entries.front().isDirectory);
}

// Verifies export can use registry bytes after a source file disappears.
void TestRegistryFallback(const fs::path &dir) {
  std::vector<std::uint8_t> bytes = {'r', 'e', 'g'};
  layouts::LayoutImageResourceRegistry::Get().RegisterResourceBytes(
      "resources/layout_images/registered.png", {}, bytes);
  layouts::LayoutDefinition layout = BuildLayout();
  layouts::LayoutImageDefinition image;
  image.id = 1;
  image.imagePath = ToUtf8(dir / "missing.png");
  image.projectResourcePath = "resources/layout_images/registered.png";
  layout.imageViews.push_back(image);
  std::string error;
  assert(layouts::LayoutTemplatePackageService::ExportPackage(
      layout, ToUtf8(dir / "registry.pslayout"), &error));
}

// Verifies unresolved image bytes fail without replacing an existing destination.
void TestFailedExportPreservesDestination(const fs::path &dir) {
  const fs::path package = dir / "preserve.pslayout";
  WriteFile(package, "existing");
  layouts::LayoutDefinition layout = BuildLayout();
  layouts::LayoutImageDefinition image;
  image.id = 1;
  image.imagePath = ToUtf8(dir / "missing.png");
  layout.imageViews.push_back(image);
  std::string error;
  assert(!layouts::LayoutTemplatePackageService::ExportPackage(
      layout, ToUtf8(package), &error));
  std::ifstream in(package, std::ios::binary);
  std::string content((std::istreambuf_iterator<char>(in)),
                      std::istreambuf_iterator<char>());
  assert(content == "existing");
  assert(!fs::exists(package.string() + ".tmp"));
}

// Verifies safe directory entries are accepted and malicious entries are rejected.
void TestArchiveEntryValidation(const fs::path &dir) {
  std::string error;
  auto entries = MinimalPackageEntries();
  entries.insert(entries.begin(), {"resources/", ""});
  entries.insert(entries.begin() + 1, {"resources/layout_images/", ""});
  const fs::path directories = dir / "directories.pslayout";
  WritePackageZip(directories, entries);
  assert(layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(directories), &error));

  AssertUnsafeRawArchiveName(dir, "traversal", "resources/../image.png");
  AssertUnsafeRawArchiveName(dir, "rooted_unix", "/absolute.png");
  AssertUnsafeRawArchiveName(dir, "rooted_backslash", "\\absolute.png");
  AssertUnsafeRawArchiveName(dir, "drive_unix", "C:/absolute.png");
  AssertUnsafeRawArchiveName(dir, "drive_backslash", "C:\\absolute.png");
  AssertUnsafeRawArchiveName(dir, "backslash_separator",
                             "resources\\layout_images\\bad.png");

  const fs::path duplicateManifest = dir / "duplicate_manifest.pslayout";
  entries = MinimalPackageEntries();
  entries.push_back({"manifest.json", entries.front().second});
  WritePackageZip(duplicateManifest, entries);
  assert(!layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(duplicateManifest), &error));
  assert(error.find("duplicate archive entry") != std::string::npos);

  const fs::path duplicateImage = dir / "duplicate_image.pslayout";
  entries = MinimalPackageEntries();
  entries.push_back({"resources/layout_images/a.png", "image"});
  entries.push_back({"resources/layout_images/a.png", "image"});
  WritePackageZip(duplicateImage, entries);
  assert(!layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(duplicateImage), &error));
  assert(error.find("duplicate archive entry") != std::string::npos);

  const fs::path canonical = dir / "canonical_raw.pslayout";
  WriteRawPackageZip(canonical, MinimalPackageEntries());
  assert(layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(canonical), &error));
  layouts::LayoutTemplateImportResult imported;
  assert(layouts::LayoutTemplatePackageService::ImportFile(
      ToUtf8(canonical), imported, &error));
  assert(imported.layout.name == BuildLayout().name);

  const fs::path mismatch = dir / "name_mismatch.pslayout";
  WriteRawPackageZip(mismatch, MinimalPackageEntries());
  std::string fixtureError;
  assert(tests::archive::ReplaceRawLocalHeaderName(
      ToUtf8(mismatch), 0, "manifesu.json", fixtureError));
  assert(!layouts::LayoutTemplatePackageService::ValidatePortablePackage(
      ToUtf8(mismatch), &error));
  assert(error.find("local/central entry-name mismatch") != std::string::npos);
}

// Verifies export validation does not import package resources into the registry.
void TestExportValidationHasNoImportSideEffects(const fs::path &dir) {
  layouts::LayoutImageResourceRegistry::Get().Clear();
  const fs::path imagePath = dir / "side_effect.png";
  WriteFile(imagePath, "side-effect-bytes");
  layouts::LayoutDefinition layout = BuildLayout();
  layouts::LayoutImageDefinition image;
  image.id = 1;
  image.imagePath = ToUtf8(imagePath);
  layout.imageViews.push_back(image);
  std::string error;
  const fs::path package = dir / "side_effect.pslayout";
  assert(layouts::LayoutTemplatePackageService::ExportPackage(
      layout, ToUtf8(package), &error));
  const auto entries = tests::zip::ReadEntries(package);
  for (const auto &entry : entries) {
    if (!entry.isDirectory &&
        entry.name.rfind("resources/layout_images/", 0) == 0)
      assert(!layouts::LayoutImageResourceRegistry::Get().HasResourceBytes(
          entry.name));
  }
}

// Verifies legacy JSON parser and image-resolution warnings are preserved together.
void TestLegacyJsonWarningsArePreserved(const fs::path &dir) {
  const fs::path legacy = dir / "legacy.json";
  const std::string json = R"({
    "schemaVersion": 1,
    "layouts": [{
      "name": "Legacy",
      "unknown": true,
      "imageViews": [{
        "id": 1,
        "frame": {"x": 0, "y": 0, "width": 10, "height": 10},
        "path": "missing.png"
      }]
    }]
  })";
  WriteFile(legacy, json);
  layouts::LayoutTemplateImportResult result;
  std::string error;
  assert(layouts::LayoutTemplatePackageService::ImportLegacyJson(
      ToUtf8(legacy), result, &error));
  bool hasImageWarning = false;
  for (const auto &warning : result.warnings)
    hasImageWarning = hasImageWarning ||
                      warning.find("Legacy JSON image could not be resolved") != std::string::npos;
  assert(hasImageWarning);
}

} // namespace

// Runs focused portable layout package service coverage.
int main() {
  const wxInitializer initializer;
  assert(initializer.IsOk());
  const fs::path dir = fs::temp_directory_path() / "perastage_layout_package_test";
  std::error_code ec;
  fs::remove_all(dir, ec);
  ec.clear();
  assert(fs::create_directories(dir, ec) && !ec);
  layouts::LayoutImageResourceRegistry::Get().Clear();
  runtime_storage::SetRuntimeRootOverrideForTests(dir / "runtime");
  TestRoundTripWithoutImages(dir);
  TestImagePortabilityAndDeduplication(dir);
  TestImageDirectoryIsNotAFile(dir);
  TestRegistryFallback(dir);
  TestFailedExportPreservesDestination(dir);
  TestArchiveEntryValidation(dir);
  TestExportValidationHasNoImportSideEffects(dir);
  TestLegacyJsonWarningsArePreserved(dir);
  layouts::LayoutImageResourceRegistry::Get().Clear();
  runtime_storage::SetRuntimeRootOverrideForTests({});
  fs::remove_all(dir, ec);
  assert(!ec);
  return 0;
}
