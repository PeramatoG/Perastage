/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#include "gdtf_resolution_resources.h"
#include "../mvr/gdtf_mode_identity.h"
#include <algorithm>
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
  const auto supported = [](const auto &mode) { return !mode.unsupportedBreaks; };
  // An exact authored name takes priority, including names that normalize alike.
  for (const auto &mode : profile.modes)
    if (!name.empty() && mode.name == name && supported(mode))
      return {mode.name, ModeEvidence::ImportedName};
  const auto normalized = NormalizeMode(name);
  AutomaticMode named;
  for (const auto &mode : profile.modes) {
    if (normalized.empty() || NormalizeMode(mode.name) != normalized)
      continue;
    if (!named.mode.empty())
      return {}; // A normalized-name collision must not pick the first mode.
    if (!supported(mode))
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
      if (ModeIdentity(mode.name) != key || !supported(mode) ||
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
      supported(profile.modes.front()) && profile.modes.front().footprint > 0)
    return {profile.modes.front().name, ModeEvidence::Inferred};
  if (described && request.requestedFootprint > 0 && channels != request.requestedFootprint)
    return {};
  const int footprint = described ? channels :
      request.requestedFootprint > 0 ? request.requestedFootprint : patchSpacing;
  if (footprint <= 0)
    return {};
  AutomaticMode result;
  for (const auto &mode : profile.modes) {
    if (!supported(mode) || mode.footprint != footprint)
      continue;
    if (!result.mode.empty())
      return {};
    result = {mode.name, described ? ModeEvidence::ChannelDescription :
        request.requestedFootprint > 0
        ? ModeEvidence::OriginalFootprint : ModeEvidence::PatchSpacing};
  }
  return result;
}

Profile CatalogProfile(const mvr::gdtf_catalog_matcher::RankedCandidate &candidate) {
  Profile profile;
  profile.manufacturer = candidate.manufacturer;
  profile.model = candidate.fixtureName;
  profile.modes = candidate.modes;
  profile.usable = !profile.modes.empty();
  return profile;
}

std::string ReviewMode(const Profile &profile,
                       const mvr::gdtf_catalog_matcher::GdtfDownloadRequest &request,
                       int patchSpacing) {
  using namespace mvr::gdtf_catalog_matcher;
  if (!request.policy.preselect || request.importedModes.size() > 1 ||
      request.patchCapacity < 0 || !ProfileIdentityCompatible(profile, request))
    return {};
  const auto &name = request.importedModes.empty() || request.importedModes.front().empty()
      ? request.requestedMode : request.importedModes.front();
  const auto normalized = NormalizeMode(name);
  const auto number = ExplicitModeNumber(normalized);
  const auto automatic = ResolveAutomaticMode(profile, request, patchSpacing);
  const bool infer = request.policy.infer && request.policy.acceptance != Acceptance::Strict;
  // Console profiles sometimes omit a trailing slot. Allow a review-only
  // near match when the patch independently supports a catalog mode.
  const bool generic = normalized.empty() || normalized == "dmxmode";
  const bool knownMaker = !IsUnknownManufacturer(request.manufacturer) ||
      std::any_of(request.authoritativeFixtureNames.begin(), request.authoritativeFixtureNames.end(),
          [&](const auto &model) {
            return BuildCanonicalFixtureModel(model).canonicalText !=
                   BuildCanonicalFixtureModel(model, profile.manufacturer).canonicalText;
          });
  // A numeric console label corroborated by the actual footprint describes
  // channel count, but cannot establish a request for another product's emulation.
  const bool channelCountOnly = infer && knownMaker && request.requestedFootprint > 0 &&
      normalized == std::to_string(request.requestedFootprint);
  int best = 0;
  std::string selected;
  for (const auto &mode : profile.modes) {
    if (mode.name.empty() || mode.unsupportedBreaks) continue;
    const auto key = NormalizeMode(mode.name);
    const auto ordinal = ExplicitModeNumber(key);
    if (!number.empty() && !ordinal.empty() && ordinal != number) continue;
    int score = 0;
    if (request.requestedFootprint > 0 && mode.footprint != request.requestedFootprint) {
      // A single gap is weaker than repeated spacing. Only use available
      // space to corroborate a sole mode, never to choose among variants.
      const bool spacing = patchSpacing > 0 ? patchSpacing == mode.footprint :
          profile.modes.size() == 1 && request.patchCapacity == mode.footprint;
      if (!infer || !knownMaker || !spacing || mode.footprint <= 0 ||
          mode.footprint > 512 || mode.footprint - request.requestedFootprint != 1 ||
          (!generic && ModeIdentity(name) != ModeIdentity(mode.name) &&
           (number.empty() || number != ordinal)))
        continue;
      score = 2;
    } else if (!automatic.mode.empty() && automatic.mode == mode.name)
      score = 8;
    else if (infer && !generic && ModeIdentity(name) == ModeIdentity(mode.name))
      score = 7;
    else if (infer && !number.empty() && ordinal == number)
      score = 6;
    else if (infer && number.empty() && request.requestedFootprint > 0)
      score = 4;
    else if (infer && generic && patchSpacing > 0 && mode.footprint == patchSpacing)
      score = 2;
    if (!score) continue;
    if (channelCountOnly && score == 4 && key.find("emulation") != std::string::npos)
      --score;
    // A repeated interval may distinguish otherwise equal suggestions.
    if (patchSpacing > 0 && mode.footprint == patchSpacing) ++score;
    // Review proposals must survive a different ordering in the downloaded package.
    if (score > best || (score == best && mode.name < selected)) {
      best = score;
      selected = mode.name;
    }
  }
  return selected;
}
} // namespace gdtf_resolution
