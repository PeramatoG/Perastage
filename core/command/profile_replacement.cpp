#include "command/profile_replacement.h"
#include "command/command_mutation_transaction.h"

#include <algorithm>
#include <set>

namespace perastage::command::profiles {
namespace {
Plan Failure(std::string code, std::string detail = {}, std::string uuid = {}) {
  Plan plan;
  plan.error = std::move(code);
  plan.detail = std::move(detail);
  plan.uuid = std::move(uuid);
  return plan;
}
} // namespace

Plan Prepare(ExecutionContext &context, const Package &asset, const std::string &name,
             const std::vector<std::string> &ids, const dmx_patch::DocumentResolver &resolve,
             std::size_t revision, std::size_t epoch) {
  const auto &scene = context.scene;
  if (ids.empty() || ids.size() > 256) return Failure("invalid_batch");
  std::set<std::string> targets;
  std::vector<scene_grouping::SceneTransformTarget> access;
  for (const auto &id : ids) {
    if (id.empty() || !scene.fixtures.contains(id) || !targets.insert(id).second)
      return Failure("invalid_target", {}, id);
    access.push_back({MvrNodeType::Fixture, id});
  }
  if (auto denial = context.mutationHost.CheckTransform(access))
    return Failure("access_denied", denial->message);
  if (!asset.lease || !asset.modes || !asset.verify || !asset.verify())
    return Failure("asset_unavailable");
  const auto *mode = asset.modes->FindMode(name);
  if (!mode || name.empty() || std::ranges::count(asset.description.dmxModeNames, name) != 1)
    return Failure("invalid_mode");

  Plan plan;
  MvrScene planned;
  planned.fixtures = scene.fixtures;
  gdtf_resolution::Resolution result;
  result.applied = {gdtf_resolution::Source::Catalog, asset.rid, asset.path, name};
  result.packageNames.emplace(asset.path, asset.filename);
  for (const auto &id : ids) {
    auto &candidate = planned.fixtures.at(id);
    const auto &binding = candidate.package;
    const bool same = binding.Matches(candidate.gdtfSpec) && binding.source == "share" &&
        binding.revisionId == asset.rid && (candidate.gdtfSpec == asset.path ||
            (asset.identical && asset.identical(candidate)));
    result.status = same ? gdtf_resolution::Status::Identical : gdtf_resolution::Status::Downloaded;
    const bool changed = fixture_replacement::Bind(candidate, result);
    const auto reason = fixture_replacement::ValidateReplacementPatch(candidate, *mode, asset.wires);
    if (!reason.empty()) return Failure("incompatible_assignment", reason, id);
    if (!changed) continue;
    candidate.typeName = asset.description.fixtureTypeName;
    const auto &color = asset.description.modelColorHex;
    fixture_replacement::ApplyPhysicalProperties(candidate, asset.description,
        color.empty() ? candidate.automaticVisualColorHex : color);
    plan.changes.emplace_back(id, candidate);
  }
  const auto snapshot = dmx_patch::BuildSnapshot(planned, 0, [&](const Fixture &f) {
    return targets.contains(f.uuid) ? asset.modes : resolve(f);
  });
  for (const auto &id : ids) {
    const auto &a = snapshot.allocations.at(id);
    if (!a.known || a.unresolved || a.invalid || a.offsets.empty())
      return Failure("unverified_patch", {}, id);
    for (const auto &[key, start] : a.starts)
      if (!a.offsets.contains(key)) return Failure("incompatible_assignment", key, id);
    for (const auto &[key, offsets] : a.offsets)
      if (!a.starts.empty() && !a.starts.contains(key))
        return Failure("missing_break", key, id);
  }
  dmx::Options options;
  options.operation = dmx::kValidate;
  options.scope = "selection";
  options.uuids = ids;
  options.values = {asset.rid, asset.digest, name, asset.path};
  // An old resource may have changed on disk even without a scene edit.
  for (const auto &[id, candidate] : plan.changes) options.values.push_back(id);
  auto report = dmx::ReviewReplacement(options, scene, planned, snapshot, revision, epoch);
  plan.token = std::move(report.token);
  plan.findings = std::move(report.findings);
  return plan;
}

MutationSummary Publish(ExecutionContext &context, Plan &plan, const Package &asset) {
  if (!plan.error.empty() || plan.changes.empty()) return {};
  MutationTransaction transaction(context);
  auto &leases = context.scene.runtimeResourceLeases;
  const bool usesAsset = std::ranges::any_of(plan.changes, [&](const auto &item) {
    return item.second.gdtfSpec == asset.path;
  });
  if (usesAsset && std::ranges::find(leases, asset.lease) == leases.end())
    leases.push_back(asset.lease);
  for (auto &[id, fixture] : plan.changes)
    context.scene.fixtures.at(id) = std::move(fixture);
  return transaction.Commit({true, false}, "replace fixture profiles");
}
} // namespace perastage::command::profiles
