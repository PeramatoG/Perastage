#include "fixture_label_composition.h"
#include "fixture_label_name.h"
#include "performance_metrics.h"
#include <algorithm>
#include <utility>
#include "fixture_label_values.h"
#include "gdtf_resolution_resources.h"
#include "filesystem_path_utils.h"

namespace viewer2d {
bool HasFieldPresentation(const FixtureLabelOverrideMap &all,
    const std::string &uuid, int view, int field) {
  view = std::clamp(view, 0, 3);
  for (const auto &key : {uuid, std::string(kLabelDefaultsKey)}) {
    auto it = all.find(key);
    if (it != all.end() && it->second.fieldStyles[view][field]) return true;
  }
  return view == 3 && HasFieldPresentation(all, uuid, 2, field);
}
namespace {
struct StyleInputs {
  LabelOrientation authored;
  std::array<LabelFieldStyle, 3> stack;
};

bool IsFullyAuthored(const StyleInputs &inputs) {
  return std::ranges::all_of(fixture_labels::legacy, [&](auto field) {
    return inputs.authored[fixture_labels::Index(field)].has_value();
  });
}

StyleInputs ResolveStyleInputs(const ConfigManager &cfg,
    const FixtureLabelOverrideMap &all, const std::string &uuid, int view) {
  StyleInputs inputs;
  view = std::clamp(view, 0, 3);
  if (view == 3) inputs.authored = ResolveStyleInputs(cfg, all, uuid, 2).authored;
  for (const auto &key : {std::string(kLabelDefaultsKey), uuid})
    if (auto it = all.find(key); it != all.end())
      for (const auto &[field, style] : it->second.fieldStyles[view].authored)
        if (field >= 3 && style) inputs.authored[field] = style;
  for (int field = 0; field < 3; ++field)
    if (HasFieldPresentation(all, uuid, view, field))
      inputs.authored[field] = ResolveFieldStyle(cfg, all, uuid, view, field);
  if (IsFullyAuthored(inputs))
    return inputs;

  FixtureLabelOverrideMap legacy;
  for (const auto &key : {uuid, std::string(kLabelDefaultsKey)}) {
    if (const auto it = all.find(key); it != all.end()) {
      auto entry = it->second;
      entry.fieldStyles = {};
      legacy.emplace(key, std::move(entry));
    }
  }
  for (int field = 0; field < 3; ++field)
    inputs.stack[field] = ResolveFieldStyle(cfg, legacy, uuid, view, field);
  return inputs;
}

ResolvedFields PositionFieldStyles(
    const StyleInputs &inputs, const std::string &uuid,
    const typography::FontPair &fonts, const Fixture *source) {
  // Legacy fields share a centered stack. Explicit baselines are authored.
  ResolvedFields result;
  std::copy(inputs.stack.begin(), inputs.stack.end(), result.begin());
  for (int i = 3; i < fixture_labels::count; ++i) {
    result[i].visible = false;
    if (inputs.authored[i]) result[i] = *inputs.authored[i];
  }
  if (IsFullyAuthored(inputs)) {
    for (int i = 0; i < 3; ++i) result[i] = *inputs.authored[i];
    return result;
  }
  double groupHeight = 0;
  std::array<size_t, 3> lineCounts{1,1,1};
  std::array<typography::FontLineMetrics, 3> metrics;
  if (source) {
    const auto name = WrapFixtureLabelName(source->instanceName.empty() ? uuid : source->instanceName);
    lineCounts[0] += std::count(name.begin(), name.end(), '\n');
  }
  for (int f = 0; f < 3; ++f) {
    const auto &s = result[f];
    const auto resolved = fonts.catalog->Resolve(s.fontFamily, s.bold, s.italic);
    if (resolved.face) metrics[f] = typography::MeasureFontLine(resolved.face->metrics, s.size);
    if (s.visible)
      groupHeight += metrics[f].ascent + metrics[f].descent + (lineCounts[f] - 1) * metrics[f].lineHeight;
  }
  double top = groupHeight / 2;
  for (int f = 0; f < 3; ++f) {
    auto &s = result[f];
    const auto [ascent, descent, lineHeight] = metrics[f];
    s.y += f * s.size + top - ascent;
    if (s.visible) top -= ascent + descent + (lineCounts[f] - 1) * lineHeight;
    if (inputs.authored[f])
      s = *inputs.authored[f];
  }
  return result;
}

} // namespace

ResolvedFields ResolveEditableFieldStyles(const ConfigManager &cfg,
    const FixtureLabelOverrideMap &all, const std::string &uuid, int view,
    const typography::FontPair &fonts, const Fixture *source) {
  if (!source) {
    const auto it = cfg.GetScene().fixtures.find(uuid);
    if (it != cfg.GetScene().fixtures.end())
      source = &it->second;
  }
  auto inputs = ResolveStyleInputs(cfg, all, uuid, view);
  auto result = PositionFieldStyles(inputs, uuid, fonts, source);
  const auto face = fonts.catalog->Resolve("", false).face;
  for (int i = 3; i < fixture_labels::count; ++i) {
    if (inputs.authored[i]) continue;
    auto &style = result[i];
    style = ResolveFieldStyle(cfg, all, uuid, view, i);
    if (face) {
      const auto metrics = typography::MeasureFontLine(face->metrics, style.size);
      style.y = -metrics.ascent - (i - 3) * metrics.lineHeight;
    }
  }
  return result;
}

namespace {
// Label callers run during interactive drawing or synchronous command capture.
// Keep only owned data. Check each file once per scene revision, including misses.
fixture_labels::Metadata ProfileMetadata(const ConfigManager &cfg, const Fixture &fixture) {
  if (fixture.gdtfSpec.empty()) return {};
  struct Entry {
    std::optional<size_t> revision;
    std::filesystem::path path;
    std::filesystem::file_time_type modified{};
    uintmax_t bytes = 0;
    gdtf_resolution::Profile profile;
  };
  static thread_local std::unordered_map<std::string, Entry> profiles;
  static thread_local size_t epoch = 0;
  static thread_local std::string sceneRoot;
  if (epoch != cfg.GetSceneEpoch() || sceneRoot != cfg.GetScene().basePath) {
    sceneRoot = cfg.GetScene().basePath;
    profiles.clear();
    epoch = cfg.GetSceneEpoch();
  }
  auto &entry = profiles[fixture.gdtfSpec];
  if (entry.revision != cfg.GetRenderRevision()) {
    entry.revision = cfg.GetRenderRevision();
    try {
      const auto path = PathUtils::ResolveSceneResourcePath(fixture.gdtfSpec,
          PathUtils::PathFromUtf8(cfg.GetScene().basePath));
      std::error_code ec;
      const auto modified = std::filesystem::last_write_time(path, ec);
      const auto bytes = ec ? 0 : std::filesystem::file_size(path, ec);
      if (ec) entry.profile = {};
      else if (path != entry.path || modified != entry.modified || bytes != entry.bytes)
        entry.profile = gdtf_resolution::ReadProfile(path);
      entry.path = ec ? std::filesystem::path{} : path;
      entry.modified = modified;
      entry.bytes = bytes;
    } catch (const std::filesystem::filesystem_error &) {
      entry.profile = {};
      entry.path.clear();
    }
  }
  fixture_labels::Metadata result{entry.profile.manufacturer};
  if (entry.profile.usable)
    for (const auto &mode : entry.profile.modes)
      if (mode.name == fixture.gdtfMode) result.footprint = mode.footprint;
  return result;
}

template<class Visible>
LabelValues EnabledValues(const ConfigManager &cfg, const Fixture &fixture, Visible visible) {
  using namespace fixture_labels;
  LabelValues values;
  Metadata metadata;
  if (visible(Index(Field::Manufacturer)) || visible(Index(Field::Footprint)))
    metadata = ProfileMetadata(cfg, fixture);
  const auto units = visible(Index(Field::Weight)) ?
      Units::ParseWeightUnitSystem(cfg.GetValue("ui_weight_unit_system")) : Units::WeightUnitSystem::Metric;
  for (const auto &definition : registry) {
    const auto i = Index(definition.field);
    if (visible(i))
      values[i] = Value(definition.field, fixture, cfg.GetScene(), units, metadata);
  }
  return values;
}
} // namespace

LabelValues ResolveLabelValues(const ConfigManager &cfg, const Fixture &fixture,
                               const ResolvedFields &styles) {
  return EnabledValues(cfg, fixture, [&](int i) { return styles[i].visible; });
}

static LabelValues WrapName(LabelValues values) {
  if (!values[0].empty()) values[0] = WrapFixtureLabelName(values[0]);
  return values;
}

FixtureLabelComposition ComposeFixtureLabels(const ConfigManager &cfg,
    const FixtureLabelOverrideMap &all, const Fixture &fixture, int view,
    const LabelBounds &bounds, const typography::FontPair &fonts) {
  const auto styles = ResolveEditableFieldStyles(cfg, all, fixture.uuid, view, fonts, &fixture);
  return ComposeLabelValues(styles, WrapName(ResolveLabelValues(cfg, fixture, styles)), bounds, fonts);
}

void FixtureLabelCompositionCache::PruneRemovedFixtures(const MvrScene &scene) {
  const auto removed = std::erase_if(entries_, [&](const auto &entry) {
    return !scene.fixtures.contains(entry.first);
  });
  if (performance::viewer2DFrameActive)
    performance::Count(performance::Work::View2DLabelRemoved, removed);
}

const FixtureLabelComposition &FixtureLabelCompositionCache::Resolve(
    const ConfigManager &cfg, const FixtureLabelOverrideMap &all,
    const Fixture &fixture, int view, const LabelBounds &bounds,
    const typography::FontPair &fonts) {
  const bool profile = performance::viewer2DFrameActive;
  if (catalog_ != fonts.catalog) {
    if (profile)
      performance::Count(performance::Work::View2DLabelFont, entries_.size());
    Clear();
    catalog_ = fonts.catalog;
  }
  auto styles = ResolveStyleInputs(cfg, all, fixture.uuid, view);
  const auto &authored = std::as_const(styles.authored);
  auto values = WrapName(EnabledValues(cfg, fixture, [&](int i) {
    if (const auto &style = authored[i]) return style->visible;
    return i < int(styles.stack.size()) && styles.stack[i].visible;
  }));
  const auto it = entries_.find(fixture.uuid);
  if (it != entries_.end()) {
    const auto &key = it->second.key;
    const bool sameText = key.values == values;
    const bool sameOrientation = key.view == view;
    const bool sameAnchor = key.bounds == bounds;
    const bool sameStyle = key.authoredStyles == styles.authored &&
                           key.stackStyles == styles.stack;
    if (sameText && sameOrientation && sameAnchor && sameStyle)
      return it->second.composition;
    if (profile) {
      performance::Count(performance::Work::View2DLabelContent, !sameText);
      performance::Count(performance::Work::View2DLabelOrientation, !sameOrientation);
      performance::Count(performance::Work::View2DLabelAnchor, !sameAnchor);
      performance::Count(performance::Work::View2DLabelStyle, !sameStyle);
    }
  } else if (profile) {
    performance::Count(performance::Work::View2DLabelNew);
  }
  performance::Scope metric(performance::Work::View2DLabelCompose, profile);
  if (profile)
    performance::Count(performance::Work::View2DCompositions);
  auto composition = ComposeLabelValues(
      PositionFieldStyles(styles, fixture.uuid, fonts, &fixture),
      values, bounds, fonts);
  Key key{std::move(values), view, bounds,
          std::move(styles.authored), std::move(styles.stack)};
  return entries_.insert_or_assign(fixture.uuid,
      Entry{std::move(key), std::move(composition)}).first->second.composition;
}
} // namespace viewer2d
