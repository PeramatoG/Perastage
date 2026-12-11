// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "LayoutCollection.h"
#include "LayoutElementRef.h"
#include <algorithm>

namespace layouts {
struct ZOrderedElement {
  LayoutElementRef element;
  int zIndex = 0;
  std::size_t stableOrder = 0;
};

// Ties follow document category and element order, as in PDF output.
template <class Page, class Visitor>
void VisitElementsInStackTieOrder(Page &page, Visitor visit) {
  const auto group = [&](auto &items, LayoutElementKind kind) {
    for (auto &item : items) visit(LayoutElementRef{kind, item.id}, item.zIndex);
  };
  group(page.view2dViews, LayoutElementKind::View2D);
  group(page.legendViews, LayoutElementKind::Legend);
  group(page.eventTables, LayoutElementKind::EventTable);
  group(page.textViews, LayoutElementKind::Text);
  group(page.imageViews, LayoutElementKind::Image);
  group(page.scaleAnnotations, LayoutElementKind::ScaleAnnotation);
}

inline void SortElementStack(std::vector<ZOrderedElement> &stack) {
  std::stable_sort(stack.begin(), stack.end(),
                   [](const auto &a, const auto &b) { return a.zIndex < b.zIndex; });
}

inline std::vector<ZOrderedElement> BuildElementStack(const LayoutDefinition &page) {
  std::vector<ZOrderedElement> stack;
  VisitElementsInStackTieOrder(page, [&](LayoutElementRef ref, int zIndex) {
    stack.push_back({ref, zIndex, stack.size()});
  });
  SortElementStack(stack);
  return stack;
}
} // namespace layouts
