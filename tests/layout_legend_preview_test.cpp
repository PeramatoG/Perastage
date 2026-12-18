#include "layoutlegendrenderer.h"
#include "pdf/layout_pdf_legend_renderer.h"
#include "pdf/pdf_unicode_fonts.h"
#include "legend_composition_adapter.h"
#include "typography/font_resources.h"
#include "symbols/fixture_symbol_availability.h"

#include <cassert>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <wx/app.h>

class LegendTestApp : public wxApp {
public:
  bool OnInit() override { return true; }
};
wxIMPLEMENT_APP_NO_MAIN(LegendTestApp);

using namespace layouts::composition;
static void SamePlan(const LegendCompositionPlan &a, const LegendCompositionPlan &b) {
  assert(a.fontIdentity == b.fontIdentity && a.fontSize == b.fontSize && a.rowHeight == b.rowHeight);
  assert(a.typeColumn.width == b.typeColumn.width && a.typeColumn.x == b.typeColumn.x);
  assert(a.countColumn.x == b.countColumn.x && a.channelColumn.x == b.channelColumn.x);
  assert(a.text.size() == b.text.size() && a.rows.size() == b.rows.size() && a.symbols.size() == b.symbols.size());
  for (size_t i=0; i<a.rows.size(); ++i) {
    assert(a.rows[i].nameLines == b.rows[i].nameLines);
    assert(a.rows[i].frame.y == b.rows[i].frame.y && a.rows[i].frame.height == b.rows[i].frame.height);

  }
  for (size_t i=0; i<a.text.size(); ++i) {
    assert(a.text[i].clip.x == b.text[i].clip.x && a.text[i].clip.y == b.text[i].clip.y && a.text[i].clip.width == b.text[i].clip.width);
    assert(a.text[i].text == b.text[i].text && a.text[i].baseline.x == b.text[i].baseline.x && a.text[i].baseline.y == b.text[i].baseline.y);
  }
  for (size_t i=0; i<a.symbols.size(); ++i) {
    assert(a.symbols[i].view == b.symbols[i].view && a.symbols[i].draw.x == b.symbols[i].draw.x);
    assert(a.symbols[i].draw.y == b.symbols[i].draw.y && a.symbols[i].scale == b.symbols[i].scale);
  }
}
// Small uncached fixture meshes must keep thin device-pixel outlines when
// their metre-space geometry is fitted into a paper-space legend cell.
static void TestFallbackStrokes() {
  layouts::LegendResolvedItem item;
  item.typeName=item.displayName="Small fallback"; item.symbolKey="fallback-only";
  SymbolDefinitionSnapshot snapshot;
  SymbolDefinition symbol; symbol.symbolId=1;
  symbol.key={item.symbolKey + kLegendGeometrySymbolSuffix,SymbolViewKind::Bottom,1};
  symbol.bounds={{-0.02f,-0.02f},{0.02f,0.02f}};
  RectangleCommand rectangle; rectangle.x=-0.02f; rectangle.y=-0.02f; rectangle.w=rectangle.h=0.04f;
  rectangle.stroke.width=1; rectangle.hasFill=false;
  symbol.localCommands.commands.emplace_back(rectangle);
  symbol.localCommands.metadata.push_back({true,false});
  snapshot.emplace(1,symbol);
  layouts::LayoutLegendDefinition legend;
  for(double zoom : {1.0,2.0,4.0}) {
    LegendCompositionPlan plan;
    const auto image=gui::RenderLegendImage({int(300*zoom),int(100*zoom)},
        {300,100},zoom,{item},legend,&snapshot,&plan);
    assert(image.IsOk() && plan.symbols.size()==1);
    const auto &draw=plan.symbols[0].draw;
    const int centerX=int(plan.symbols[0].commandOriginX*zoom);
    const int centerY=int((draw.y+draw.height/2)*zoom);
    assert(centerX>=2 && centerX+2<image.GetWidth());
    assert(centerY>=2 && centerY+2<image.GetHeight());
    for(int y=centerY-2;y<=centerY+2;++y)
      for(int x=centerX-2;x<=centerX+2;++x) assert(image.GetRed(x,y)>240);
    std::ostringstream stream;
    LayoutLegendExportData output; output.frame={0,0,300,100}; output.items={item};
    const typography::FontPair bundled(PERASTAGE_TEST_RESOURCE_DIR);
    layout_pdf_internal::PdfUnicodeFonts catalog(bundled.catalog);
    int calls=0;
    layout_pdf_internal::RenderLegendPdf(stream,output,&snapshot,100,zoom,zoom,catalog,
        layout_pdf_internal::FloatFormatter{6},{},
        [&](const CommandBuffer &, const layout_pdf_internal::Mapping &mapping, double strokeScale) {
          assert(std::abs(mapping.scale*strokeScale-1)<1e-12); ++calls;
          return std::string{};
        });
    assert(calls==1);
  }
}
static void TestSvgContours() {
  layouts::LegendResolvedItem item;
  item.typeName = item.displayName = "SVG contour";
  item.symbolKey = "legend-test.gdtf";
  item.symbolFillHex = "#00DCDC";
  for (const double zoom : {1.0, 3.0}) {
    LegendCompositionPlan plan;
    const auto image = gui::RenderLegendImage({int(300 * zoom), int(100 * zoom)},
        {300, 100}, zoom, {item}, {}, nullptr, &plan);
    assert(image.IsOk() && !plan.symbols.empty());
    const auto &slot = plan.symbols.front().slot;
    int ink = 0, fill = 0;
    for (int y = int(slot.y * zoom); y < int((slot.y + slot.height) * zoom); ++y)
      for (int x = int(slot.x * zoom); x < int((slot.x + slot.width) * zoom); ++x) {
        ink += image.GetRed(x, y) < 70 && image.GetGreen(x, y) < 70 && image.GetBlue(x, y) < 70;
        fill += image.GetRed(x, y) < 70 && image.GetGreen(x, y) > 160 && image.GetBlue(x, y) > 160;
      }
    assert(ink > 0 && fill > 0);
  }
}

// Exercise the same staged path as Layout, including the immutable CPU work.
static void TestIncrementalLegend() {
  layouts::LegendResolvedItem project;
  project.typeName = project.displayName = "Project";
  project.symbolKey = "pstg-symbol:test:content";
  project.gdtfPath = "missing.gdtf";
  project.showSideSymbol = true;
  auto stored = project;
  stored.typeName = stored.displayName = "Stored";
  stored.symbolKey = "pstg-symbol:absent";
  stored.gdtfPath = "legend-test.gdtf";
  auto missing = project;
  missing.typeName = missing.displayName = "Missing";
  missing.symbolKey = "mesh";
  missing.showBottomSymbol = missing.showFrontSymbol = false;
  auto disabled = missing;
  disabled.symbolKey = "disabled";
  disabled.showSideSymbol = false;
  int captures = 0;
  auto capture = [&](const layouts::LegendResolvedItem &row, SymbolViewKind view) {
    ++captures;
    assert(row.symbolKey == "mesh" && view == SymbolViewKind::Right);
    return gui::LegendPreview::Snapshot{};
  };
  gui::LegendPreview draft({300, 180}, {project, stored, missing, disabled}, {}, {},
                           gui::LegendPreview::Detail::Markers);
  const auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(15);
  while (!draft.Step({300, 180}, 1, capture)) {
    assert(std::chrono::steady_clock::now() < timeout);
    std::this_thread::yield();
  }
  assert(draft.TakeImage().IsOk() && !draft.Plan().text.empty());
  assert(captures == 0 && draft.Plan().symbols.size() == 3);
  gui::LegendPreview preview({300, 180}, {project, stored, missing, disabled}, {});
  auto finish = [&](int zoom) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    const wxSize size(300 * zoom, 180 * zoom);
    while (!preview.Step(size, zoom, capture)) {
      assert(std::chrono::steady_clock::now() < deadline);
      std::this_thread::yield();
    }
    const auto image = preview.TakeImage();
    assert(image.IsOk() && image.GetSize() == size);
    assert(preview.Plan().symbols.size() == 6);
    assert(captures == 1);
    return image;
  };
  const auto initial = finish(1);
  // Interrupt a partly drawn surface and resume at a different target size.
  assert(!preview.Step({600, 360}, 2, capture));
  assert(!preview.Step({600, 360}, 2, capture));
  finish(3);
  const auto repeated = finish(1);
  assert(!std::memcmp(initial.GetData(), repeated.GetData(), 300 * 180 * 3));

  auto geometry = std::make_shared<SymbolDefinitionSnapshot>();
  SymbolDefinition mesh;
  mesh.key = {"mesh|legend-geometry", SymbolViewKind::Left, 1};
  mesh.localCommands.commands.emplace_back(LineCommand{});
  geometry->emplace(1, mesh);
  assert(viewer2d::HasLegendGeometry(geometry.get(), "mesh", SymbolViewKind::Right));
  assert(!viewer2d::HasLegendGeometry(geometry.get(), "mesh", SymbolViewKind::Front));
  assert(!viewer2d::HasLegendGeometry(geometry.get(), "mesh", SymbolViewKind::Bottom));
  gui::LegendPreview cancelled({300,180}, {missing}, {}, geometry);
  assert(!cancelled.Step({300,180}, 1, capture));
  assert(!cancelled.Step({300,180}, 1, capture));
  assert(captures == 1);
}

int main(int argc, char **argv) {
  assert(wxEntryStart(argc, argv)); assert(wxTheApp->CallOnInit());
  {
    TestIncrementalLegend();
    TestFallbackStrokes();
    TestSvgContours();
    const typography::FontPair bundled(PERASTAGE_TEST_RESOURCE_DIR);
    layout_pdf_internal::PdfUnicodeFonts catalog(bundled.catalog);
    layouts::LayoutLegendDefinition legend;
    auto styled = legend;
    styled.appearance.outline = false;
    styled.appearance.backgroundColor = layouts::LayoutColor{18, 72, 172};
    const auto colored = gui::RenderLegendImage({280, 100}, {280, 100}, 1, {}, styled, nullptr);
    assert(colored.IsOk() && colored.GetRed(270, 90) == 18 &&
           colored.GetGreen(270, 90) == 72 && colored.GetBlue(270, 90) == 172);
    styled.appearance.solidBackground = false;
    const auto transparent = gui::RenderLegendImage({280, 100}, {280, 100}, 1, {}, styled, nullptr);
    assert(transparent.IsOk() && transparent.HasAlpha() && transparent.GetAlpha(270, 90) == 0);
    const std::vector<std::string> names = {"Exterior Linear-1200 Graze", "MAC Ultra Performance", "Martin Atomic 3000 LED", "ÉclairageSüdÉclairageSüdÉclairageSüd", "É灯😀", "Explicit\nline break"};
    std::vector<layouts::LegendResolvedItem> items;
    for (const auto &name : names) {
      layouts::LegendResolvedItem item;
      item.typeName = item.displayName = name; item.count = 123; item.channelCount = 42;
      item.symbolKey = "legend-test.gdtf"; item.showSideSymbol = true; items.push_back(item);
    }
    for (int n : {0, 1, 3, 5, 20, 100}) for (int width : {120,180,300,600}) {
      auto rows = items;
      rows.resize(n, items[0]);
      legend.options = {};
      if (width == 600 && n == 3) {
        legend.options.mode = legend.options.manufacturer = legend.options.total = true;
        legend.options.quantity = false;
        legend.options.textSize = 4;
        legend.options.rowHeight = 18;
        rows[0].manufacturer = "Maker";
        rows[0].mode = "Basic";
      }
      auto resources = viewer2d::ResolveLegendComposition(rows, nullptr,
          [](const std::string &key, const std::string &, SymbolViewKind view) {
            // Keep caller-owned handles alive across composition.
            static std::vector<std::shared_ptr<const PerastageSvgSymbolData>> handles;
            handles.push_back(symbol_cache::LoadUsableFixtureSymbol(key, view));
            return handles.back().get();
          });
      resources.input.width=width; resources.input.height=100;
      resources.input.options = legend.options;
      const auto pdfPlan = ComposeLegend(resources.input, {bundled.regular,bundled.bold});
      if (n == 3 && width == 180) {
        assert((pdfPlan.rows[0].nameLines == std::array<std::string,2>{"Exterior","Linear-1200 Graze"}));
        assert((pdfPlan.rows[1].nameLines == std::array<std::string,2>{"MAC Ultra","Performance"}));
        assert((pdfPlan.rows[2].nameLines == std::array<std::string,2>{"Martin Atomic","3000 LED"}));
      }
      LayoutLegendExportData pdfLegend; pdfLegend.frame={0,0,width,100}; pdfLegend.items=rows;
      pdfLegend.options = legend.options;
      if (legend.options.total) {
        assert(pdfPlan.text.back().text == "Total: 369");
        assert(pdfPlan.countColumn.width == 0 && pdfPlan.rowHeight == 18);
        assert(std::ranges::any_of(pdfPlan.text, [](const auto &line) { return line.text == "Maker"; }));
      }
      for (const double scale : {0.5,1.0,2.0}) {
        std::ostringstream stream;
        LegendCompositionPlan rendered;
        const auto result = layout_pdf_internal::RenderLegendPdf(stream,pdfLegend,nullptr,100*scale,scale,scale,catalog,
            layout_pdf_internal::FloatFormatter{6},
            [](const std::string &key, const std::string &, SymbolViewKind view) {
              static std::vector<std::shared_ptr<const PerastageSvgSymbolData>> handles;
              handles.push_back(symbol_cache::LoadUsableFixtureSymbol(key,view)); return handles.back().get();
            }, {}, &rendered);
        SamePlan(pdfPlan,rendered);
        const layout_pdf_internal::FloatFormatter formatter(6);
        assert(stream.str().find(formatter.Format(scale)+" 0 0 "+formatter.Format(scale)) != std::string::npos);
        for (const auto &line : rendered.text) {
          for (const auto &glyph : line.glyphRun.glyphs) {
            const auto position = formatter.Format(line.baseline.x + glyph.x)+" "+
                formatter.Format(100*scale-line.baseline.y + glyph.baseline)+" Tm";
            assert(stream.str().find(position) != std::string::npos);
          }
        }
        assert(result.textSubstitutions == pdfPlan.unsupportedGlyphs);
      }
      for (double zoom : {0.5,0.8,1.0,2.0}) {
        LegendCompositionPlan preview;
        auto image=gui::RenderLegendImage({int(width*zoom),int(100*zoom)}, {width,100},zoom,rows,legend,nullptr,&preview);
        assert(image.IsOk()); SamePlan(preview,pdfPlan);
      }
    }
    if (argc > 1) {
      wxInitAllImageHandlers(); const std::filesystem::path directory(argv[1]);
      items.resize(3);
      for (int width : {120,180,300,600}) {
        LegendCompositionPlan plan;
        auto image=gui::RenderLegendImage({width*4,400},{width,100},4,items,legend,nullptr,&plan);
        assert(image.SaveFile((directory / ("parity-"+std::to_string(width)+"-preview.png")).string(),wxBITMAP_TYPE_PNG));
        assert(image.SaveFile((directory / ("parity-"+std::to_string(width)+"-preview.ppm")).string(),wxBITMAP_TYPE_PNM));
        std::ofstream clips(directory / ("parity-"+std::to_string(width)+"-clips.json"));
        clips << '[';
        for (std::size_t i=0;i<plan.text.size();++i) {
          const auto &r=plan.text[i].clip;
          clips << (i ? "," : "") << '[' << r.x << ',' << r.y << ',' << r.width << ',' << r.height << ']';
        }
        clips << "]\n";
        std::ofstream evidence(directory / ("parity-"+std::to_string(width)+"-plan.txt"));
        for (const auto &row : plan.rows) evidence << row.nameLines[0] << " / " << row.nameLines[1] << '\n';
      }
    }
  }
  wxTheApp->OnExit(); wxEntryCleanup();
}
