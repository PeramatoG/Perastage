// This file is part of Perastage. License: GPL-3.0-or-later.
#include "layout_properties_provider.h"

#include "LayoutDocumentEdit.h"
#include "LayoutElementStack.h"
#include "layout_text_properties.h"
#include "layout_scale_properties.h"
#include "layout_scale_preview.h"
#include "typography/font_resources.h"
#include "viewer2dcommandrenderer.h"
#include "viewer2dpanel.h"

#include <array>
#include <wx/intl.h>

namespace gui::layoutproperties {
namespace {
using namespace properties;
using layouts::LayoutElementKind;
using layouts::LayoutElementRef;
using layouts::ViewportFramePoints;
constexpr std::array kFrameFields = {&ViewportFramePoints::x, &ViewportFramePoints::y,
                                      &ViewportFramePoints::width, &ViewportFramePoints::height};

wxString ElementName(LayoutElementKind kind) {
  switch (kind) {
  case LayoutElementKind::View2D: return _("2D View");
  case LayoutElementKind::Legend: return _("Legend");
  case LayoutElementKind::EventTable: return _("Event Table");
  case LayoutElementKind::Text: return _("Text Box");
  case LayoutElementKind::Image: return _("Image");
  case LayoutElementKind::ScaleAnnotation: return _("Scale annotation");
  default: return {};
  }
}

wxString FontName(std::string_view reference) {
  auto name = typography::DecodeFontReference(reference).family;
  if (name.empty() || name == "Noto Sans") name = typography::kDefaultFamily;
  return wxString::FromUTF8(name.data(), name.size());
}

void AddText(Sheet &sheet, const layouts::LayoutTextDefinition &text) {
  const auto data = layouttext::InspectTypography(text);
  const auto editable = data.editable;
  sheet.sections.push_back({_("Content"), {
      {Info, _("Text"), wxString::FromUTF8(data.content), false, true},
      {Advanced, _("Edit Text..."), Action{"pencil"}, true},
  }});
  auto &type = sheet.sections.emplace_back(Section{_("Typography"), {}}).rows;
  const auto add = [&](Property id, const wxString &label, std::optional<Value> value,
                       NumberFormat format = {}) {
    type.push_back({id, label, value.value_or(Value{_("Mixed")}),
                    editable && value.has_value(), false, format});
  };
  add(Font, _("Font family"), data.font ? std::optional<Value>{
       editable ? Value{properties::Font{*data.font, *data.bold, *data.italic}}
                : Value{FontName(*data.font)}} : std::nullopt);
  add(Size, _("Size (pt)"), data.size ? std::optional<Value>{double(*data.size)} : std::nullopt,
      {.decimals = 0, .characters = 3, .minimum = 6, .maximum = 72});
  add(Bold, _("Bold"), data.bold ? std::optional<Value>{*data.bold} : std::nullopt);
  add(Italic, _("Italic"), data.italic ? std::optional<Value>{*data.italic} : std::nullopt);
  add(Alignment, _("Alignment"), data.alignment ? std::optional<Value>{Choice{
      {_("Align start"), _("Align center"), _("Align end"), _("Justify")}, int(*data.alignment)}} : std::nullopt);
  add(Ink, _("Color"), data.color ? std::optional<Value>{*data.color} : std::nullopt);
}

void AddViewport(Sheet &sheet, const layouts::Layout2DViewDefinition &view,
                 Units::DistanceUnitSystem units) {
  const std::array orientations = {_("Top"), _("Front"), _("Side"), _("Bottom")};
  const int orientation = view.camera.view;
  const bool fixed = view.scaleMode == layouts::ViewportScaleMode::Fixed;
  auto &rows = sheet.sections.emplace_back(Section{_("Viewport properties"), {}}).rows;
  const bool imperial = units == Units::DistanceUnitSystem::Imperial;
  const auto addCenter = [&](double x, double y) {
    rows.push_back({Info, imperial ? _("Center horizontal (ft)") : _("Center horizontal (m)"),
                    Units::DistanceMillimetersToDisplay(x * 1000.0, units)});
    rows.push_back({Info, imperial ? _("Center vertical (ft)") : _("Center vertical (m)"),
                    Units::DistanceMillimetersToDisplay(y * 1000.0, units)});
  };
  rows.push_back({Info, _("Orientation"),
      orientation >= 0 && orientation < int(orientations.size()) ? orientations[orientation] : wxString{}});
  rows.push_back({Info, _("Scale mode"), fixed ? _("Fixed") : _("Free / Variable")});
  if (fixed && view.physicalScale) {
    rows.push_back({Info, _("Drawing scale 1:"), view.physicalScale->denominator});
    addCenter(view.physicalScale->centerX, view.physicalScale->centerY);
  } else {
    Viewer2DViewState state;
    state.viewportWidth = view.camera.viewportWidth;
    state.viewportHeight = view.camera.viewportHeight;
    state.zoom = view.camera.zoom;
    state.offsetPixelsX = view.camera.offsetPixelsX;
    state.offsetPixelsY = view.camera.offsetPixelsY;
    state.view = static_cast<Viewer2DView>(orientation);
    viewer2d::Viewer2DViewBounds bounds;
    if (viewer2d::ComputeViewBounds(state, bounds)) {
      addCenter(layouts::ViewportHorizontalSign(orientation) * (bounds.minX + bounds.maxX) / 2,
                (bounds.minY + bounds.maxY) / 2);
    }
  }
  rows.push_back({Content, _("Content filters"), Action{"list-filter"}, true});
  rows.push_back({Advanced, _("Edit View..."), Action{"pencil"}, true});
}

wxColour ToWxColor(const layouts::LayoutColor &rgb) {
  return wxColour(rgb[0], rgb[1], rgb[2]);
}

void AddAppearance(Sheet &sheet, const auto &item) {
  using T = std::decay_t<decltype(item)>;
  const auto &style = item.appearance;
  const bool outline = [&] {
    if constexpr (requires { item.drawFrame; }) return item.drawFrame;
    else if constexpr (std::is_same_v<T, layouts::LayoutScaleAnnotation>)
      return style.outline.value_or(layouts::HasScaleBar(item));
    else return style.outline.value_or(!std::is_same_v<T, layouts::LayoutImageDefinition>);
  }();
  auto &rows = sheet.sections.emplace_back(Section{_("Appearance"), {}}).rows;
  rows.push_back({Frame, _("Show outline"), outline, true});
  rows.push_back({OutlineColor, _("Outline color"),
                  ToWxColor(style.outlineColor.value_or(layouts::kLayoutBlack)), outline});
  rows.push_back({OutlineWidth, _("Outline width (pt)"),
                  style.outlineWidthPt.value_or(layouts::kDefaultOutlineWidthPt), outline, false,
                  {.decimals = 2, .characters = 5, .increment = 0.1,
                   .minimum = 0.1, .maximum = 20}});

  if constexpr (std::is_same_v<T, layouts::LayoutTextDefinition> ||
                std::is_same_v<T, layouts::LayoutLegendDefinition> ||
                std::is_same_v<T, layouts::LayoutEventTableDefinition> ||
                std::is_same_v<T, layouts::LayoutScaleAnnotation>) {
    const bool solid = [&] {
      if constexpr (requires { item.solidBackground; }) return item.solidBackground;
      else return style.solidBackground.value_or(!std::is_same_v<T, layouts::LayoutScaleAnnotation>);
    }();
    rows.push_back({Background, _("Solid background"), solid, true});
    rows.push_back({BackgroundColor, _("Background color"),
                    ToWxColor(style.backgroundColor.value_or(layouts::kLayoutWhite)), solid});
  }
}

} // namespace

properties::Sheet Build(const layouts::LayoutDefinition *page,
                        const Context &context) {
  Sheet sheet{context.revision, _("No Layout selected"), {}};
  if (!page) return sheet;
  const auto paperFormat = PaperNumberFormat(context.units);
  const double paperScale = PaperUnitsPerPoint(context.units);
  const bool imperial = context.units == Units::DistanceUnitSystem::Imperial;
  const auto widthLabel = imperial ? _("Width (in)") : _("Width (mm)");
  const auto heightLabel = imperial ? _("Height (in)") : _("Height (mm)");
  std::vector<layouts::ElementFrame> selected;
  for (auto ref : context.selection)
    layouts::VisitElement(*page, ref, [&](const auto &item) {
      if constexpr (std::is_same_v<std::decay_t<decltype(item)>, layouts::LayoutScaleAnnotation>)
        selected.push_back({ref, MeasureLayoutScalePreview(item,
            layouts::ResolveScaleAnnotation(*page, item), context.units)});
      else
        selected.push_back({ref, layouts::ElementFramePoints(item, *page)});
    });
  if (selected.empty()) {
    const auto count = page->view2dViews.size() + page->legendViews.size() +
        page->eventTables.size() + page->textViews.size() + page->imageViews.size() + page->scaleAnnotations.size();
    sheet.title = _("Document");
    auto gridFormat = paperFormat;
    const double displayPerMm = print::kPointsPerMillimeter * paperScale;
    gridFormat.minimum = layouts::kMinGridStepMm * displayPerMm;
    gridFormat.maximum = layouts::kMaxGridStepMm * displayPerMm;
    sheet.sections.push_back({_("Page setup"), {
      {Name, _("Layout name"), wxString::FromUTF8(page->name), true},
      {Paper, _("Page size"), Choice{{_("A3"), _("A4")}, int(page->pageSetup.pageSize)}, true},
      {Orientation, _("Orientation"), Choice{{_("Portrait"), _("Landscape")}, int(page->pageSetup.landscape)}, true},
      {Info, widthLabel, page->pageSetup.PageWidthPt() * paperScale, false, false, paperFormat},
      {Info, heightLabel, page->pageSetup.PageHeightPt() * paperScale, false, false, paperFormat},
      {GridStep, imperial ? _("Grid spacing (in)") : _("Grid spacing (mm)"),
       page->gridStepMm * displayPerMm, true, false, gridFormat},
      {Info, _("Elements"), wxString::Format("%zu", count)},
    }});
    return sheet;
  }

  const auto ref = selected.front().element;
  const bool single = selected.size() == 1;
  sheet.title = single ? wxString::Format("%s #%d", ElementName(ref.kind), ref.id)
      : wxString::Format(wxPLURAL("%zu element selected", "%zu elements selected",
                                 selected.size()), selected.size());
  auto &geometry = sheet.sections.emplace_back(Section{_("Transform"), {}}).rows;
  const std::array labels = {imperial ? _("X (in)") : _("X (mm)"),
                             imperial ? _("Y (in)") : _("Y (mm)"), widthLabel, heightLabel};
  for (size_t n = 0; n < kFrameFields.size(); ++n) {
    const auto field = kFrameFields[n];
    const double amount = selected.front().frame.*field;
    const bool same = std::all_of(selected.begin(), selected.end(),
                                  [&](const auto &item) { return item.frame.*field == amount; });
    auto format = paperFormat;
    if (n >= 2) {
      format.minimum = paperScale;
      --format.characters;
    }
    geometry.push_back({int(X) + int(n), labels[n],
                        same ? Value{amount * paperScale} : Value{_("Mixed")},
                        single && (n < 2 || ref.kind != LayoutElementKind::ScaleAnnotation), false, format});
  }
  if (!single) {
    sheet.sections.push_back({_("Alignment"), {
        {Info, _("Use the Alignment toolbar for the selection."), wxString{}},
    }});
    return sheet;
  }

  const auto stack = layouts::BuildElementStack(*page);
  const auto entry = std::find_if(stack.begin(), stack.end(),
                                  [&](const auto &value) { return value.element == ref; });
  const double position = double(entry - stack.begin() + 1);
  sheet.sections.push_back({_("Stacking order"), {
      {StackPosition, _("Z-order"), position, stack.size() > 1, false,
       {.decimals = 0, .characters = 4, .minimum = 1, .maximum = double(stack.size())}},
      {BringFront, _("Bring to Front"), Action{"bring-to-front"}, true},
      {SendBack, _("Send to Back"), Action{"send-to-back"}, true},
  }});
  layouts::VisitElement(*page, ref, [&](const auto &item) {
    using T = std::decay_t<decltype(item)>;
    AddAppearance(sheet, item);
    if constexpr (std::is_same_v<T, layouts::LayoutTextDefinition>) AddText(sheet, item);
    else if constexpr (std::is_same_v<T, layouts::Layout2DViewDefinition>)
      AddViewport(sheet, item, context.units);
    else if constexpr (std::is_same_v<T, layouts::LayoutLegendDefinition>) {
      const auto &options = item.options;
      Choice source{{_("Entire project"), _("Custom filters")}, 0};
      if (options.source == layouts::LegendSource::Custom) source.selected = 1;
      for (const auto &view : page->view2dViews) {
        if (options.source == layouts::LegendSource::Viewport && options.viewport.id == view.id)
          source.selected = static_cast<int>(source.options.size());
        source.options.push_back(wxString::Format(_("2D View #%d"), view.id));
      }
      if (!layouts::LegendFilter(*page, options)) {
        source.selected = static_cast<int>(source.options.size());
        source.options.push_back(options.source == layouts::LegendSource::Unknown
            ? _("Unknown source") : _("Source viewport is missing"));
      }
      sheet.sections.push_back({_("Legend"), {
          {Population, _("Content source"), source, true},
          {Quantity, _("Quantity"), options.quantity, true},
          {Manufacturer, _("Manufacturer"), options.manufacturer, true},
          {ModeColumn, _("DMX mode"), options.mode, true},
          {Total, _("Total quantity"), options.total, true},
          {ChannelColumn, _("Show channel column"), item.showChannelColumn, true},
          {Font, _("Font family"), properties::Font{item.fontFamily, false, false}, true},
          {LegendSize, _("Text size (pt)"), options.textSize, true, false,
              {.decimals = 1, .characters = 6, .minimum = 0, .maximum = 72}},
          {RowHeight, _("Row height (pt)"), options.rowHeight, true, false,
              {.decimals = 1, .characters = 6, .minimum = 0, .maximum = 500}},
          {Info, _("0 = automatic"), wxString{}},
          {Advanced, _("Edit Legend and Symbols..."), Action{"pencil"}, true},
      }});
      if (options.source == layouts::LegendSource::Custom)
        sheet.sections.back().rows.push_back({Content, _("Content filters"), Action{"list-filter"}, true});
    } else if constexpr (std::is_same_v<T, layouts::LayoutEventTableDefinition>) {
      sheet.sections.push_back({_("Event Table"), {
          {Font, _("Font family"), properties::Font{item.fontFamily, false, false}, true},
          {Advanced, _("Edit Event Table..."), Action{"pencil"}, true},
      }});
    } else if constexpr (std::is_same_v<T, layouts::LayoutScaleAnnotation>) {
      AddScaleProperties(sheet, *page, item, context);
    } else {
      sheet.sections.push_back({_("Image"), {{Advanced, _("Edit Image..."), Action{"pencil"}, true}}});
    }
  });
  return sheet;
}

} // namespace gui::layoutproperties
