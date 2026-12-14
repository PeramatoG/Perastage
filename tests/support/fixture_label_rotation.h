// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "../../gui/fixture_label_preview_geometry.h"
#include "fixture_label_style_serialization.h"
#include <cassert>

inline void CheckLabelRotation(ConfigManager &cfg, const typography::FontPair &fonts) {
  using namespace viewer2d;
  const int field = fixture_labels::Index(fixture_labels::Field::Function);
  LabelValues values{};
  values[field] = "Light\nMálaga";
  ResolvedFields styles{};
  auto &style = styles[field];
  style.x = 2.5;
  style.y = -4;
  style.outlineWidth = .015;
  const LabelBounds symbol{-.1,-.2,.3,.4};
  assert(NormalizeDegrees(720) == 0 && NormalizeDegrees(270) == -90);
  assert(NormalizeDegrees(-372.25) == -12.25 && NormalizeDegrees(180) == -180);
  for (int align = 0; align < 3; ++align) {
    style.alignment = align;
    style.anchor = align+1;
    style.rotationDegrees = 0;
    const auto original = ComposeLabelValues(styles, values, symbol, fonts);
    for (double angle : {0.,45.,90.,180.,270.,-12.25}) {
      style.rotationDegrees = angle;
      const auto layout = ComposeLabelValues(styles, values, symbol, fonts);
      const auto &f = *layout.fields.at(field);
      const auto &base = *original.fields.at(field);
      assert(f.anchorX == base.anchorX && f.anchorY == base.anchorY);
      assert(f.count > 1 && f.count == original.text.size());
      const double radians = angle * std::numbers::pi / 180;
      for (size_t i=0; i<f.count; ++i) {
        const double x = original.text[i].x-f.anchorX, y = original.text[i].y-f.anchorY;
        const auto &g = layout.text[i];
        assert(std::abs(g.x-f.anchorX-x*std::cos(radians)+y*std::sin(radians))<1e-6);
        assert(std::abs(g.y-f.anchorY-x*std::sin(radians)-y*std::cos(radians))<1e-6);
        assert(g.style.rotation.Active() == (angle != 0));
        assert(g.style.outlineWidth == style.outlineWidth);
        if (angle != 0) assert(std::abs(f.ProjectedX(g.x,-1)+g.x-2*f.anchorX)<1e-6);
      }
      const auto &b = f.bounds;
      assert(f.Contains((b.minX+b.maxX)/2, (b.minY+b.maxY)/2));
      if (angle == 45) assert(!f.Contains(b.minX,b.minY));
      if (angle == 90)
        assert(std::abs(b.maxX-b.minX-(base.bounds.maxY-base.bounds.minY))<1e-6);
      auto camera = label_preview::Fit(symbol, layout, 400, 300, 15);
      for (auto box : {symbol,b,f.inkBounds}) {
        const auto a = camera.ToScreen(box.minX,box.maxY);
        const auto z = camera.ToScreen(box.maxX,box.minY);
        assert(a.x >= 14 && a.y >= 14 && z.x <= 386 && z.y <= 286);
      }
      const auto p = camera.ToScreen(1,2);
      camera.ZoomAt(p, 3);
      camera.Pan(-10,20);
      assert(std::abs(camera.ToScreen(1,2).x-p.x+10)<1e-6);
      assert(std::abs(camera.ToScreen(1,2).y-p.y-20)<1e-6);
      for (double scale : {100.,200.}) {
        label_preview::Drag drag;
        drag.Begin(p,style,scale);
        const auto moved = drag.Move({p.x+.2*scale,p.y-.3*scale});
        assert(moved && std::abs(moved->x-style.x-.2)<1e-6 &&
               std::abs(moved->y-style.y-.3)<1e-6 && moved->rotationDegrees==angle);
      }
    }
  }
  Fixture f;
  f.uuid = "rotated";
  f.function = "Key";
  FixtureLabelOverrideMap all;
  auto &views = all[f.uuid].fieldStyles;
  views[2][field] = style;
  views[3][field] = style;
  views[3][field]->rotationDegrees = 450;
  nlohmann::json j;
  WriteFieldStyles(j, views);
  LabelFieldStyles loaded;
  ReadFieldStyles(j, loaded);
  assert(loaded[3][field]->rotationDegrees == 90 && loaded[2][field]->rotationDegrees == -12.25);
  j["presentation"]["fields"][3]["function"]["rotationDegrees"] = "invalid";
  ReadFieldStyles(j, loaded);
  assert(loaded[3][field]->rotationDegrees == 0 && loaded[3][field]->x == style.x);
  FixtureLabelCompositionCache cache;
  const auto resolve = [&]() -> const auto & { return cache.Resolve(cfg, all, f, 3, symbol, fonts); };
  assert(resolve().fields.at(field)->rotation.s == 1);
  views[3][field]->rotationDegrees = 180;
  assert(resolve().fields.at(field)->rotation.c == -1);
  const auto *warm = resolve().text.data();
  assert(warm == resolve().text.data());
}
