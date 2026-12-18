// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_properties_provider.h"

#include "LayoutDocumentEdit.h"
#include "LayoutManager.h"
#include "layout_text_properties.h"
#include "layout_scale_properties.h"
#include <limits>

namespace gui::layoutproperties {
namespace {
using namespace properties;
using layouts::LayoutElementKind;
using layouts::LayoutElementRef;
using layouts::ViewportFramePoints;
constexpr std::array kFrameFields = {&ViewportFramePoints::x, &ViewportFramePoints::y,
                                      &ViewportFramePoints::width, &ViewportFramePoints::height};

bool EditFrame(layouts::LayoutManager &manager, const layouts::LayoutDefinition &page,
               LayoutElementRef ref, Property property, double amount,
               Units::DistanceUnitSystem units) {
  if (!std::isfinite(amount)) return false;
  try {
    auto frame = layouts::ResolveElementFrame(page, ref);
    const auto field = kFrameFields[property - X];
    const double scale = PaperUnitsPerPoint(units);
    const double displayFactor = std::pow(10.0, PaperNumberFormat(units).decimals);
    // Match the displayed precision without rewriting hidden residuals.
    if (std::round(amount * displayFactor) ==
        std::round(frame.*field * scale * displayFactor))
      return true;
    frame.*field = amount / scale;
    if (ref.kind == LayoutElementKind::Image && (property == Width || property == Height)) {
      layouts::VisitElement(page, ref, [&](const auto &item) {
        if constexpr (std::is_same_v<std::decay_t<decltype(item)>, layouts::LayoutImageDefinition>) {
          if (item.aspectRatio > 0 && std::isfinite(item.aspectRatio)) {
            if (property == Width) frame.height = frame.width / item.aspectRatio;
            else frame.width = frame.height * item.aspectRatio;
          }
        }
      });
    }
    return manager.SetElementFrame(page.name, ref, frame);
  } catch (const std::invalid_argument &) {
    return false;
  }
}

std::optional<layouttext::TypographyEdit> TextEdit(Property property, const Value &value) {
  using namespace layouttext;
  switch (property) {
  case Font:
    if (const auto *font = std::get_if<properties::Font>(&value)) return FontEdit{font->reference};
    break;
  case Size:
    if (const auto *size = std::get_if<double>(&value);
        size && *size >= 6 && *size <= 72 && std::trunc(*size) == *size) return SizeEdit{int(*size)};
    break;
  case Bold:
    if (const auto *bold = std::get_if<bool>(&value)) return BoldEdit{*bold};
    break;
  case Italic:
    if (const auto *italic = std::get_if<bool>(&value)) return ItalicEdit{*italic};
    break;
  case Ink:
    if (const auto *ink = std::get_if<wxColour>(&value)) return *ink;
    break;
  case Alignment:
    if (const auto *choice = std::get_if<Choice>(&value); choice && choice->selected >= 0 && choice->selected <= 3)
      return static_cast<LayoutTextExportData::Alignment>(choice->selected);
    break;
  default: break;
  }
  return std::nullopt;
}

bool EditAppearance(layouts::LayoutManager &manager, const layouts::LayoutDefinition &page,
                    LayoutElementRef ref, Property property, const Value &value) {
  std::optional<layouts::LayoutElementAppearance> candidate;
  layouts::VisitElement(page, ref, [&](const auto &item) { candidate = item.appearance; });
  if (!candidate) return false;
  if (property == Frame || property == Background) {
    const auto *enabled = std::get_if<bool>(&value);
    if (!enabled) return false;
    if (property == Frame) candidate->outline = *enabled;
    else candidate->solidBackground = *enabled;
  } else if (property == OutlineWidth) {
    const auto *width = std::get_if<double>(&value);
    if (!width || !layouts::IsLayoutOutlineWidth(*width)) return false;
    candidate->outlineWidthPt = *width;
  } else {
    const auto *color = std::get_if<wxColour>(&value);
    if (!color || !color->IsOk()) return false;
    auto &field = property == OutlineColor ? candidate->outlineColor : candidate->backgroundColor;
    field = layouts::LayoutColor{color->Red(), color->Green(), color->Blue()};
  }
  return manager.SetElementAppearance(page.name, ref, *candidate);
}
} // namespace

bool Edit(layouts::LayoutManager &manager, const Context &context,
          Property property, const properties::Value &value) {
  if (context.revision != manager.Revision()) return false;
  const auto *page = FindPage(manager.GetLayouts(), context.page);
  if (!page) return false;
  if (context.selection.empty()) {
    if (property == GridStep) {
      const auto *amount = std::get_if<double>(&value);
      if (!amount || !std::isfinite(*amount)) return false;
      const double scale = print::kPointsPerMillimeter * PaperUnitsPerPoint(context.units);
      const double factor = std::pow(10.0, PaperNumberFormat(context.units).decimals);
      if (std::round(*amount * factor) == std::round(page->gridStepMm * scale * factor))
        return true;
      return manager.SetLayoutGridStep(context.page, *amount / scale);
    }
    if (property == Name) {
      if (const auto *name = std::get_if<wxString>(&value)) {
        auto trimmed = *name;
        trimmed.Trim().Trim(false);
        return manager.RenameLayout(context.page, trimmed.utf8_string());
      }
    } else if (const auto *choice = std::get_if<Choice>(&value);
               choice && choice->selected >= 0 && choice->selected <= 1) {
      if (property == Paper) return manager.SetLayoutPageSize(context.page, static_cast<print::PageSize>(choice->selected));
      if (property == Orientation) return manager.SetLayoutOrientation(context.page, choice->selected == 1);
    }
    return false;
  }
  if (context.selection.size() != 1) return false;
  const auto ref = context.selection.front();
  if (property == BringFront || property == SendBack) {
    const auto count = page->view2dViews.size() + page->legendViews.size() +
        page->eventTables.size() + page->textViews.size() + page->imageViews.size() + page->scaleAnnotations.size();
    return std::holds_alternative<Action>(value) &&
           manager.SetElementStackPosition(page->name, ref, property == BringFront ? count : 1);
  }
  if (property == StackPosition) {
    const auto *position = std::get_if<double>(&value);
    return position && *position >= 1 && *position <= std::numeric_limits<int>::max() &&
           std::trunc(*position) == *position &&
           manager.SetElementStackPosition(page->name, ref, static_cast<std::size_t>(*position));
  }
  if (ref.kind == LayoutElementKind::ScaleAnnotation && (property == Width || property == Height))
    return false;
  if (property >= X && property <= Height) {
    const auto *amount = std::get_if<double>(&value);
    return amount && EditFrame(manager, *page, ref, property, *amount, context.units);
  }
  if (property >= Frame && property <= BackgroundColor) {
    if ((property == Background || property == BackgroundColor) &&
        (ref.kind == LayoutElementKind::View2D || ref.kind == LayoutElementKind::Image))
      return false;
    return EditAppearance(manager, *page, ref, property, value);
  }
  if (ref.kind == LayoutElementKind::ScaleAnnotation)
    return EditScaleProperties(manager, *page, ref, property, value, context);
  bool applied = false;
  const auto *flag = std::get_if<bool>(&value);
  const auto *font = std::get_if<properties::Font>(&value);
  layouts::VisitElement(*page, ref, [&](const auto &item) {
    using T = std::decay_t<decltype(item)>;
    if constexpr (std::is_same_v<T, layouts::LayoutTextDefinition>) {
      auto candidate = item;
      if (const auto style = TextEdit(property, value)) {
        if (!layouttext::ApplyTypography(candidate, *style)) return;
      } else return;
      applied = manager.UpdateLayoutText(context.page, candidate);
    } else if constexpr (std::is_same_v<T, layouts::LayoutLegendDefinition>) {
      auto candidate = item;
      if (property == ChannelColumn && flag) candidate.showChannelColumn = *flag;
      else if (property == Quantity && flag) candidate.options.quantity = *flag;
      else if (property == Manufacturer && flag) candidate.options.manufacturer = *flag;
      else if (property == ModeColumn && flag) candidate.options.mode = *flag;
      else if (property == Total && flag) candidate.options.total = *flag;
      else if (property == Population) {
        const auto *choice = std::get_if<Choice>(&value);
        if (!choice || choice->selected < 0) return;
        auto &options = candidate.options;
        if (choice->selected == 0) options.source = layouts::LegendSource::Project;
        else if (choice->selected == 1) options.source = layouts::LegendSource::Custom;
        else {
          const auto index = static_cast<size_t>(choice->selected - 2);
          if (index >= page->view2dViews.size()) return;
          options.source = layouts::LegendSource::Viewport;
          options.viewport.id = page->view2dViews[index].id;
          options.ambiguous = false;
        }
      } else if (property == LegendSize || property == RowHeight) {
        const auto *number = std::get_if<double>(&value);
        if (!number || !std::isfinite(*number) || (*number != 0 && *number < 1) ||
            *number > (property == LegendSize ? 72 : 500)) return;
        if (property == LegendSize) candidate.options.textSize = *number;
        else candidate.options.rowHeight = *number;
      }
      else if (property == Font && font) candidate.fontFamily = font->reference;
      else return;
      applied = manager.UpdateLayoutLegend(context.page, candidate);
    } else if constexpr (std::is_same_v<T, layouts::LayoutEventTableDefinition>) {
      if (property != Font || !font) return;
      auto candidate = item;
      candidate.fontFamily = font->reference;
      applied = manager.UpdateLayoutEventTable(context.page, candidate);
    }
  });
  return applied;
}
} // namespace gui::layoutproperties
