/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#pragma once
#include "fixture_patch_service.h"
#include "gdtf/gdtf_mode_channel_browser.h"
#include <charconv>
#include <limits>

namespace fixture_replacement {
// Check existing MVR assignments without changing the resource binding.
inline std::string ValidateModePatch(const Fixture &candidate, const gdtf::GdtfDmxModeNode &mode) {
  using namespace perastage::patch;
  auto patch = ResolveFixturePatch(candidate);
  if (!patch)
    return patch.detail;
  if (!patch.addresses) {
    // Older and manually patched fixtures may only have a primary projection.
    if (patch.primary.empty()) return {};
    if (!IsDmxValue(patch.primary)) return "Invalid DMX address: " + patch.primary;
    patch.addresses.emplace().entries.push_back({"0", patch.primary});
  }
  for (const auto &entry : patch.addresses->entries) {
    const auto key = DmxInteger(entry.breakId.value_or("0"), false);
    int index = -1;
    if (key) {
      const auto number = std::from_chars(key->data(), key->data() + key->size(), index);
      if (number.ec != std::errc{})
        index = -1;
    }
    const auto footprint = index < 0 || index == std::numeric_limits<int>::max()
        ? mode.footprintsByBreak.end() : mode.footprintsByBreak.find(index + 1);
    // Primary addresses may represent planning for a zero-channel fixture.
    if (index != 0 && footprint == mode.footprintsByBreak.end())
      return "DMX break " + entry.breakId.value_or("0") +
             " does not exist in mode " + candidate.gdtfMode;
    if (footprint != mode.footprintsByBreak.end()) {
      // Computing a channel does not require the universe to fit in the
      // legacy editable integer range.
      const auto value = TrimDmx(entry.value);
      const auto dot = value.find('.');
      const auto digits = DmxInteger(dot == std::string_view::npos
                                        ? value : value.substr(dot + 1), false);
      if (!digits)
        return "Invalid DMX address: " + entry.value;
      int channel = 0;
      for (const char digit : *digits)
        channel = (channel * 10 + digit - '0') % 512;
      if (channel == 0)
        channel = 512;
      if (footprint->second > 513 - channel)
        return "DMX address " + entry.value + " exceeds the universe in mode " +
               candidate.gdtfMode;
    }
  }
  return {};
}

} // namespace fixture_replacement
