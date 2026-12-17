#include "gdtf_download_filename.h"
#include "../models/gdtf_package.h"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace gdtf_download_filename {
namespace {

// Replaces characters forbidden or unsafe in portable local filenames.
std::string SanitizeComponent(const std::string &value) {
  std::string result;
  result.reserve(value.size());
  bool previousSpace = false;
  for (const char character : value) {
    const unsigned char byte = static_cast<unsigned char>(character);
    const bool forbidden = byte < 32 || character == '<' || character == '>' ||
                           character == ':' || character == '"' ||
                           character == '/' || character == '\\' ||
                           character == '|' || character == '?' ||
                           character == '*';
    const char output = forbidden ? '_' : character;
    const bool isSpace = std::isspace(static_cast<unsigned char>(output)) != 0;
    if (isSpace && previousSpace)
      continue;
    result.push_back(isSpace ? ' ' : output);
    previousSpace = isSpace;
  }
  while (!result.empty() &&
         (result.front() == ' ' || result.front() == '.'))
    result.erase(result.begin());
  while (!result.empty() &&
         (result.back() == ' ' || result.back() == '.'))
    result.pop_back();
  return result;
}

// Protects Windows device names while remaining harmless on other platforms.
std::string ProtectReservedStem(std::string stem) {
  std::string upper = stem;
  std::transform(upper.begin(), upper.end(), upper.begin(), [](char character) {
    return static_cast<char>(
        std::toupper(static_cast<unsigned char>(character)));
  });
  static const std::string reserved[] = {
      "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4",
      "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3",
      "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
  if (std::find(std::begin(reserved), std::end(reserved), upper) !=
      std::end(reserved))
    stem.insert(stem.begin(), '_');
  return stem;
}

// Returns a portable revision suffix used only when the readable name collides.
std::string RevisionSuffix(const std::string &revisionId) {
  std::string suffix;
  for (const char character : revisionId) {
    const unsigned char byte = static_cast<unsigned char>(character);
    if (std::isalnum(byte) || character == '-' || character == '_')
      suffix.push_back(character);
  }
  return suffix.empty() ? "revision" : suffix;
}

} // namespace

// Builds a portable human-readable filename from authoritative catalog identity.
std::string BuildReadableFileName(const std::string &manufacturer,
                                  const std::string &fixtureName) {
  const std::string safeManufacturer = SanitizeComponent(manufacturer);
  const std::string safeFixture = SanitizeComponent(fixtureName);
  std::string stem;
  if (!safeManufacturer.empty() && !safeFixture.empty())
    stem = safeManufacturer + " " + safeFixture;
  else if (!safeFixture.empty())
    stem = safeFixture;
  else if (!safeManufacturer.empty())
    stem = safeManufacturer;
  else
    stem = "GDTF Share fixture";
  return gdtf_package::SafeName(ProtectReservedStem(stem) + ".gdtf");
}

// Chooses the readable name first and adds a stable revision only on collision.
std::filesystem::path ChooseDestination(
    const std::filesystem::path &directory, const std::string &manufacturer,
    const std::string &fixtureName, const std::string &revisionId,
    const std::string &originalFilename) {
  const auto original = gdtf_package::SafeName(originalFilename);
  const auto name = original.empty() ? BuildReadableFileName(manufacturer, fixtureName) : original;
  const auto readable = directory / std::u8string(name.begin(), name.end());
  std::error_code error;
  if (!std::filesystem::exists(readable, error))
    return readable;
  auto stem = readable.stem().u8string();
  if (stem.size() > 190) {
    size_t end = 190;
    while ((stem[end] & 0xc0) == 0x80) --end;
    stem.resize(end);
  }
  const auto base = directory / std::filesystem::path(stem);
  const auto suffix = " - " + RevisionSuffix(revisionId).substr(0, 32);
  for (int i = 1; ; ++i) {
    auto candidate = base;
    candidate += suffix + (i == 1 ? "" : "_" + std::to_string(i)) + ".gdtf";
    if (!std::filesystem::exists(candidate, error) || error)
      return candidate;
  }
}

} // namespace gdtf_download_filename
