#pragma once

#include "symbols/project_fixture_symbol_runtime.h"
#include "symbols/fixture_symbol_availability.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>

namespace viewer2d::pdf {

inline bool ShouldLoadLegendSvgFromKey(const std::string &symbolKey) {
  if (symbols::IsProjectFixtureSymbolSource(symbolKey))
    return true;
  if (symbolKey.empty())
    return false;
  std::string extension = std::filesystem::path(symbolKey).extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return extension == ".gdtf";
}

inline const std::string &ResolveLegendFixtureSymbolSource(
    const std::string &symbolKey, const std::string &resolvedGdtfPath) {
  if (symbols::IsProjectFixtureSymbolSource(symbolKey))
    return symbolKey;
  return ShouldLoadLegendSvgFromKey(resolvedGdtfPath) ? resolvedGdtfPath : symbolKey;
}

inline std::shared_ptr<const PerastageSvgSymbolData> LoadLegendSvg(
    const std::string &key, const std::string &gdtf, SymbolViewKind view) {
  const auto &source = ResolveLegendFixtureSymbolSource(key, gdtf);
  if (!ShouldLoadLegendSvgFromKey(source)) return {};
  constexpr auto purpose = FixtureSymbolResolutionPurpose::LayoutLegend;
  auto symbol = symbol_cache::LoadUsableFixtureSymbol(source, view, nullptr, purpose);
  if (!symbol && source != gdtf && ShouldLoadLegendSvgFromKey(gdtf))
    symbol = symbol_cache::LoadUsableFixtureSymbol(gdtf, view, nullptr, purpose);
  return symbol;
}

} // namespace viewer2d::pdf
