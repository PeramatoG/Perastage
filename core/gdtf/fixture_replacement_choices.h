/* This file is part of Perastage. */
#pragma once

#include "mvrscene.h"

#include <algorithm>
#include <map>
#include <tuple>

namespace fixture_replacement {

struct Choice {
  std::string typeName;
  std::string reference;
  std::string mode;
  std::string physicalPath;
};

// Groups by resolved resource identity and mode. An unresolved authored
// reference stays selectable so the caller can report a resource error.
template <class ResolveResource>
std::vector<Choice> CollectChoices(const MvrScene &scene, ResolveResource resolve) {
  std::map<std::string, std::pair<std::string, std::string>> resources;
  std::map<std::pair<std::string, std::string>, Choice> choices;
  for (const auto &[uuid, fixture] : scene.fixtures) {
    if (fixture.gdtfSpec.empty())
      continue;
    auto [resource, added] = resources.try_emplace(fixture.gdtfSpec);
    if (added)
      resource->second = resolve(fixture);
    const auto &[identity, path] = resource->second;
    const auto key = std::pair{identity, fixture.gdtfMode};
    Choice choice{fixture.typeName, fixture.gdtfSpec, fixture.gdtfMode, path};
    auto [found, inserted] = choices.try_emplace(key, choice);
    if (!inserted && std::tie(choice.typeName, choice.reference) <
                         std::tie(found->second.typeName, found->second.reference))
      found->second = std::move(choice);
  }
  std::vector<Choice> result;
  result.reserve(choices.size());
  for (auto &[key, choice] : choices)
    result.push_back(std::move(choice));
  std::sort(result.begin(), result.end(), [](const Choice &left, const Choice &right) {
    return std::tie(left.typeName, left.mode, left.reference, left.physicalPath) <
           std::tie(right.typeName, right.mode, right.reference, right.physicalPath);
  });
  return result;
}

} // namespace fixture_replacement
