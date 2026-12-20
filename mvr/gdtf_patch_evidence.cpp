/* This file is part of Perastage, licensed under GPL-3.0-or-later. */
#include "gdtf_patch_evidence.h"
#include <algorithm>
#include <charconv>
#include <map>
#include <set>

namespace mvr::gdtf_patch_evidence {
namespace {
int PositiveInteger(const std::string &text) {
  int value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} && end == text.data() + text.size() && value > 0 ? value : 0;
}
struct Observation {
  int intervals = 0;
  std::map<int, int> gaps;
  std::map<int, int> intervalsByUniverse;
  std::set<std::string> modes;
  bool invalid = false;
};
}
// Positive space is advisory. Overlapping starts provide no spacing evidence.
// Reserve negative values for structurally unsupported patch data.
std::unordered_map<std::string, int> AvailableSpace(const std::vector<Entry> &patch) {
  std::map<int, std::map<int, std::vector<std::string>>> starts;
  std::unordered_map<std::string, int> limits;
  for (const auto &entry : patch) {
    if (entry.multipleBreaks)
      limits[entry.type] = -1;
    if (entry.address.empty())
      continue;
    const auto dot = entry.address.find('.');
    const int universe = PositiveInteger(entry.address.substr(0, dot));
    const int start = dot == std::string::npos ? 0 : PositiveInteger(entry.address.substr(dot + 1));
    if (!universe || !start || start > 512)
      limits[entry.type] = -1;
    else
      starts[universe][start].push_back(entry.type);
  }
  for (const auto &[universe, addresses] : starts) {
    int next = 513;
    for (auto it = addresses.rbegin(); it != addresses.rend(); ++it) {
      for (const auto &type : it->second) {
        const int space = it->second.size() == 1 ? next - it->first : 0;
        auto [limit, inserted] = limits.emplace(type, space);
        if (!inserted)
          limit->second = std::min(limit->second, space);
      }
      next = it->first;
    }
  }
  return limits;
}

std::unordered_map<std::string, int> RepeatedSpacing(const std::vector<Entry> &patch) {
  std::map<int, std::map<int, std::vector<const Entry *>>> universes;
  std::unordered_map<std::string, Observation> evidence;
  for (const auto &entry : patch) {
    auto &observation = evidence[entry.type];
    observation.modes.insert(entry.mode);
    const auto dot = entry.address.find('.');
    const int universe = dot == std::string::npos ? 0 : PositiveInteger(entry.address.substr(0, dot));
    const int address = dot == std::string::npos ? 0 : PositiveInteger(entry.address.substr(dot + 1));
    if (universe <= 0 || address <= 0 || address > 512) {
      observation.invalid = true;
      continue;
    }
    observation.intervalsByUniverse.try_emplace(universe, 0);
    universes[universe][address].push_back(&entry);
  }
  for (const auto &[universe, addresses] : universes) {
    const Entry *previous = nullptr;
    int previousAddress = 0;
    for (const auto &[address, entries] : addresses) {
      if (entries.size() != 1) {
        for (const auto *entry : entries)
          evidence[entry->type].invalid = true;
        previous = nullptr;
        continue;
      }
      const auto *entry = entries.front();
      if (previous && previous->type == entry->type && previous->mode == entry->mode) {
        auto &observation = evidence[entry->type];
        ++observation.intervals;
        ++observation.intervalsByUniverse[universe];
        ++observation.gaps[address - previousAddress];
      }
      previous = entry;
      previousAddress = address;
    }
  }
  std::unordered_map<std::string, int> hints;
  for (const auto &[type, observation] : evidence) {
    if (observation.invalid || observation.intervals < 2 ||
        observation.modes.size() != 1)
      continue;
    // Compare intervals within universes only. Independent runs must each
    // repeat the same gap before we pool evidence across a universe boundary.
    if (observation.intervalsByUniverse.size() > 1 &&
        (observation.gaps.size() != 1 ||
         std::any_of(observation.intervalsByUniverse.begin(), observation.intervalsByUniverse.end(),
                     [](const auto &run) { return run.second < 2; })))
      continue;
    // Allow occasional unused slots only above a well-supported spacing.
    const auto [gap, votes] = *observation.gaps.begin();
    if (votes == observation.intervals ||
        (votes >= 3 && votes * 4 >= observation.intervals * 3))
      hints[type] = gap;
  }
  return hints;
}
}
