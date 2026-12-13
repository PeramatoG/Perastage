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
#include "LayoutDocumentEdit.h"
#include "LayoutElementStack.h"
#include "LayoutManager.h"
#include <limits>

namespace layouts {
bool LayoutManager::EditElements(const std::string &name,
    const std::function<LayoutDefinition(const LayoutDefinition &)> &edit,
    const std::string &description, std::string *error, bool presentationOnly) {
  if (error) error->clear();
  const bool result = ApplyMutation(description, [&](LayoutCollection &candidate) {
    try {
      for (auto &page : candidate.Items()) {
        if (page.name != name) continue;
        page = edit(page);
        return true;
      }
      throw std::invalid_argument("Layout page does not exist.");
    } catch (const std::exception &e) {
      if (error) *error = e.what();
      return false;
    }
  }, true, presentationOnly);
  if (!result && error && error->empty()) *error = "Layout mutation could not be published.";
  return result;
}
bool LayoutManager::AlignElements(const std::string &name,
    const std::vector<LayoutElementRef> &refs, alignment::Reference reference,
    alignment::Operation operation, bool origins, std::string *error) {
  return EditElements(name, [&](const auto &page) {
    return layouts::AlignElements(page, refs, reference, operation, origins);
  }, "align layout elements", error);
}
bool LayoutManager::TranslateElements(const std::string &name,
    const std::vector<LayoutElementRef> &refs, double dx, double dy, std::string *error) {
  return EditElements(name, [&](const auto &page) {
    return layouts::TranslateElements(page, refs, dx, dy);
  }, "move layout elements", error);
}
std::vector<LayoutElementRef> LayoutManager::DuplicateViewsAndLegends(
    const std::string &name, const std::vector<LayoutElementRef> &refs) {
  std::vector<LayoutElementRef> copies;
  if (refs.empty()) return copies;
  const bool committed = ApplyMutation("duplicate layout views and legends",
      [&](LayoutCollection &candidate) {
    for (auto &page : candidate.Items()) {
      if (page.name != name) continue;
      const auto original = page;
      const auto firstLegend = page.legendViews.size();
      for (auto ref : refs) {
        bool added = false;
        VisitElement(original, ref, [&](const auto &item) {
          using T = std::decay_t<decltype(item)>;
          if constexpr (std::is_same_v<T, Layout2DViewDefinition> ||
                        std::is_same_v<T, LayoutLegendDefinition>) {
            auto copy = item;
            copy.id = copy.zIndex = 0;
            copy.frame.x += 10;
            copy.frame.y += 10;
            if constexpr (std::is_same_v<T, Layout2DViewDefinition>) {
              added = candidate.UpdateLayout2DView(name, copy);
              if (added) copies.push_back({ref.kind, page.view2dViews.back().id});
            } else {
              added = candidate.UpdateLayoutLegend(name, copy);
              if (added) copies.push_back({ref.kind, page.legendViews.back().id});
            }
          }
        });
        if (!added) return false;
      }
      // Resolve after allocation so selection order cannot affect the link.
      for (auto i = firstLegend; i < page.legendViews.size(); ++i) {
        auto &options = page.legendViews[i].options;
        if (options.ambiguous) continue;
        const auto it = std::ranges::find(refs, options.viewport);
        if (it != refs.end()) options.viewport = copies[it - refs.begin()];
      }
      return true;
    }
    return false;
  }, true, true);
  if (!committed) copies.clear();
  return copies;
}

bool LayoutManager::DeleteElements(const std::string &name,
    const std::vector<LayoutElementRef> &refs, std::string *error) {
  return EditElements(name, [&](const auto &page) {
    return layouts::DeleteElements(page, refs);
  }, "delete layout elements", error);
}
bool LayoutManager::SetElementFrame(const std::string &name, LayoutElementRef element,
                                    ViewportFramePoints frame) {
  return EditElements(name, [&](const LayoutDefinition &page) {
    auto candidate = page;
    layouts::SetElementFrame(candidate, element, frame);
    return candidate;
  }, "edit layout element frame", nullptr, true);
}

bool LayoutManager::SetElementAppearance(const std::string &name, LayoutElementRef element,
                                         LayoutElementAppearance appearance) {
  if (appearance.outlineWidthPt && !IsLayoutOutlineWidth(*appearance.outlineWidthPt))
    return false;
  return EditElements(name, [&](const LayoutDefinition &page) {
    auto candidate = page;
    if (!VisitElement(candidate, element, [&](auto &item) {
      if constexpr (requires { item.drawFrame; }) {
        if (appearance.outline) item.drawFrame = *appearance.outline;
        appearance.outline.reset();
      }
      if constexpr (requires { item.solidBackground; }) {
        if (appearance.solidBackground) item.solidBackground = *appearance.solidBackground;
        appearance.solidBackground.reset();
      }
      item.appearance = appearance;
    })) throw std::invalid_argument("Layout element does not exist on this page.");
    return candidate;
  }, "style layout element", nullptr, true);
}
std::optional<int> LayoutManager::AddScaleAnnotation(const std::string &name,
                                                      LayoutScaleAnnotation annotation) {
  const bool added = EditElements(name, [&](const LayoutDefinition &page) {
    if (ResolveScaleAnnotation(page, annotation).status != ScaleStatus::Resolved)
      throw std::invalid_argument("Scale annotation requires a viewport with a valid drawing scale.");
    const auto stack = BuildElementStack(page);
    const int maximumZ = stack.empty() ? -1 : stack.back().zIndex;
    int maximumId = 0;
    for (const auto &item : page.scaleAnnotations) maximumId = std::max(maximumId, item.id);
    if (maximumZ == std::numeric_limits<int>::max() || maximumId == std::numeric_limits<int>::max())
      throw std::invalid_argument("Layout element range exhausted.");
    auto candidate = page;
    annotation.id = maximumId + 1;
    annotation.zIndex = maximumZ + 1;
    AnchorScaleBarToPaper(page, annotation);
    candidate.scaleAnnotations.push_back(annotation);
    return candidate;
  }, "add scale annotation", nullptr, true);
  return added ? std::optional(annotation.id) : std::nullopt;
}

bool LayoutManager::UpdateScaleAnnotation(const std::string &name,
                                           const LayoutScaleAnnotation &annotation) {
  if (!ValidScaleAnnotation(annotation)) return false;
  return EditElements(name, [&](const LayoutDefinition &page) {
    auto candidate = page;
    auto item = std::ranges::find(candidate.scaleAnnotations, annotation.id, &LayoutScaleAnnotation::id);
    if (item == candidate.scaleAnnotations.end())
      throw std::invalid_argument("Scale annotation does not exist on this page.");
    auto updated = annotation;
    if (updated.source != item->source)
      AnchorScaleBarToPaper(page, *item);
    if (!updated.paperLengthPt && updated.distanceMeters == item->distanceMeters)
      updated.paperLengthPt = item->paperLengthPt;
    AnchorScaleBarToPaper(page, updated);
    const auto status = ResolveScaleAnnotation(page, updated).status;
    if (((annotation.source != item->source || annotation.ambiguousSource != item->ambiguousSource) && status != ScaleStatus::Resolved) ||
        (status == ScaleStatus::InvalidScale &&
         ResolveScaleAnnotation(page, *item).status != ScaleStatus::InvalidScale))
      throw std::invalid_argument("Invalid scale annotation for the selected viewport.");
    const int z = item->zIndex;
    *item = updated;
    item->zIndex = z;
    return candidate;
  }, "edit scale annotation", nullptr, true);
}

bool LayoutManager::SetElementStackPosition(const std::string &name,
                                            LayoutElementRef element,
                                            std::size_t position) {
  return EditElements(name, [&](const LayoutDefinition &page) {
    auto stack = BuildElementStack(page);
    const auto from = std::find_if(stack.begin(), stack.end(),
                                  [&](const auto &entry) { return entry.element == element; });
    if (from == stack.end() || position == 0 || position > stack.size() ||
        stack.size() > std::numeric_limits<int>::max())
      throw std::invalid_argument("Invalid Layout stacking position.");
    const auto to = stack.begin() + (position - 1);
    if (from == to) return page;
    if (from < to) std::rotate(from, from + 1, to + 1);
    else std::rotate(to, from, from + 1);

    // Dense indices express the new order even when old indices had gaps or ties.
    std::vector<int> indices(stack.size());
    for (std::size_t i = 0; i < stack.size(); ++i)
      indices[stack[i].stableOrder] = static_cast<int>(i);
    auto candidate = page;
    std::size_t index = 0;
    VisitElementsInStackTieOrder(candidate, [&](LayoutElementRef, int &zIndex) {
      zIndex = indices[index++];
    });
    return candidate;
  }, "stack layout element", nullptr, true);
}
} // namespace layouts
