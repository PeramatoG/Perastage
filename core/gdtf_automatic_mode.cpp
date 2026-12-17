/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#include "gdtf_resolution_resources.h"
#include "../mvr/gdtf_mode_identity.h"
#include <set>
#include <charconv>

namespace gdtf_resolution {
namespace {
std::string NormalizeMode(const std::string &name) {
  std::string result;
  for (unsigned char ch : name) {
    if (ch >= 'A' && ch <= 'Z')
      ch += 'a' - 'A';
    if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch >= 128)
      result += static_cast<char>(ch);
  }
  return result;
}
}
AutomaticMode ResolveAutomaticMode(
    const Profile &profile,
    const mvr::gdtf_catalog_matcher::GdtfDownloadRequest &request,
    int patchSpacing) {
  if (!profile.usable || request.internalComponent || request.patchCapacity < 0)
    return {};
  std::set<std::string> imported(request.importedModes.begin(), request.importedModes.end());
  if (imported.size() > 1)
    return {};
  const auto name = imported.empty() || imported.begin()->empty()
      ? request.requestedMode : *imported.begin();
  const auto fits = [&](const auto &mode) {
    return !mode.unsupportedBreaks && (request.patchCapacity == 0 ||
        (mode.footprint > 0 && mode.footprint <= request.patchCapacity));
  };
  // An exact authored name takes priority, including names that normalize alike.
  for (const auto &mode : profile.modes)
    if (!name.empty() && mode.name == name && fits(mode))
      return {mode.name, ModeEvidence::ImportedName};
  const auto normalized = NormalizeMode(name);
  AutomaticMode named;
  for (const auto &mode : profile.modes) {
    if (normalized.empty() || NormalizeMode(mode.name) != normalized)
      continue;
    if (!named.mode.empty())
      return {}; // A normalized-name collision must not pick the first mode.
    if (!fits(mode))
      return {};
    named = {mode.name, ModeEvidence::ImportedName};
  }
  if (!named.mode.empty())
    return named;
  using namespace mvr::gdtf_catalog_matcher;
  if (!request.policy.infer || request.policy.acceptance == Acceptance::Strict)
    return {};
  const auto key = ModeIdentity(name);
  if (!key.empty() && key != "dmxmode") {
    AutomaticMode semantic;
    for (const auto &mode : profile.modes) {
      if (ModeIdentity(mode.name) != key || !fits(mode) ||
          (request.requestedFootprint > 0 && request.requestedFootprint != mode.footprint))
        continue;
      if (!semantic.mode.empty())
        return {};
      semantic = {mode.name, ModeEvidence::Inferred};
    }
    if (!semantic.mode.empty())
      return semantic;
  }
  int channels = 0;
  const auto [end, error] = std::from_chars(normalized.data(),
      normalized.data() + normalized.size(), channels);
  const std::string_view suffix(end, normalized.data() + normalized.size() - end);
  const bool described = error == std::errc{} && channels > 0 &&
      (suffix == "channel" || suffix == "channels" || suffix == "ch");
  if (!described && !key.empty() && key != "dmxmode")
    return {};
  if (!described && request.requestedFootprint == 0 && profile.modes.size() == 1 &&
      fits(profile.modes.front()) && profile.modes.front().footprint > 0 &&
      (patchSpacing <= 0 || profile.modes.front().footprint <= patchSpacing))
    return {profile.modes.front().name, ModeEvidence::Inferred};
  if (described && ((request.requestedFootprint > 0 && channels != request.requestedFootprint) ||
                    (patchSpacing > 0 && patchSpacing < channels)))
    return {};
  const int footprint = described ? channels :
      request.requestedFootprint > 0 ? request.requestedFootprint : patchSpacing;
  if (footprint <= 0)
    return {};
  AutomaticMode result;
  for (const auto &mode : profile.modes) {
    if (!fits(mode) || mode.footprint != footprint)
      continue;
    if (!result.mode.empty())
      return {};
    result = {mode.name, described ? ModeEvidence::ChannelDescription :
        request.requestedFootprint > 0
        ? ModeEvidence::OriginalFootprint : ModeEvidence::PatchSpacing};
  }
  return result;
}
} // namespace gdtf_resolution
