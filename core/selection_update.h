// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "configservices.h"

namespace selection_update {
using Ids = std::vector<std::string>;
using Setter = void (SelectionState::*)(const Ids &);

// Direct table selections supersede dimension and explicit group selection.
inline bool SetDirect(SelectionState &state, Ids &dimensions, const Ids &current,
                      const Ids &requested, Setter setter) {
  if (dimensions.empty() && current == requested && state.GetSelectedGroupObjects().empty())
    return false;
  dimensions.clear();
  (state.*setter)(requested);
  state.SetSelectedGroupObjects({});
  return true;
}

// Keep the longest prefix that can be obtained by deselection alone.
// A command can remove and re-add a target in the same publication.
inline void RetainCommandPrefixes(SelectionState &state,
    const scene_grouping::ObjectSelection &selection) {
  auto retainPrefix = [&](const auto &current, const auto &requested, auto setter) {
    if (current == requested) return;
    auto next = requested.begin();
    for (const auto &id : current)
      if (next != requested.end() && id == *next) ++next;
    if (next != requested.end())
      (state.*setter)(std::vector<std::string>(requested.begin(), next));
  };
  retainPrefix(state.GetSelectedFixtures(), selection.fixtures, &SelectionState::SetSelectedFixtures);
  retainPrefix(state.GetSelectedTrusses(), selection.trusses, &SelectionState::SetSelectedTrusses);
  retainPrefix(state.GetSelectedSupports(), selection.supports, &SelectionState::SetSelectedSupports);
  retainPrefix(state.GetSelectedSceneObjects(), selection.sceneObjects, &SelectionState::SetSelectedSceneObjects);
  retainPrefix(state.GetSelectedGroupObjects(), selection.groupObjects, &SelectionState::SetSelectedGroupObjects);
}
} // namespace selection_update
