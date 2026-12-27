#include "command/scene_build.h"
#include "command/command_mutation_transaction.h"
#include "fixture_identifier_values.h"
#include "layer_identity.h"
#include "native_pipe.h"
#include "organization/allocate_scene_uuid.h"
#include "scene_creation.h"
#include "stock_run.h"
#include <charconv>

#include <algorithm>
#include <limits>
#include <map>
#include <set>

namespace perastage::command::build {
void CheckScope(const MvrScene &s, const scene_access::Flags &flags, OrganizationReference r) {
  Require(scene_access::ScopeExists(s, r), "missing_scope");
  Require(!flags.hidden.contains(r) && !flags.locked.contains(r), "protected_scope");
}

namespace {
void ValidateDestination(const MvrScene &s, const Input &in, const scene_access::Flags &flags) {
  Require(!in.names.empty() && in.names.size() <= 64 && in.poses.size() == in.names.size(),
          "invalid_placements");
  CheckScope(s, flags, {OrganizationKind::Layer, in.layer});
  if (!in.classId.empty())
    CheckScope(s, flags, {OrganizationKind::Class, in.classId});
  if (!in.position.empty())
    CheckScope(s, flags, {OrganizationKind::Position, in.position});
}

template <typename T>
void Insert(Plan &p, const Input &in, T object, ObjectKind kind, auto &items) {
  auto &s = p.scene;
  object.uuid = organization::AllocateSceneUuid(s);
  Require(!object.uuid.empty(), "uuid_exhausted");
  object.classing = in.classId;
  object.layerUuid = in.layer;
  object.layer = layerdomain::PresentationName(s, in.layer);
  scene_parent_transform::SynchronizeRootLocal(s, object);
  if constexpr (requires { object.position; }) {
    object.position = in.position;
    if (!in.position.empty())
      object.positionName = s.positions.at(in.position);
  }
  s.layers.at(in.layer).childUUIDs.push_back(object.uuid);
  p.affected.push_back({kind, object.uuid});
  items.emplace(p.affected.back().uuid, std::move(object));
  p.changed = true;
}

void Fixtures(Plan &p, const Input &in) {
  Require(in.assets.size() == 1, "missing_asset");
  const auto &asset = in.assets.front();
  auto mode = std::ranges::find(asset.modes, in.mode, &Asset::Mode::name);
  Require(mode != asset.modes.end() && mode->footprint > 0 && !mode->unsupportedBreaks,
          "unsupported_mode");
  Require(!in.ids || in.ids->size() == in.names.size(), "invalid_ids");
  std::set<int64_t> used;
  for (const auto &[id, f] : p.scene.fixtures) {
    used.insert(f.fixtureId);
    auto canonical = fixture_identity::Resolve(f);
    used.insert(canonical.numeric);
    int64_t value = 0;
    auto end = canonical.text.data() + canonical.text.size();
    auto parsed = std::from_chars(canonical.text.data(), end, value);
    if (parsed.ec == std::errc{} && parsed.ptr == end)
      used.insert(value);
  }
  int64_t next = 1;
  for (size_t i = 0; i < in.names.size(); ++i) {
    while (used.contains(next))
      ++next;
    const auto id = in.ids ? in.ids->at(i) : next;
    Require(id >= 1 && id <= std::numeric_limits<int>::max() && used.insert(id).second,
            "invalid_fixture_id");
    auto f = asset.fixture;
    f.fixtureId = f.fixtureIdNumeric = static_cast<int>(id);
    f.fixtureIdText = std::to_string(id);
    f.gdtfMode = in.mode;
    f.instanceName = in.names[i];
    f.transform = in.poses[i];
    Insert(p, in, std::move(f), ObjectKind::Fixture, p.scene.fixtures);
  }
}

void Pipes(Plan &p, const Input &in) {
  const PipeParameters dimensions{in.length, in.diameter, in.wall};
  Require(dimensions.Valid(), "invalid_dimensions");
  if (in.operation == "pipes.resize") {
    for (const auto &ref : in.targets) {
      auto &current = p.scene.trusses.at(ref.uuid);
      Require(current.nativePipe.has_value(), "not_native_pipe");
      if (current.nativePipe != dimensions) {
        auto resized = rigging::ResizePipe(current, dimensions);
        Require(bool(resized), "resize_failed");
        current = std::move(resized.instance);
        p.changed = true;
      }
    }
    p.affected = in.targets;
    return;
  }
  for (size_t i = 0; i < in.names.size(); ++i) {
    auto pipe = rigging::PreparePipe(dimensions, in.poses[i], in.names[i], {}, {});
    Require(bool(pipe), "invalid_pipe");
    Insert(p, in, std::move(pipe.instance), ObjectKind::Truss, p.scene.trusses);
  }
}

void Run(Plan &p, const Input &in) {
  Require(in.names.size() == 1 && in.assets.size() <= 4, "invalid_run");
  rigging::StockSizes sizes{false, false, false, false};
  std::map<int, const Asset *> stock;
  for (const auto &a : in.assets) {
    const auto &first = in.assets.front().stock;
    Require(a.stock.manufacturer == first.manufacturer &&
                std::abs(a.stock.widthMm - first.widthMm) <= 1 &&
                std::abs(a.stock.heightMm - first.heightMm) <= 1,
            "incompatible_stock");
    const auto length = static_cast<int>(std::round(a.stock.lengthMm));
    Require(std::abs(a.stock.lengthMm - length) <= .01f && stock.emplace(length, &a).second,
            "ambiguous_stock");
    switch (length) {
    case 3000:
      sizes.threeMetres = true;
      break;
    case 2000:
      sizes.twoMetres = true;
      break;
    case 1000:
      sizes.metre = true;
      break;
    case 500:
      sizes.halfMetre = true;
      break;
    default:
      throw Failure{"unsupported_stock_size"};
    }
  }
  auto run = rigging::PlanRun(in.length, stock.empty() ? rigging::StockSizes{} : sizes);
  if (!stock.empty() && run.unfulfilledMm > 0) {
    // Surface missing nominal pieces for consent if exact stock cannot span the request.
    run = rigging::PlanRun(in.length);
  }
  Require(!run.segments.empty() && run.segments.size() <= 64 && !run.unfulfilledMm, "invalid_span");
  p.span = run.spanMm;
  rigging::Definitions definitions;
  for (const auto &a : in.assets)
    definitions.RegisterLoaded(a.stock);
  const rigging::Placement start{in.poses[0], {}, {}, {}, 400, 400};
  for (const auto &piece : run.segments) {
    const auto it = stock.find(static_cast<int>(piece.lengthMm));
    const Asset *asset = piece.residual || it == stock.end() ? nullptr : it->second;
    auto part = definitions.Prepare(piece, start, [&](const auto &) -> std::optional<std::string> {
      if (!asset)
        return {};
      return asset->stock.modelFile;
    });
    if (!part.resolved) {
      p.generic = true;
      p.warnings.push_back(part.diagnostic);
    }
    p.segments.push_back(
        {piece.offsetMm, piece.lengthMm, piece.residual, part.resolved && asset ? asset->id : ""});
    part.instance.name = in.names.front() + " " + std::to_string(p.segments.size());
    Insert(p, in, std::move(part.instance), ObjectKind::Truss, p.scene.trusses);
  }
}

void Create(Plan &p, const Input &in) {
  for (auto &asset : in.assets) {
    Require(asset.lease && asset.verify, "stale_asset");
    p.scene.runtimeResourceLeases.push_back(asset.lease);
  }
  if (in.operation == "fixtures")
    return Fixtures(p, in);
  if (in.operation == "pipes.create")
    return Pipes(p, in);
  if (in.operation == "run")
    return Run(p, in);
  for (size_t i = 0; i < in.names.size(); ++i) {
    if (in.operation == "screens.create") {
      for (float v : {in.width, in.height, in.depth})
        Require(v >= 10 && v <= 1000000, "invalid_dimensions");
      auto screen = creation::Screen({}, in.names[i], in.poses[i], in.width, in.height, in.depth);
      Insert(p, in, std::move(screen), ObjectKind::SceneObject, p.scene.sceneObjects);
    } else {
      Require(in.operation == "trusses" && in.assets.size() == 1, "invalid_operation");
      auto truss = in.assets.front().stock;
      truss.transform = in.poses[i];
      truss.name = in.names[i];
      Insert(p, in, std::move(truss), ObjectKind::Truss, p.scene.trusses);
    }
  }
}
} // namespace

Plan Prepare(const MvrScene &s, const Input &in, const scene_access::Flags &flags) {
  scene_access::Index access(s, flags);
  Require(!access.Validate(in.targets, true, true), "inaccessible_target");
  Plan plan;
  plan.scene = s;
  if (!in.poses.empty()) {
    ValidateDestination(s, in, flags);
    Create(plan, in);
  } else if (in.operation == "pipes.resize") {
    Pipes(plan, in);
  } else {
    Organize(plan, in, flags, access);
  }
  if (plan.changed && !s.supports.empty())
    plan.warnings.push_back("review_hoist_loads");
  return plan;
}

MutationSummary Publish(ExecutionContext &context, Plan &&plan,
                        const std::function<bool()> &current) {
  Require(current(), "stale_context");
  if (!plan.changed)
    return {};
  MutationTransaction tx(context);
  Require(current(), "stale_context");
  context.scene = std::move(plan.scene);
  return tx.Commit({true}, "Edit scene");
}
} // namespace perastage::command::build
