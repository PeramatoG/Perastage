#include "symbols/project_fixture_symbol_runtime.h"
#include "layout_element_surface.h"
#include "layoutlegendrenderer.h"
#include "paper_stroke_mapping.h"
#include "projectutils.h"
#include "logger.h"
#include "typography/font_resources.h"
#include "document_text_renderer.h"
#include "legend_composition_adapter.h"
#include "symbols/fixture_symbol_availability.h"
#include "viewer2dcommandrenderer.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <future>
#include <atomic>
#include <set>
#include <utility>
#include <tuple>
#include <wx/dcgraph.h>
#include <wx/graphics.h>

namespace {
struct LegendRenderState {
  CanvasTransform current{};
  std::vector<CanvasTransform> stack;
};

struct LegendLocalPoint {
  double x = 0.0;
  double y = 0.0;
};

LegendLocalPoint ApplyLegendTransform(const Transform2D &t, float x, float y) {
  return {t.a * x + t.c * y + t.tx, t.b * x + t.d * y + t.ty};
}

Transform2D ComposeLegendTransform(const Transform2D &a, const Transform2D &b) {
  Transform2D out;
  out.a = a.a * b.a + a.c * b.b;
  out.b = a.b * b.a + a.d * b.b;
  out.c = a.a * b.c + a.c * b.d;
  out.d = a.b * b.c + a.d * b.d;
  out.tx = a.a * b.tx + a.c * b.ty + a.tx;
  out.ty = a.b * b.tx + a.d * b.ty + a.ty;
  return out;
}

viewer2d::Viewer2DRenderPoint MapLegendPoint(
    const Transform2D &localTransform, const CanvasTransform &currentTransform,
    const viewer2d::Viewer2DRenderMapping &mapping, float x, float y) {
  LegendLocalPoint transformed = ApplyLegendTransform(localTransform, x, y);
  double tx = transformed.x * currentTransform.scale + currentTransform.offsetX;
  double ty = transformed.y * currentTransform.scale + currentTransform.offsetY;
  double mappedX = mapping.offsetX + (tx - mapping.minX) * mapping.scale;
  double mappedY = mapping.offsetY + mapping.drawHeight -
                   (ty - mapping.minY) * mapping.scale;
  return viewer2d::Viewer2DRenderPoint{mappedX, mappedY};
}

class LegendSymbolBackend;

void RenderLegendCommandBuffer(const CommandBuffer &buffer,
                               const Transform2D &localTransform,
                               const SymbolDefinitionSnapshot *symbols,
                               LegendSymbolBackend &backend,
                               const viewer2d::Viewer2DRenderMapping &mapping);

void RenderLegendDrawCommand(const CanvasCommand &command,
                             const Transform2D &localTransform,
                             const CanvasTransform &currentTransform,
                             const SymbolDefinitionSnapshot *symbols,
                             LegendSymbolBackend &backend,
                             const viewer2d::Viewer2DRenderMapping &mapping,
                             bool drawStrokes, bool drawFills);

wxColour ToWxColor(const CanvasColor &color) {
  auto clamp = [](float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255.0f);
  };
  return wxColour(clamp(color.r), clamp(color.g), clamp(color.b),
                  clamp(color.a));
}

wxColour ResolveLegendSvgFillColor(const std::optional<std::string> &hexColor) {
  if (!hexColor.has_value())
    return wxColour(224, 224, 224);

  wxColour parsed(wxString::FromUTF8(hexColor.value()));
  if (!parsed.IsOk())
    return wxColour(224, 224, 224);
  return parsed;
}

using PaperPoint = viewer2d::Viewer2DRenderPoint;
struct PaperPath {
  std::vector<PaperPoint> points;
  std::vector<size_t> breaks;
  CanvasColor color;
  double width = 0, radius = 0;
  bool closed = false, svgFill = false;
};

struct PaperSymbol {
  std::vector<PaperPath> paths;
  size_t commands = 0, points = 0, fills = 0, contours = 0, segments = 0;
  long long compileUs = 0;
};

// Compile the command stream in paper coordinates once. This backend does not
// construct native pens, touch a graphics context or access the live scene.
class LegendSymbolBackend {
public:
  LegendSymbolBackend(PaperSymbol &output, double strokeScale,
                      const std::atomic<bool> &cancelled)
      : target(output), scale(strokeScale), stop(cancelled) {}
  void SetRenderMode(bool strokes, bool fills) {
    drawStrokes = strokes;
    drawFills = fills;
  }
  void DrawLine(PaperPoint a, PaperPoint b, const CanvasStroke &stroke, double width) {
    DrawPolyline({a,b}, stroke, width);
  }
  void DrawPolyline(const std::vector<PaperPoint> &points,
                    const CanvasStroke &stroke, double width) {
    if (drawStrokes && width > 0) Add(points, stroke.color, width * scale, false);
  }
  void DrawPolygon(const std::vector<PaperPoint> &points, const CanvasStroke &stroke,
                   const CanvasFill *fill, double width) {
    if (drawFills && fill) Add(points, fill->color, 0, true);
    if (drawStrokes && width > 0) Add(points, stroke.color, width * scale, true);
  }
  void DrawCircle(PaperPoint center, double radius, const CanvasStroke &stroke,
                  const CanvasFill *fill, double width) {
    if (drawFills && fill) Add({center}, fill->color, 0, true, radius);
    if (drawStrokes && width > 0) Add({center}, stroke.color, width * scale, true, radius);
  }
  PaperSymbol &target;
  double scale;
  const std::atomic<bool> &stop;
private:
  bool drawStrokes = true, drawFills = true;
  void Add(const std::vector<PaperPoint> &points, CanvasColor color,
           double width, bool closed, double radius = 0) {
    if (points.empty()) return;
    target.points += points.size();
    target.paths.push_back({points, {}, color, width, radius, closed});
  }
};

void RenderLegendDrawCommand(const CanvasCommand &command,
                             const Transform2D &localTransform,
                             const CanvasTransform &currentTransform,
                             const SymbolDefinitionSnapshot *symbols,
                             LegendSymbolBackend &backend,
                             const viewer2d::Viewer2DRenderMapping &mapping,
                             bool drawStrokes, bool drawFills) {
  auto strokeWidth = [&](float width) { return width * mapping.scale; };
  std::visit(
      [&](auto &&cmd) {
        using T = std::decay_t<decltype(cmd)>;
        if constexpr (std::is_same_v<T, LineCommand>) {
          if (!drawStrokes)
            return;
          viewer2d::Viewer2DRenderPoint p0 = MapLegendPoint(
              localTransform, currentTransform, mapping, cmd.x0, cmd.y0);
          viewer2d::Viewer2DRenderPoint p1 = MapLegendPoint(
              localTransform, currentTransform, mapping, cmd.x1, cmd.y1);
          backend.DrawLine(p0, p1, cmd.stroke, strokeWidth(cmd.stroke.width));
        } else if constexpr (std::is_same_v<T, PolylineCommand>) {
          if (!drawStrokes || cmd.points.size() < 4)
            return;
          std::vector<viewer2d::Viewer2DRenderPoint> points;
          points.reserve(cmd.points.size() / 2);
          for (size_t i = 0; i + 1 < cmd.points.size(); i += 2) {
            points.push_back(MapLegendPoint(localTransform, currentTransform,
                                            mapping, cmd.points[i],
                                            cmd.points[i + 1]));
          }
          backend.DrawPolyline(points, cmd.stroke,
                               strokeWidth(cmd.stroke.width));
        } else if constexpr (std::is_same_v<T, PolygonCommand>) {
          if ((!drawStrokes && (!drawFills || !cmd.hasFill)) ||
              cmd.points.size() < 6)
            return;
          std::vector<viewer2d::Viewer2DRenderPoint> points;
          points.reserve(cmd.points.size() / 2);
          for (size_t i = 0; i + 1 < cmd.points.size(); i += 2) {
            points.push_back(MapLegendPoint(localTransform, currentTransform,
                                            mapping, cmd.points[i],
                                            cmd.points[i + 1]));
          }
          const CanvasFill *fill =
              (drawFills && cmd.hasFill) ? &cmd.fill : nullptr;
          backend.DrawPolygon(points, cmd.stroke, fill,
                              strokeWidth(cmd.stroke.width));
        } else if constexpr (std::is_same_v<T, RectangleCommand>) {
          if (!drawStrokes && (!drawFills || !cmd.hasFill))
            return;
          std::vector<float> pts = {cmd.x, cmd.y,         cmd.x + cmd.w,
                                    cmd.y, cmd.x + cmd.w, cmd.y + cmd.h,
                                    cmd.x, cmd.y + cmd.h};
          std::vector<viewer2d::Viewer2DRenderPoint> points;
          points.reserve(pts.size() / 2);
          for (size_t i = 0; i + 1 < pts.size(); i += 2) {
            points.push_back(MapLegendPoint(localTransform, currentTransform,
                                            mapping, pts[i], pts[i + 1]));
          }
          const CanvasFill *fill =
              (drawFills && cmd.hasFill) ? &cmd.fill : nullptr;
          backend.DrawPolygon(points, cmd.stroke, fill,
                              strokeWidth(cmd.stroke.width));
        } else if constexpr (std::is_same_v<T, CircleCommand>) {
          if (!drawStrokes && (!drawFills || !cmd.hasFill))
            return;
          viewer2d::Viewer2DRenderPoint center = MapLegendPoint(
              localTransform, currentTransform, mapping, cmd.cx, cmd.cy);
          float sx = std::sqrt(localTransform.a * localTransform.a +
                               localTransform.b * localTransform.b);
          float sy = std::sqrt(localTransform.c * localTransform.c +
                               localTransform.d * localTransform.d);
          float scale = (sx + sy) * 0.5f;
          double radius =
              cmd.radius * scale * currentTransform.scale * mapping.scale;
          const CanvasFill *fill =
              (drawFills && cmd.hasFill) ? &cmd.fill : nullptr;
          backend.DrawCircle(center, radius, cmd.stroke, fill,
                             strokeWidth(cmd.stroke.width));
        } else if constexpr (std::is_same_v<T, SymbolInstanceCommand>) {
          if (!symbols)
            return;
          auto it = symbols->find(cmd.symbolId);
          if (it == symbols->end())
            return;
          Transform2D combined =
              ComposeLegendTransform(localTransform, cmd.transform);
          RenderLegendCommandBuffer(it->second.localCommands, combined, symbols,
                                    backend, mapping);
        } else {
          (void)cmd;
        }
      },
      command);
}

void RenderLegendCommandBuffer(const CommandBuffer &buffer,
                               const Transform2D &localTransform,
                               const SymbolDefinitionSnapshot *symbols,
                               LegendSymbolBackend &backend,
                               const viewer2d::Viewer2DRenderMapping &mapping) {
  LegendRenderState state{};
  std::vector<size_t> group;
  std::string currentSource;

  auto hasStroke = [&](size_t idx) {
    return idx < buffer.metadata.size() ? buffer.metadata[idx].hasStroke : true;
  };
  auto hasFill = [&](size_t idx) {
    return idx < buffer.metadata.size() ? buffer.metadata[idx].hasFill : true;
  };

  auto flushGroup = [&]() {
    if (group.empty())
      return;
    backend.SetRenderMode(true, false);
    for (size_t idx : group) {
      if (backend.stop) return;
      if (!hasStroke(idx))
        continue;
      RenderLegendDrawCommand(buffer.commands[idx], localTransform,
                              state.current, symbols, backend, mapping, true,
                              false);
    }
    backend.SetRenderMode(false, true);
    for (size_t idx : group) {
      if (backend.stop) return;
      if (!hasFill(idx))
        continue;
      RenderLegendDrawCommand(buffer.commands[idx], localTransform,
                              state.current, symbols, backend, mapping, false,
                              true);
    }
    group.clear();
  };

  auto handleBarrier = [&](const auto &cmd) {
    using T = std::decay_t<decltype(cmd)>;
    if constexpr (std::is_same_v<T, SaveCommand>) {
      state.stack.push_back(state.current);
    } else if constexpr (std::is_same_v<T, RestoreCommand>) {
      if (!state.stack.empty()) {
        state.current = state.stack.back();
        state.stack.pop_back();
      }
    } else if constexpr (std::is_same_v<T, TransformCommand>) {
      state.current = cmd.transform;
    } else if constexpr (std::is_same_v<T, SymbolInstanceCommand>) {
      RenderLegendDrawCommand(cmd, localTransform, state.current, symbols,
                              backend, mapping, true, true);
    } else {
      (void)cmd;
    }
  };

  for (size_t i = 0; i < buffer.commands.size(); ++i) {
    if (backend.stop) return;
    ++backend.target.commands;
    const auto &cmd = buffer.commands[i];
    bool isBarrier = std::visit(
        [&](auto &&c) {
          using T = std::decay_t<decltype(c)>;
          return std::is_same_v<T, SaveCommand> ||
                 std::is_same_v<T, RestoreCommand> ||
                 std::is_same_v<T, TransformCommand> ||
                 std::is_same_v<T, BeginSymbolCommand> ||
                 std::is_same_v<T, EndSymbolCommand> ||
                 std::is_same_v<T, PlaceSymbolCommand> ||
                 std::is_same_v<T, SymbolInstanceCommand> ||
                 std::is_same_v<T, TextCommand>;
        },
        cmd);

    if (isBarrier) {
      flushGroup();
      std::visit([&](const auto &barrierCmd) { handleBarrier(barrierCmd); },
                 cmd);
      continue;
    }

    if (group.empty() && i < buffer.sources.size()) {
      currentSource = buffer.sources[i];
    }

    if (i < buffer.sources.size() && buffer.sources[i] != currentSource) {
      flushGroup();
      currentSource = buffer.sources[i];
    }

    group.push_back(i);
  }

  flushGroup();
}
#ifndef NDEBUG
const char *Orientation(size_t index) {
  constexpr const char *names[] = {"bottom", "front", "side"};
  return names[index];
}
#endif
using Clock = std::chrono::steady_clock;
using namespace layouts::composition;
long long Micros(Clock::time_point start) {
  return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}

PaperSymbol Compile(const LegendSymbolPlacement &p,
                    const viewer2d::ResolvedLegendSymbol &symbol,
                    const SymbolDefinitionSnapshot *snapshot,
                    const std::atomic<bool> &stop) {
  const auto start = Clock::now();
  PaperSymbol result;
  const auto &bounds = p.geometry.bounds;
  if (symbol.svg) {
    const auto &svg = *symbol.svg;
    auto append = [&](PaperPath &path, const auto &points) {
      if (points.empty()) return;
      result.points += points.size();
      if (!path.points.empty()) path.breaks.push_back(path.points.size());
      const size_t first = path.points.size();
      for (size_t i = 0; i < points.size(); ++i) {
        if (stop) return;
        PaperPoint point{p.draw.x + (points[i].x + svg.offsetXmm - bounds.x) * p.scale,
                         p.draw.y + (points[i].y + svg.offsetYmm - bounds.y) * p.scale};
        // At maximum page zoom this removes less than a tenth of a pixel.
        if (i && i + 1 < points.size() && path.points.size() - first >= 3 &&
            std::abs(point.x - path.points.back().x) < .006 &&
            std::abs(point.y - path.points.back().y) < .006) continue;
        path.points.push_back(point);
      }
    };
    for (const auto &polygon : svg.fills) {
      if (stop) return {};
      if (polygon.points.empty()) continue;
      auto &path = result.paths.emplace_back();
      path.closed = path.svgFill = true;
      append(path, polygon.points);
      for (const auto &hole : polygon.holes) append(path, hole);
      ++result.fills;
    }
    viewer2d::VisitLegendSvgContours(svg, [&](const auto &points, bool closed) {
      if (stop || points.size() < 2) return;
      auto &path = result.paths.emplace_back();
      path.width = viewer2d::kLegendSvgContourWidthPt;
      path.closed = closed;
      append(path, points);
      ++result.contours;
    });
  } else if (symbol.commands) {
    viewer2d::Viewer2DRenderMapping mapping;
    mapping.minX = bounds.x;
    mapping.minY = bounds.y;
    mapping.scale = p.scale;
    mapping.offsetX = p.commandOriginX + bounds.x * p.scale;
    mapping.offsetY = p.draw.y;
    mapping.drawHeight = p.draw.height;
    LegendSymbolBackend backend(result, viewer2d::PaperStrokeScale(
        p.scale, 1.0, p.geometry.strokeScale), stop);
    RenderLegendCommandBuffer(symbol.commands->localCommands, Transform2D::Identity(),
                              snapshot, backend, mapping);
  }
  for (const auto &path : result.paths)
    result.segments += path.points.size() - (path.closed || path.points.empty() ? 0 : 1);
  result.compileUs = Micros(start);
  return result;
}

struct NativePath {
  wxGraphicsPath path;
  wxColour color;
  double width = 0;
};

// Combine adjacent opaque strokes with identical paper pens. Filled polygons
// retain separate odd-even paths so intersecting fills and holes stay intact.
NativePath MakePath(wxGraphicsContext &gc, const PaperSymbol &symbol, size_t &index,
                    const wxColour &fill) {
  const auto &first = symbol.paths[index];
  NativePath native{gc.CreatePath(), first.svgFill ? fill : ToWxColor(first.color), first.width};
  size_t points = 0;
  do {
    const auto &path = symbol.paths[index];
    if (path.radius > 0) {
      native.path.AddCircle(path.points[0].x, path.points[0].y, path.radius);
    } else {
      size_t next = 0;
      for (size_t i = 0; i < path.points.size(); ++i) {
        if (!i || (next < path.breaks.size() && path.breaks[next] == i)) {
          if (i) {
            if (path.closed) native.path.CloseSubpath();
            ++next;
          }
          native.path.MoveToPoint(path.points[i].x, path.points[i].y);
        } else {
          native.path.AddLineToPoint(path.points[i].x, path.points[i].y);
        }
      }
      if (path.closed) native.path.CloseSubpath();
    }
    points += path.points.size();
    ++index;
  } while (index < symbol.paths.size() && points < 1024 && first.width > 0 &&
           native.color.Alpha() == 255 && symbol.paths[index].width == first.width &&
           ToWxColor(symbol.paths[index].color) == native.color);
  return native;
}
} // namespace

namespace gui {
using namespace layouts::composition;
struct LegendPreview::State {
  using ResourceKey = std::tuple<std::string, std::string, SymbolViewKind>;
  using Svg = std::shared_ptr<const PerastageSvgSymbolData>;
  wxSize logical;
  std::vector<layouts::LegendResolvedItem> items;
  layouts::LayoutLegendDefinition legend;
  Snapshot symbols;
  std::map<ResourceKey, Svg> handles;
  size_t slot = 0;
  bool composed = false;
  bool markers = false;
  typography::FontPair fonts;
  LegendCompositionPlan plan;
  struct Prepared {
    LegendCompositionPlan plan;
    std::vector<PaperSymbol> paper;
    long long boundsUs = 0, composeUs = 0;
  };
  std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
  std::future<Prepared> worker;
  std::vector<PaperSymbol> paper;
  std::vector<std::vector<NativePath>> paths;
  size_t nativePoints = 0;
  wxImage image;
  std::unique_ptr<wxGCDC> owner;
  double zoom = 0;
  size_t index = 0, pathIndex = 0, nativeIndex = 0, textIndex = 0;
  long long drawUs = 0, textUs = 0;
  bool border = false;
  State(wxSize logicalSize, std::vector<layouts::LegendResolvedItem> rows,
        layouts::LayoutLegendDefinition definition, Snapshot snapshot)
      : logical(logicalSize), items(std::move(rows)), legend(std::move(definition)),
        symbols(std::move(snapshot)), fonts(ProjectUtils::GetResourceRoot(), legend.fontFamily) {}
  ~State() { stop->store(true); }

  bool Lookup(const Capture &capture) {
    const auto slice = Clock::now();
    constexpr SymbolViewKind views[] = {SymbolViewKind::Bottom, SymbolViewKind::Front,
                                        SymbolViewKind::Right};
    while (slot < items.size() * 3) {
      const auto &item = items[slot / 3];
      const bool enabled[] = {item.showBottomSymbol, item.showFrontSymbol, item.showSideSymbol};
      const auto v = slot++ % 3;
      if (!enabled[v] || item.symbolKey.empty()) continue;
      const auto view = views[v];
      auto [it, fresh] = handles.try_emplace(ResourceKey{item.symbolKey, item.gdtfPath, view});
      if (!fresh) continue;
      const auto start = Clock::now();
      const bool project = symbols::IsProjectFixtureSymbolSource(item.symbolKey);
      auto &svg = it->second;
      svg = symbol_cache::LoadUsableFixtureSymbol(
          project || item.gdtfPath.empty() ? item.symbolKey : item.gdtfPath,
          view, nullptr, FixtureSymbolResolutionPurpose::LayoutLegend);
      if (!svg && project && !item.gdtfPath.empty())
        svg = symbol_cache::LoadUsableFixtureSymbol(item.gdtfPath, view, nullptr,
            FixtureSymbolResolutionPurpose::LayoutLegend);
      [[maybe_unused]] const auto lookup = Micros(start);
      const bool needsCapture = !svg && capture &&
          !viewer2d::HasLegendGeometry(symbols.get(), item.symbolKey, view);
      if (needsCapture) {
        if (auto snapshot = capture(item, view)) symbols = std::move(snapshot);
      }
#ifndef NDEBUG
      Logger::Instance().Log("Layout legend model=" + item.typeName + " orientation=" +
          Orientation(v) + " svg_lookup_us=" + std::to_string(lookup) +
          " fallback_us=" + std::to_string(Micros(start) - lookup) +
          " source=" + (svg ? "svg" : viewer2d::HasLegendGeometry(symbols.get(),
              item.symbolKey, view) ? "commands" : "missing"));
#endif
      if (needsCapture || Micros(slice) >= 4000) return true;
    }
    return false;
  }

  void Accept(Prepared result) {
#ifndef NDEBUG
    Logger::Instance().Log("Layout legend bounds_us=" + std::to_string(result.boundsUs) +
        " compose_text_us=" + std::to_string(result.composeUs));
#endif
    plan = std::move(result.plan);
    paper = std::move(result.paper);
    paths.resize(plan.symbols.size());
    cachedUntil.resize(paths.size());
    for (const auto &diagnostic : plan.diagnostics) ReportDocumentTypographyDiagnostic(diagnostic);
  }

  void Compose(bool background) {
    // All adapter pointers remain inside the task, backed by immutable owners.
    auto compile = [markers = markers, rows = items, svgOwners = handles, snapshot = symbols,
                    options = legend.options, channels = legend.showChannelColumn,
                    family = legend.fontFamily, width = logical.x, height = logical.y,
                    fontPair = fonts, cancel = stop] {
      Prepared result;
      const auto start = Clock::now();
      auto resources = viewer2d::ResolveLegendComposition(rows, snapshot.get(),
          [&](const std::string &key, const std::string &path, SymbolViewKind view) {
            if (markers) return static_cast<const PerastageSvgSymbolData *>(nullptr);
            return svgOwners.at({key, path, view}).get();
          });
      if (*cancel) return result;
      result.boundsUs = Micros(start);
      auto &input = resources.input;
      if (markers) {
        for (size_t i = 0; i < rows.size(); ++i) {
          const auto &row = rows[i];
          if (row.symbolKey.empty() || !(row.showBottomSymbol || row.showFrontSymbol ||
                                         row.showSideSymbol)) continue;
          auto &marker = input.rows[i].symbols.front();
          marker.kind = SymbolGeometryKind::Svg;
          marker.bounds = {0, 0, 1, 1};
        }
      }
      input.width = width;
      input.height = height;
      input.showChannelColumn = channels;
      input.options = options;
      result.plan = ComposeLegend(input, {fontPair.regular, fontPair.bold,
                                          fontPair.catalog.get(), family});
      result.composeUs = Micros(start) - result.boundsUs;
      if (markers) return result;
      result.paper.reserve(result.plan.symbols.size());
      for (const auto &placement : result.plan.symbols) {
        if (*cancel) break;
        result.paper.push_back(Compile(placement,
            resources.symbols[placement.geometry.reference], snapshot.get(), *cancel));
      }
      return result;
    };
    if (background)
      worker = std::async(std::launch::async, std::move(compile));
    else Accept(compile());
    composed = true;
  }

  bool Begin(wxSize size, double renderZoom) {
    owner.reset();
    image = MakeLayoutElementSurface(size, legend.appearance.solidBackground.value_or(true),
        legend.appearance.backgroundColor.value_or(layouts::kLayoutWhite));
    if (!image.IsOk()) return false;
    auto *gc = wxGraphicsContext::Create(image);
    if (!gc) { image = {}; return false; }
    owner = std::make_unique<wxGCDC>(gc);
    index = pathIndex = nativeIndex = textIndex = 0;
    drawUs = textUs = 0;
    border = false;
    zoom = renderZoom;
    gc->PushState();
    gc->Scale(zoom, zoom);
    gc->SetPen(gc->CreatePen(wxGraphicsPenInfo(wxColour(200,200,200))
        .Width(1).Cap(wxCAP_BUTT).Join(wxJOIN_MITER)));
    gc->StrokeLine(plan.separatorStart.x, plan.separatorStart.y,
                   plan.separatorEnd.x, plan.separatorEnd.y);
    gc->PopState();
    return true;
  }

  void DrawSymbol(Clock::time_point slice) {
    const auto start = Clock::now();
    auto *gc = owner->GetGraphicsContext();
    const auto &placement = plan.symbols[index];
    const auto &item = items[placement.row];
    if (markers) {
      const auto &box = placement.draw;
      gc->PushState();
      gc->Scale(zoom, zoom);
      gc->SetBrush(wxBrush(ResolveLegendSvgFillColor(item.symbolFillHex)));
      gc->SetPen(*wxBLACK_PEN);
      gc->DrawEllipse(box.x, box.y, box.width, box.height);
      gc->PopState();
      ++index;
      return;
    }
    const auto &compiled = paper[index];
    auto &cached = paths[index];
    const auto fill = ResolveLegendSvgFillColor(item.symbolFillHex);
    gc->PushState();
    gc->Scale(zoom, zoom);
    gc->Clip(placement.slot.x, placement.slot.y, placement.slot.width, placement.slot.height);
    auto draw = [&](const NativePath &native) {
      if (native.width > 0) {
        gc->SetPen(gc->CreatePen(wxGraphicsPenInfo(native.color).Width(native.width)
                       .Cap(wxCAP_ROUND).Join(wxJOIN_ROUND)));
        gc->StrokePath(native.path);
      } else {
        gc->SetBrush(wxBrush(native.color));
        gc->FillPath(native.path, wxODDEVEN_RULE);
      }
    };
    while (nativeIndex < cached.size() || pathIndex < compiled.paths.size()) {
      if (nativeIndex < cached.size()) {
        draw(cached[nativeIndex++]);
      } else {
        auto native = MakePath(*gc, compiled, pathIndex, fill);
        draw(native);
        if (nativePoints + compiled.points <= 250000) {
          cached.push_back(std::move(native));
          ++nativeIndex;
          cachedUntil[index] = pathIndex;
        }
      }
      if (Micros(slice) >= 4000) break;
    }
    gc->PopState();
    drawUs += Micros(start);
    if (nativeIndex < cached.size() || pathIndex < compiled.paths.size()) return;
#ifndef NDEBUG
    if (drawUs + compiled.compileUs >= 1000) {
      Logger::Instance().Log("Layout legend model=" + item.typeName +
          " orientation=" + Orientation(static_cast<size_t>(placement.view)) +
          " source=" + (placement.geometry.kind == SymbolGeometryKind::Svg ? "svg" : "commands") +
          " fills=" + std::to_string(compiled.fills) +
          " contours=" + std::to_string(compiled.contours) +
          " points=" + std::to_string(compiled.points) +
          " commands=" + std::to_string(compiled.commands) +
          " segments=" + std::to_string(compiled.segments) +
          " compile_us=" + std::to_string(compiled.compileUs) +
          " draw_us=" + std::to_string(drawUs));
    }
#endif
    if (!cached.empty() && counted.insert(index).second) {
      nativePoints += compiled.points;
      // The reusable native paths now own all coordinates for this symbol.
      std::vector<PaperPath>().swap(paper[index].paths);
    }
    ++index;
    pathIndex = index < cachedUntil.size() ? cachedUntil[index] : 0;
    nativeIndex = 0;
    drawUs = 0;
  }
  std::vector<size_t> cachedUntil;
  std::set<size_t> counted;

  bool Step(wxSize size, double renderZoom, const Capture &capture) {
    if (!composed) {
      if (!markers && Lookup(capture)) return false;
      Compose(bool(capture));
      return false;
    }
    if (worker.valid()) {
      if (worker.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
      try {
        Accept(worker.get());
      } catch (const std::exception &error) {
        Logger::Instance().Log(std::string("Legend composition failed: ") + error.what());
        composed = false;
        return true;
      }
    }
    if (!owner || image.GetSize() != size || zoom != renderZoom) {
      if (!Begin(size, renderZoom)) return true;
      pathIndex = cachedUntil.empty() ? 0 : cachedUntil.front();
      return false;
    }
    const auto start = Clock::now();
    while (index < plan.symbols.size()) {
      DrawSymbol(start);
      if (Micros(start) >= 4000) return false;
    }
    const auto textStart = Clock::now();
    if (!border) {
      auto *gc = owner->GetGraphicsContext();
      gc->PushState();
      gc->Clip(0, 0, plan.clip.width * zoom, plan.clip.height * zoom);
      gc->SetBrush(wxBrush(wxColour(20,20,20)));
      gc->SetPen(*wxTRANSPARENT_PEN);
      while (textIndex < plan.text.size()) {
        const auto &line = plan.text[textIndex++];
        gc->PushState();
        gc->Clip(line.clip.x*zoom,line.clip.y*zoom,line.clip.width*zoom,line.clip.height*zoom);
        gui::DrawComposedDocumentText(*gc, line.glyphRun, *fonts.catalog,
            line.baseline.x, line.baseline.y, zoom);
        gc->PopState();
        if (Micros(start) >= 4000) break;
      }
      gc->PopState();
      textUs += Micros(textStart);
      if (textIndex < plan.text.size()) return false;
      if (!legend.appearance.HasCustomOutline()) {
        gc->PushState(); gc->Scale(zoom,zoom);
        gc->SetBrush(*wxTRANSPARENT_BRUSH);
        gc->SetPen(gc->CreatePen(wxGraphicsPenInfo(*wxBLACK).Width(plan.borderWidth)));
        gc->DrawRectangle(0,0,plan.clip.width,plan.clip.height);
        gc->PopState();
      }
      border = true;
      return false;
    }
    owner.reset();
    // An unusually large stream may exceed the native cache budget. Retain
    // resolved resources, but never keep a second unbounded copy of its mesh.
    if (std::any_of(paper.begin(), paper.end(),
                    [](const auto &symbol) { return !symbol.paths.empty(); })) {
      paper.clear();
      paths.clear();
      counted.clear();
      cachedUntil.clear();
      nativePoints = 0;
      composed = false;
    }
#ifndef NDEBUG
    Logger::Instance().Log("Layout legend flush_us=" + std::to_string(Micros(start)) +
        " text_draw_us=" + std::to_string(textUs));
#endif
    return true;
  }
};

LegendPreview::LegendPreview(wxSize logical, std::vector<layouts::LegendResolvedItem> items,
    layouts::LayoutLegendDefinition legend, Snapshot symbols, Detail detail)
    : state_(std::make_unique<State>(logical, std::move(items), std::move(legend),
                                     std::move(symbols))) {
  state_->markers = detail == Detail::Markers;
}
LegendPreview::~LegendPreview() = default;
bool LegendPreview::Step(wxSize size, double zoom, const Capture &capture) {
  return state_->Step(size, zoom, capture);
}
wxImage LegendPreview::TakeImage() { return std::exchange(state_->image, wxImage{}); }
const LegendCompositionPlan &LegendPreview::Plan() const { return state_->plan; }
LegendPreview::Snapshot LegendPreview::Symbols() const { return state_->symbols; }

wxImage RenderLegendImage(const wxSize &size, const wxSize &logicalSize,
    double renderZoom, const std::vector<layouts::LegendResolvedItem> &items,
    const layouts::LayoutLegendDefinition &legend,
    const SymbolDefinitionSnapshot *symbols, LegendCompositionPlan *composedPlan) {
  if (size.x <= 0 || size.y <= 0 || renderZoom <= 0) return {};
  LegendPreview preview(logicalSize, items, legend,
      LegendPreview::Snapshot(symbols, [](const SymbolDefinitionSnapshot *) {}));
  while (!preview.Step(size, renderZoom, {})) {}
  if (composedPlan) *composedPlan = preview.Plan();
  return preview.TakeImage();
}
} // namespace gui
