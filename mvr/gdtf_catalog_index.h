#pragma once
#include "gdtf_catalog_matcher.h"
#include <algorithm>
#include <span>
#include <unordered_map>

namespace mvr::gdtf_catalog_matcher {

// Borrow a frozen catalog for one analysis generation. Buckets are evidence,
// never a claim that two entries represent the same physical fixture.
class CatalogIndex {
  using Buckets = std::unordered_map<std::string, std::vector<size_t>>;
  Buckets identities, tokens, manufacturers, revisions, uuids;
  std::vector<CanonicalFixtureModel> models;
  std::vector<std::vector<std::string>> normalizedModes;

public:
  const std::vector<GdtfCatalogEntry> &entries;
  CatalogIndex(std::vector<GdtfCatalogEntry> &&) = delete;
  explicit CatalogIndex(const std::vector<GdtfCatalogEntry> &snapshot,
                        const std::function<bool()> &cancel = {}) : entries(snapshot) {
    models.reserve(entries.size());
    normalizedModes.reserve(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
      if (cancel && cancel())
        return;
      const auto &entry = entries[i];
      auto &modes = normalizedModes.emplace_back();
      modes.reserve(entry.modes.size());
      for (const auto &mode : entry.modes)
        modes.push_back(NormalizeForGdtfMatch(mode.name));
      const auto maker = NormalizeForGdtfMatch(entry.manufacturer);
      manufacturers[maker].push_back(i);
      revisions[entry.rid].push_back(i);
      if (!entry.uuid.empty())
        uuids[NormalizeForGdtfMatch(entry.uuid)].push_back(i);
      auto add = [&](const std::string &name) {
        auto model = BuildCanonicalFixtureModel(name, entry.manufacturer);
        identities[model.canonicalText].push_back(i);
        identities[maker + model.canonicalText].push_back(i);
        identities[model.normalizedFullText].push_back(i);
        for (const auto &term : model.modelTerms)
          tokens[term].push_back(i);
        return model;
      };
      models.push_back(add(entry.fixtureName));
      if (!entry.longName.empty() && entry.longName != entry.fixtureName)
        add(entry.longName);
    }
  }

  const auto &Modes(size_t index) const { return normalizedModes.at(index); }
  const GdtfCatalogEntry *Revision(const std::string &rid) const {
    const auto found = revisions.find(rid);
    return found == revisions.end() ? nullptr : &entries[found->second.front()];
  }
  const CanonicalFixtureModel &Model(size_t index) const { return models.at(index); }

  // Check all revisions for a maker before the display queue is truncated.
  std::span<const size_t> ManufacturerEntries(const std::string &name) const {
    if (models.size() != entries.size()) return {};
    const auto found = manufacturers.find(NormalizeForGdtfMatch(name));
    if (found == manufacturers.end()) return {};
    return found->second;
  }

  // Include cross-manufacturer alternatives
  // and all requested aliases so ambiguous evidence stays visible.
  std::vector<size_t> Lookup(const GdtfDownloadRequest &request, bool broaden = false) const {
    std::vector<size_t> result;
    if (models.size() != entries.size())
      return result;
    auto append = [&](const Buckets &map, const std::string &key) {
      const auto found = map.find(key);
      if (!key.empty() && found != map.end())
        result.insert(result.end(), found->second.begin(), found->second.end());
    };
    for (const auto *names : {&request.authoritativeFixtureNames, &request.secondaryAliases}) {
      for (const auto &name : *names) {
        const auto model = BuildCanonicalFixtureModel(name, request.manufacturer);
        append(identities, model.canonicalText);
        append(identities, model.normalizedFullText);
        for (const auto &term : model.modelTerms) {
          const auto it = tokens.find(term);
          if (it != tokens.end() && it->second.size() <= (broaden ? 512u : 128u))
            append(tokens, term);
        }
      }
    }
    if (broaden) {
      const auto maker = NormalizeForGdtfMatch(request.manufacturer);
      const auto found = manufacturers.find(maker);
      if (found != manufacturers.end() && found->second.size() <= 512)
        append(manufacturers, maker);
    }
    append(uuids, NormalizeForGdtfMatch(request.fixtureTypeId));
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
  }
};

// Request caches are local to the consumer, independent of the immutable index.
class CatalogSearch {
  const CatalogIndex &index;
  std::vector<std::pair<GdtfDownloadRequest, CandidateRanking>> recent;

public:
  explicit CatalogSearch(const CatalogIndex &snapshot) : index(snapshot) {}
  const GdtfCatalogEntry *Revision(const std::string &rid) const { return index.Revision(rid); }
  std::string UniqueModeVariant(const GdtfDownloadRequest &request,
                                const std::function<bool()> &cancel) const;
  CandidateRanking Rank(const GdtfDownloadRequest &request,
                        const std::function<bool()> &cancel = {});
};
} // namespace mvr::gdtf_catalog_matcher
