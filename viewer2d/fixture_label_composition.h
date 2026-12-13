#pragma once
#include "fixture_label_overrides.h"
#include "canvas2d.h"
#include "typography/font_resources.h"

namespace viewer2d {
// Included in persisted Layout capture hashes when typography semantics change.
inline constexpr int kFixtureLabelCompositionRevision = 5;
struct LabelBounds {
  double minX = 0, minY = 0, maxX = 0, maxY = 0;
  bool operator==(const LabelBounds &) const = default;
};
struct FixtureLabelComposition {
  struct Field {
    size_t first = 0, count = 0;
    LabelBounds bounds;
    LabelBounds inkBounds;
  };
  std::vector<std::optional<Field>> fields{fixture_labels::legacy.size()};
  std::vector<TextCommand> text;
  std::vector<std::string> diagnostics;
};
bool HasFieldPresentation(const FixtureLabelOverrideMap &all,
                         const std::string &uuid, int view, int field);
ResolvedFields ResolveEditableFieldStyles(const ConfigManager &cfg,
    const FixtureLabelOverrideMap &all, const std::string &uuid, int view,
    const typography::FontPair &fonts, const Fixture *fixture = nullptr);
// Compose the fields after the caller has applied the viewport's style inheritance.
FixtureLabelComposition ComposeResolvedFixtureLabels(
    const std::array<LabelFieldStyle, 3> &styles, const Fixture &fixture,
    const LabelBounds &bounds, const typography::FontPair &fonts);
using LabelValues = std::array<std::string, fixture_labels::count>;
LabelValues ResolveLabelValues(const ConfigManager &cfg, const Fixture &fixture,
    const ResolvedFields &styles);
FixtureLabelComposition ComposeLabelValues(const ResolvedFields &styles,
    const LabelValues &values, const LabelBounds &bounds, const typography::FontPair &fonts);
FixtureLabelComposition ComposeFixtureLabels(const ConfigManager &cfg,
    const FixtureLabelOverrideMap &all, const Fixture &fixture, int view,
    const LabelBounds &bounds, const typography::FontPair &fonts);

// Owned by the existing per-renderer label cache, never by project state.
class FixtureLabelCompositionCache {
public:
  const FixtureLabelComposition &Resolve(const ConfigManager &cfg,
      const FixtureLabelOverrideMap &all, const Fixture &fixture, int view,
      const LabelBounds &bounds, const typography::FontPair &fonts);
  void Clear() { entries_.clear(); }
  void PruneRemovedFixtures(const MvrScene &scene);
private:
  struct Key {
    LabelValues values;
    int view;
    LabelBounds bounds;
    LabelOrientation authoredStyles;
    std::array<LabelFieldStyle, 3> stackStyles;
  };
  struct Entry { Key key; FixtureLabelComposition composition; };
  std::shared_ptr<const typography::FontCatalog> catalog_;
  std::unordered_map<std::string, Entry> entries_;
};
} // namespace viewer2d
