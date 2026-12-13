#pragma once
#include "LegendContent.h"
#include "LayoutVisibility.h"
#include "fixture_visual_color.h"
#include "mvrscene.h"
#include <map>

namespace layouts {
struct LegendFixtureData {
  std::string typeName, symbolKey, identity, path, manufacturer;
  int channels;
};

// Resolve resources only for eligible fixtures. The caller owns all IO and
// may share profile metadata between rows.
template<class Resolve>
std::vector<LegendSourceItem> AggregateLegend(const MvrScene &scene,
    const LayoutContentFilter &filter, Resolve resolve) {
  struct LegendAggregate {
    int count = 0;
    std::string manufacturer, mode;
    std::optional<int> channelCount;
    bool mixedChannels = false;
    std::string symbolKey;
    std::string persistentSymbolIdentity;
    std::string gdtfPath;
    std::vector<FixtureVisualColorResult> colors;
  };
  auto hidden = layouts::ResolveContent(scene, filter);
  std::map<std::string, LegendAggregate> aggregates;
  for (const auto &[uuid, fixture] : scene.fixtures) {
    if (hidden && hidden->Contains(MvrNodeType::Fixture, uuid)) continue;
    const auto data = resolve(fixture);
    const int chCount = data.channels;
    LegendAggregate &agg = aggregates[data.typeName];
    // A dash denotes conflicting values, including known/unknown mixtures.
    auto accumulate = [&](std::string &current, const std::string &value) {
      if (!agg.count) current = value;
      else if (current != value) current = "-";
    };
    accumulate(agg.mode, fixture.gdtfMode);
    accumulate(agg.manufacturer, data.manufacturer);
    if (chCount < 0) agg.mixedChannels = true;
    agg.count += 1;
    if (chCount >= 0) {
      if (!agg.channelCount.has_value()) {
        agg.channelCount = chCount;
      } else if (agg.channelCount.value() != chCount) {
        agg.mixedChannels = true;
      }
    }

    // Select a deterministic semantic representative for mixed fixture variants.
    if (agg.persistentSymbolIdentity.empty() ||
        data.identity < agg.persistentSymbolIdentity) {
      agg.persistentSymbolIdentity = data.identity;
      agg.gdtfPath = data.path;
      agg.symbolKey = data.symbolKey;
    }

    agg.colors.push_back(ResolveFixturePresentationColor(fixture));
  }

  std::vector<LegendSourceItem> items;
  items.reserve(aggregates.size());
  for (const auto &[typeName, agg] : aggregates) {
    LegendSourceItem item;
    item.typeName = typeName;
    item.count = agg.count;
    item.mode = agg.mode;
    item.manufacturer = agg.manufacturer;
    if (agg.channelCount.has_value() && !agg.mixedChannels)
      item.channelCount = agg.channelCount;
    item.symbolKey = agg.symbolKey;
    item.persistentSymbolIdentity = agg.persistentSymbolIdentity;
    item.gdtfPath = agg.gdtfPath;
    const FixtureVisualColorAggregate color =
        AggregateFixtureVisualColors(agg.colors);
    if (!color.mixed)
      item.symbolFillHex = color.colorHex;
    items.push_back(item);
  }

  return items;
}
} // namespace layouts
