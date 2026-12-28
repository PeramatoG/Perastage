// This file is part of Perastage. License: GPL-3.0-or-later.
#include "render/layout_vector_capture.h"
#include "viewer2dpdfexporter.h"
#include <cassert>
#include <chrono>
#include <fstream>

namespace {
struct Part {
  const Mesh *mesh;
  Matrix localTransform;
  std::string instanceKey;
};

void CheckCrop(const std::vector<Part> &parts) {
  using namespace viewer3d::layout;
  Capture crop{-1, -1, 1, 1, {}};
  MeshBounds bounds;
  auto outside = [&](const std::vector<Part> &items, float x) {
    Transform2D t;
    t.tx = x;
    return bounds.Outside(crop, items, t, RENDER_SCALE,
        [](const Matrix &local, const auto &p) {
          return std::array{p[0] + local.o[0] * RENDER_SCALE, p[1]};
        });
  };
  assert(outside(parts, 2));
  assert(!outside(parts, 1.1f));
  assert(!outside(parts, 1.25f));
  auto multi = parts;
  multi.push_back(parts.front());
  multi.back().localTransform.o[0] = -2000;
  assert(!outside(multi, 2));
  Mesh fine;
  fine.vertices = {0, 0, 0, 0.001f, 0, 0};
  assert(!outside({{&fine, {}, ""}}, 1));
  assert(!outside({{nullptr, {}, ""}}, 3));
  fine.vertices[0] = std::numeric_limits<float>::quiet_NaN();
  MeshBounds nextFrame;
  assert(!nextFrame.Outside(crop, std::vector<Part>{{&fine, {}, ""}}, {}, RENDER_SCALE,
                           [](const Matrix &, auto p) { return p; }));
}

size_t Count(const std::string &text, const std::string &token) {
  size_t count = 0;
  for (size_t pos = 0; (pos = text.find(token, pos)) != text.npos; pos += token.size())
    ++count;
  return count;
}
} // namespace

void TestLayoutVectorCapture() {
  using namespace viewer3d::layout;
  Mesh mesh, other;
  mesh.vertices = {-250,0,0, 250,0,0, 0,250,0};
  std::vector<Part> parts{{&mesh, {}, "object-a/0"}};
  CheckCrop(parts);
  auto key = [&](Viewer2DView view = Viewer2DView::Top, float red = 1) {
    return DefinitionKey(parts, view, 2, red, 1, 1, true);
  };
  const auto original = key();
  parts.front().instanceKey = "object-b/0";
  assert(key() == original);
  assert(key(Viewer2DView::Front) != original && key(Viewer2DView::Top, .5f) != original);
  parts.front().localTransform.o[0] = 0.0000001f;
  assert(key() != original);
  parts.front().localTransform = {};
  parts.front().mesh = &other;
  assert(key() != original);
  parts.push_back({&mesh, {}, "object-b/1"});
  auto ordered = key();
  std::swap(parts[0], parts[1]);
  assert(ordered != key());
  Matrix tilted;
  tilted.w[0] = 0.5f;
  assert(!CanUseAffineSymbolInstance(tilted, Viewer2DView::Top));
  assert(CanUseAffineSymbolInstance(tilted, Viewer2DView::Front));

  SymbolCache cache;
  std::vector<LayoutViewExportData> views(1);
  auto &v = views.front();
  v.frame = {20,30,520,478};
  v.viewState.viewportWidth = 620;
  v.viewState.viewportHeight = 570;
  v.viewState.zoom = 1;
  // Two repeated models with the same multiplicities as the dense scene.
  auto record = [&](const SymbolKey &, uint32_t) {
    SymbolDefinition s;
    s.bounds = {{-.35f, -.35f}, {.35f, .35f}};
    for (int j = 0; j < 384; ++j) {
      LineCommand line;
      line.x0 = (j % 24 - 12) * .024f;
      line.y0 = (j / 24 - 8) * .04f;
      line.x1 = line.x0 + .018f;
      line.y1 = line.y0 + (parts.front().mesh == &mesh ? .028f : -.028f);
      s.localCommands.commands.emplace_back(line);
      s.localCommands.metadata.push_back({true, false});
      s.localCommands.sources.push_back("object");
    }
    return s;
  };
  parts.resize(1);
  for (int i = 0; i < 504; ++i) {
    parts.front().mesh = i < 363 ? &mesh : &other;
    parts.front().instanceKey = std::to_string(i);
    const auto &def = cache.GetOrCreate({key()}, record);
    Transform2D t;
    t.tx = (i % 24 - 11.5f) * .9f;
    t.ty = (i / 24 - 10) * .9f;
    v.buffer.commands.emplace_back(SymbolInstanceCommand{def.symbolId, t});
    v.buffer.sources.push_back("object");
    v.buffer.metadata.push_back({true, false});
  }
  assert(cache.HitCount() == 502 && cache.MissCount() == 2);
  cache.GetOrCreate({"unused"}, record);
  v.symbolSnapshot = cache.TakeUsed(v.buffer);
  assert(v.symbolSnapshot->size() == 2);
  assert(!cache.GetById(1));
  cache.GetOrCreate({key()}, record);
  assert(cache.MissCount() == 4);
  Viewer2DPrintOptions opts;
  opts.compressStreams = false;
  opts.layoutSymbolsWritten = std::make_shared<std::atomic_size_t>(0);
  const auto path = std::filesystem::temp_directory_path() /
      ("vector-layout-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".pdf");
  assert(ExportLayoutToPdf(views, {}, {}, {}, {}, opts, path).success);
  assert(opts.layoutSymbolsWritten->load() == 2);
  std::ifstream input(path, std::ios::binary);
  const std::string pdf{std::istreambuf_iterator<char>(input), {}};
  input.close();
  std::filesystem::remove(path);
  assert(Count(pdf, "/Subtype /Form") == 2);
  assert(Count(pdf, " Do\n") == 504);
  assert(Count(pdf, "/Subtype /Image") == 0);
}
