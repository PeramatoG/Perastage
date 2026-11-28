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
#include "LayoutManager.h"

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
} // namespace layouts
