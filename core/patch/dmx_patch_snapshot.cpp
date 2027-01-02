/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/dmx_patch_snapshot.h"
#include "fixture_patch_service.h"
#include "fixture_visual_color.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <tuple>

namespace dmx_patch {
std::optional<Address> ReadAddress(const std::string &raw) {
  using namespace perastage::patch;
  if (!IsDmxValue(raw)) return {};
  const auto text = TrimDmx(raw);
  const auto dot = text.find('.');
  const auto first = *DmxInteger(text.substr(0, dot), false);
  Universe number = 0;
  const auto parsed = std::from_chars(first.data(), first.data() + first.size(), number);
  if (parsed.ec != std::errc{}) return {};
  if (dot == std::string_view::npos)
    return Address{(number - 1) / 512 + 1, static_cast<int>((number - 1) % 512 + 1)};
  return Address{number, std::stoi(*DmxInteger(text.substr(dot + 1), false))};
}
bool Cell::Conflict() const {
  return !occupants.empty() && std::any_of(occupants.begin(), occupants.end(),
      [&](const auto &entry) { return entry.uuid != occupants.front().uuid ||
          entry.gdtfBreak != occupants.front().gdtfBreak; });
}
namespace {
std::string Join(const std::set<std::string> &values) {
  std::string result;
  for (const auto &value : values) {
    if (!result.empty()) result += " / ";
    result += value;
  }
  return result;
}
}
const gdtf::GdtfDmxModeNode *ResolveAllocation(const gdtf::GdtfModeChannelDocument &doc,
                                              const std::string &name, Allocation &allocation) {
  if (name.empty()) return nullptr;
  const gdtf::GdtfDmxModeNode *mode = nullptr;
  for (const auto &candidate : doc.modes) {
    if (candidate.name != name) continue;
    if (mode) return nullptr;
    mode = &candidate;
  }
  if (!mode) return nullptr;
  allocation.known = true;
  for (const auto &channel : mode->channels) {
    if (channel.virtualChannel) continue;
    if (!channel.effectiveDmxBreak || *channel.effectiveDmxBreak < 1) {
      allocation.unresolved = true;
      continue;
    }
    const auto id = perastage::patch::MvrBreak(*channel.effectiveDmxBreak);
    allocation.declared.insert(id);
    if (channel.offsets.empty()) allocation.uncertainBreaks.insert(id);
    for (const auto &offset : channel.offsets) {
      if (!offset.valid || !offset.normalized || *offset.normalized < 1 ||
          *offset.normalized > std::numeric_limits<int>::max())
        allocation.uncertainBreaks.insert(id);
      else allocation.offsets[id].insert(static_cast<int>(*offset.normalized));
    }
  }
  allocation.unresolved |= !allocation.uncertainBreaks.empty();
  return mode;
}

Snapshot BuildSnapshot(const MvrScene &scene, Universe universe, const DocumentResolver &resolve, Preview preview) {
  Snapshot result;
  result.universe = universe;
  std::vector<const Fixture *> fixtures;
  for (const auto &[uuid, fixture] : scene.fixtures) fixtures.push_back(&fixture);
  std::sort(fixtures.begin(), fixtures.end(), [](auto a, auto b) { return a->uuid < b->uuid; });
  // Index only physical bytes, including those outside the displayed universe.
  std::map<std::pair<Universe, int>, std::pair<Allocation *, std::string>> owners;
  for (const auto *fixture : fixtures) {
    const auto &f = *fixture;
    auto &allocation = result.allocations[f.uuid];
    allocation.mode = f.gdtfMode;
    allocation.spec = f.gdtfSpec;
    allocation.primary = f.address;
    allocation.original = f.dmxAddresses;
    std::set<std::pair<Issue, std::string>> reported;
    auto issue = [&](Issue code, const std::string &detail = {}) {
      if (code == Issue::InvalidBreak || code == Issue::InvalidAddress) allocation.invalid = true;
      if (reported.emplace(code, detail).second)
        result.diagnostics.push_back({f.uuid, code, detail});
    };
    result.fixtures[f.uuid] = {f.instanceName.empty() ? f.typeName : f.instanceName,
        f.fixtureIdText.empty() ? std::to_string(f.fixtureId) : f.fixtureIdText,
        f.function, ResolveFixturePresentationColor(f).colorHex};
    const auto resolved = perastage::patch::ResolveFixturePatch(f);
    // Even malformed source data stays untouched. Unambiguous valid breaks can
    // still be visualized alongside diagnostics for the incomplete assignment.
    const auto &addresses = resolved ? resolved.addresses : f.dmxAddresses;
    auto &starts = allocation.starts;
    allocation.invalid = !resolved;
    std::set<std::string> seen, ambiguous;
    if (addresses) {
      for (const auto &entry : addresses->entries) {
        const auto key = perastage::patch::DmxInteger(entry.breakId.value_or("0"), true);
        const auto start = ReadAddress(entry.value);
        if (!key || key->front() == '-') {
          if (start) allocation.ambiguousStarts.push_back(*start);
          issue(Issue::InvalidBreak);
          continue;
        }
        if (!seen.insert(*key).second) {
          if (ambiguous.insert(*key).second && starts.contains(*key))
            allocation.ambiguousStarts.push_back(starts.at(*key));
          if (start) allocation.ambiguousStarts.push_back(*start);
        }
        if (!start) { issue(Issue::InvalidAddress, entry.value); continue; }
        starts[*key] = *start;
        result.universes.insert(start->universe);
      }
      for (const auto &key : ambiguous) { starts.erase(key); issue(Issue::InvalidBreak, key); }
    } else if (!f.address.empty()) {
      if (const auto start = ReadAddress(f.address)) {
        starts["0"] = *start;
        result.universes.insert(start->universe);
      } else issue(Issue::InvalidAddress, f.address);
    }
    if (starts.empty()) issue(Issue::Unpatched);
    const auto document = resolve ? resolve(f) : nullptr;
    const auto *mode = document ? ResolveAllocation(*document, f.gdtfMode, allocation) : nullptr;
    if (!mode) { issue(Issue::UnresolvedDefinition); continue; }
    // Compatibility is an explicitly requested source-layout preview, never a
    // repair or an alternative physical break allocation. Only declared bytes
    // of unresolved channels are shown relative to the existing primary start.
    auto previewChannel = [&](const gdtf::GdtfDmxChannelNode &channel) {
      const auto primary = starts.find("0");
      if (preview != Preview::DeclaredOffsets || primary == starts.end() || primary->second.universe != universe) return;
      std::string attribute, functions;
      for (const auto &logical : channel.logicalChannels) {
        if (!attribute.empty()) attribute += " / ";
        attribute += logical.attributeInfo.pretty.empty() ? logical.attribute : logical.attributeInfo.pretty;
        for (const auto &function : logical.channelFunctions) {
          if (!functions.empty()) functions += " / ";
          functions += function.name;
        }
      }
      for (size_t byte = 0; byte < channel.offsets.size(); ++byte) {
        const auto &declared = channel.offsets[byte];
        if (!declared.valid || !declared.value || *declared.value < 1 ||
            *declared.value > std::numeric_limits<int>::max()) continue;
        const auto physical = static_cast<std::uint64_t>(primary->second.channel) + *declared.value - 1;
        if (physical <= 512)
          result.cells[physical - 1].provisional.push_back({f.uuid, channel.effectiveDmxBreak.value_or(0),
              static_cast<int>(*declared.value), static_cast<int>(byte), attribute, functions});
      }
    };
    bool overflow = false, unresolved = false;
    for (const auto &channel : mode->channels) {
      if (channel.virtualChannel) continue;
      const SourceChannel source{channel.rawOffset, channel.rawDmxBreak, channel.geometry};
      if (!channel.effectiveDmxBreak || *channel.effectiveDmxBreak < 1 || channel.offsets.empty()) {
        allocation.unresolved = true;
        result.diagnostics.push_back({f.uuid, Issue::UnresolvedChannel, {}, source});
        previewChannel(channel);
        continue;
      }
      const auto key = perastage::patch::MvrBreak(*channel.effectiveDmxBreak);
      const auto start = starts.find(key);
      if (start == starts.end()) {
        result.diagnostics.push_back({f.uuid, Issue::Unpatched, key, source});
        previewChannel(channel);
        continue;
      }
      std::set<std::string> attributes, functions;
      for (const auto &logical : channel.logicalChannels) {
        const auto label = logical.attributeInfo.pretty.empty() ? logical.attribute : logical.attributeInfo.pretty;
        if (!label.empty()) attributes.insert(label);
        for (const auto &function : logical.channelFunctions)
          if (!function.name.empty()) functions.insert(function.name);
      }
      for (size_t byte = 0; byte < channel.offsets.size(); ++byte) {
        const auto &offset = channel.offsets[byte];
        if (!offset.valid || !offset.normalized || *offset.normalized < 1 ||
            *offset.normalized > std::numeric_limits<int>::max()) { unresolved = true; continue; }
        const auto physical = static_cast<std::uint64_t>(start->second.channel) + *offset.normalized - 1;
        if (physical > 512) { overflow = true; continue; }
        const auto [owner, first] = owners.try_emplace(
            std::pair{start->second.universe, static_cast<int>(physical)}, &allocation, key);
        const auto &[other, otherKey] = owner->second;
        if (!first && (other != &allocation || key != otherKey)) {
          allocation.overlaps.insert(key);
          other->overlaps.insert(otherKey);
        }
        if (start->second.universe != universe) continue;
        result.cells[physical - 1].occupants.push_back({f.uuid, *channel.effectiveDmxBreak,
            static_cast<int>(*offset.normalized), static_cast<int>(byte), Join(attributes), Join(functions)});
      }
    }
    if (unresolved) issue(Issue::UnresolvedChannel);
    if (overflow) issue(Issue::Overflow);
  }
  for (auto &cell : result.cells) {
    auto &entries = cell.occupants;
    std::sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
      return std::tie(a.uuid, a.gdtfBreak, a.offset, a.byteIndex, a.attribute, a.functions) <
             std::tie(b.uuid, b.gdtfBreak, b.offset, b.byteIndex, b.attribute, b.functions);
    });
    entries.erase(std::unique(entries.begin(), entries.end()), entries.end());
    result.provisional += !cell.provisional.empty();
    result.occupied += !entries.empty();
    result.conflicts += cell.Conflict();
  }
  return result;
}
} // namespace dmx_patch
