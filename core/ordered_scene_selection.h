/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once
#include "scene_grouping.h"
#include <algorithm>
#include <set>
#include <unordered_set>

// Runtime chronology only; never serialized to MVR or used to dirty the project.
class OrderedSceneSelection {
public:
  using Identity = scene_grouping::SceneTransformTarget;
  const std::vector<Identity> &Items() const { return items_; }
  // Membership without gesture information has a deterministic fallback.
  void Reconcile(MvrNodeType type, std::vector<std::string> membership) {
    std::sort(membership.begin(), membership.end());
    ReconcileOrdered(type, membership);
  }

  // A gesture supplies the order of additions only. Keep the typed view in
  // sync for consumers such as fixture distribution and sequential edits.
  std::vector<std::string> ReconcileOrdered(
      MvrNodeType type, const std::vector<std::string> &incoming) {
    std::unordered_set<std::string> pending(incoming.begin(), incoming.end());
    std::vector<std::string> typed;
    std::erase_if(items_, [&](const Identity &item) {
      if (item.type != type) return false;
      if (!pending.erase(item.uuid)) return true;
      typed.push_back(item.uuid);
      return false;
    });
    for (const auto &uuid : incoming) {
      if (uuid.empty() || !pending.erase(uuid)) continue;
      items_.push_back({type, uuid});
      typed.push_back(uuid);
    }
    return typed;
  }

  // Explicit replacement (including history snapshots) honors caller order.
  void Replace(const std::vector<Identity> &ordered) {
    std::set<std::pair<MvrNodeType, std::string>> seen;
    std::vector<Identity> unique;
    for (const auto &item : ordered)
      if (!item.uuid.empty() && seen.emplace(item.type, item.uuid).second)
        unique.push_back(item);
    items_ = std::move(unique);
  }
  void Clear() { items_.clear(); }
private:
  std::vector<Identity> items_;
};
