#include "command/command_dmx.h"

#include "autopatcher.h"
#include "command/command_mutation_transaction.h"
#include "project_cache_validation.h"
#include "gdtf/fixture_mode_patch.h"

#include <algorithm>
#include <array>
#include <tuple>

namespace perastage::command::dmx {
namespace {
using namespace dmx_patch;
using Ids = std::set<std::string>;

Report Failure(const Options &options, std::string code, std::string reason,
               const std::string &uuid = {}) {
  Report report;
  report.result.request = Request{options.operation, {}};
  report.result.outcome = Outcome::ValidationError;
  report.result.diagnostics.push_back({DiagnosticSeverity::Error, DiagnosticPhase::Validation,
      "dmx." + code, uuid.empty() ? reason : uuid + ": " + reason});
  if (!uuid.empty()) report.findings.push_back({uuid, code, reason});
  return report;
}

std::string IssueName(Issue issue) {
  switch (issue) {
  case Issue::Unpatched: return "unpatched";
  case Issue::InvalidAddress: return "invalid_address";
  case Issue::InvalidBreak: return "invalid_break";
  case Issue::UnresolvedDefinition: return "unresolved_definition";
  case Issue::UnresolvedChannel: return "unresolved_channel";
  case Issue::Overflow: return "overflow";
  }
  return "unknown";
}

bool Known(const Allocation &a) {
  return a.known && !a.unresolved && !a.offsets.empty();
}

bool Fits(const Allocation &a) {
  if (!Known(a) || a.invalid || !a.offsets.contains("0")) return false;
  for (const auto &[key, offsets] : a.offsets) {
    if (key != "0" && !a.starts.contains(key)) return false;
    const int channel = a.starts.contains(key) ? a.starts.at(key).channel : 1;
    if (*offsets.rbegin() > 513 - channel) return false;
  }
  for (const auto &[key, start] : a.starts)
    if (!a.offsets.contains(key)) return false;
  return true;
}

// Keep sparse offsets and missing breaks distinct. Compare against all occupants,
// even when only one side of an overlap was requested.
void Describe(Report &report, const Snapshot &snapshot, const Options &options,
              const Ids &ids, const MvrScene &before, const MvrScene &after) {
  std::map<Universe, std::array<const std::string *, 512>> first;
  std::map<std::string, Finding> conflicts;
  Ids included;
  for (const auto &[id, a] : snapshot.allocations) {
    if (options.universe && std::none_of(a.starts.begin(), a.starts.end(),
        [&](const auto &entry) { return entry.second.universe == options.universe; })) continue;
    const bool include = ids.empty() || ids.contains(id);
    Row row;
    if (include) {
      included.insert(id);
      const auto &f = after.fixtures.at(id);
      row.uuid = id;
      row.address = f.address;
      row.mode = f.gdtfMode;
      row.previousAddress = before.fixtures.at(id).address;
      row.previousMode = before.fixtures.at(id).gdtfMode;
      row.starts = a.starts;
      if (!Known(a)) report.findings.push_back({id, "unknown_footprint", {}});
      if (a.invalid) report.findings.push_back({id, "invalid_assignment", {}});
    }
    for (const auto &[key, start] : a.starts) {
      if (options.universe && start.universe != options.universe) continue;
      if (!a.offsets.contains(key)) {
        if (include && a.known) report.findings.push_back({id, "unresolved_break", key});
        continue;
      }
      auto &slots = first[start.universe];
      for (int offset : a.offsets.at(key)) {
        if (offset > 513 - start.channel) break;
        const int channel = start.channel + (offset - 1);
        auto &owner = slots[channel - 1];
        if (!owner) owner = &id;
        else if (*owner != id) {
          auto record = [&](const std::string &uuid, const std::string &other) {
            if (!conflicts.contains(uuid))
              conflicts.emplace(uuid, Finding{uuid, "overlap", {}, other,
                  std::to_string(start.universe) + "." + std::to_string(channel)});
          };
          record(id, *owner);
          record(*owner, id);
        }
        if (!include || options.operation != kPatch) continue;
        auto &ranges = row.occupancy;
        if (!ranges.empty() && ranges.back().mvrBreak == key && ranges.back().last == channel - 1)
          ranges.back().last = channel;
        else ranges.push_back({key, start.universe, channel, channel});
      }
    }
    if (include && options.operation != kValidate) report.rows.push_back(std::move(row));
  }
  std::set<std::tuple<std::string, Issue, std::string>> seen;
  for (const auto &d : snapshot.diagnostics)
    if (included.contains(d.uuid) && seen.emplace(d.uuid, d.issue, d.detail).second)
      report.findings.push_back({d.uuid, IssueName(d.issue), d.detail});
  for (auto &[id, conflict] : conflicts)
    if (included.contains(id)) report.findings.push_back(std::move(conflict));
}

std::string PreviewToken(const Options &options, std::size_t revision,
                         const MvrScene &scene, const Snapshot &snapshot,
                         const MvrScene &planned, std::size_t sceneEpoch) {
  project_cache::FingerprintAccumulator hash;
  auto bytes = [&](const auto &value) { hash.Update(&value, sizeof(value)); };
  auto add = [&](const std::string &s) {
    bytes(s.size());
    hash.Update(s.data(), s.size());
  };
  bytes(sceneEpoch);
  bytes(revision);
  add(options.scope);
  for (const auto &value : options.values) add(value);
  bytes(options.startUniverse);
  bytes(options.startChannel);
  if (options.scope == "selection")
    for (const auto &id : options.uuids) add(id);
  for (const auto &[id, a] : snapshot.allocations) {
    const auto &f = scene.fixtures.at(id);
    add(id);
    add(f.address);
    add(f.gdtfSpec);
    add(f.gdtfMode);
    add(f.typeName);
    add(f.position);
    add(f.positionName);
    for (auto v : f.GetPosition()) bytes(v);
    if (f.dmxAddresses) {
      for (const auto &entry : f.dmxAddresses->entries) {
        add(entry.breakId.value_or(""));
        add(entry.value);
      }
      for (const auto &n : f.dmxAddresses->networks) {
        add(n.geometry);
        for (const auto *v : {&n.ipv4, &n.subnetmask, &n.ipv6, &n.dhcp, &n.hostname})
          add(v->value_or(""));
      }
    }
    for (const auto &[key, offsets] : a.offsets) {
      add(key);
      for (int offset : offsets) bytes(offset);
    }
    add(planned.fixtures.at(id).address);
  }
  return hash.Finish();
}

Report ListModes(const MvrScene &scene, const Ids &ids,
                 const DocumentResolver &resolve) {
  Report report;
  for (const auto &id : ids) {
    const auto &f = scene.fixtures.at(id);
    Row row;
    row.uuid = id;
    row.mode = f.gdtfMode;
    const auto doc = resolve ? resolve(f) : nullptr;
    int matches = 0;
    if (doc) for (const auto &mode : doc->modes) {
      bool known = !mode.footprintsByBreak.empty();
      for (const auto &c : mode.channels) {
        if (c.virtualChannel) continue;
        if (c.effectiveDmxBreak.value_or(0) < 1 || c.offsets.empty()) known = false;
        for (const auto &offset : c.offsets)
          if (!offset.valid || offset.normalized.value_or(0) < 1) known = false;
      }
      if (!known) report.findings.push_back({id, "unknown_footprint", mode.name});
      if (mode.name == f.gdtfMode) ++matches;
      row.modes.push_back({mode.name, mode.footprintsByBreak, known});
    }
    if (matches != 1) report.findings.push_back({id, "unresolved_definition", f.gdtfMode});
    report.rows.push_back(std::move(row));
  }
  return report;
}
} // namespace

Report ReviewReplacement(const Options &options, const MvrScene &before, const MvrScene &planned,
                         const Snapshot &snapshot, std::size_t revision, std::size_t epoch) {
  Report report;
  Describe(report, snapshot, options, Ids(options.uuids.begin(), options.uuids.end()), before, planned);
  report.token = PreviewToken(options, revision, before, snapshot, planned, epoch);
  return report;
}

Report Execute(const Options &o, ExecutionContext &context, const DocumentResolver &resolve,
               std::size_t revision, std::size_t sceneEpoch) {
  const auto &scene = context.scene;
  const bool automatic = o.operation == kPreview || o.operation == kApply;
  const bool edit = o.operation == kUpdate || o.operation == kMode;
  Ids ids;
  for (const auto &id : o.uuids) {
    if (id.empty() || !scene.fixtures.contains(id) || !ids.insert(id).second)
      return Failure(o, "invalid_target", "Expected a unique active fixture UUID.", id);
  }
  Report report;
  if (o.operation == kModes) {
    if (ids.empty()) return Failure(o, "missing_targets", "Specify fixture UUIDs.");
    return ListModes(scene, ids, resolve);
  }
  if (o.operation == kPatch || o.operation == kValidate) {
    Describe(report, BuildSnapshot(scene, o.universe, resolve), o, ids, scene, scene);
    return report;
  }
  if (automatic && o.scope == "global" && o.operation == kPreview && ids.empty())
    for (const auto &[id, f] : scene.fixtures) ids.insert(id);
  if (ids.empty() || (!edit && !automatic) || (edit && ids.size() != o.values.size()))
    return Failure(o, "invalid_batch", "Supply explicit fixture UUIDs and one value per edit.");
  std::vector<scene_grouping::SceneTransformTarget> targets;
  for (const auto &id : ids) targets.push_back({MvrNodeType::Fixture, id});
  if (auto denial = context.mutationHost.CheckTransform(targets))
    return Failure(o, "access_denied", denial->message);

  MvrScene planned;
  planned.fixtures = scene.fixtures;
  if (automatic) {
    const bool global = o.scope == "global";
    if ((!global && o.scope != "selection") || (global && ids.size() != scene.fixtures.size()) ||
        o.startUniverse < 1 || o.startChannel < 1 || o.startChannel > 512)
      return Failure(o, "invalid_plan", "Check scope, global fixture set and starting address.");
    const auto source = BuildSnapshot(scene, 0, resolve);
    for (const auto &[id, a] : source.allocations) {
      const auto &f = scene.fixtures.at(id);
      if (a.invalid || (!a.starts.empty() && (!a.starts.contains("0") ||
          !patch::ParseFixturePatchAddress(f.address))))
        return Failure(o, "invalid_assignment", "Cannot plan around this address.", id);
      if (!ids.contains(id) && a.starts.empty()) continue;
      if (!Known(a)) return Failure(o, "unknown_footprint", "Resolve the GDTF mode first.", id);
      if (a.offsets.size() != 1 || !a.offsets.contains("0") || a.starts.size() > 1 ||
          *a.offsets.at("0").rbegin() > 512)
        return Failure(o, "unsupported_breaks", "AutoPatch requires a single primary footprint.", id);
    }
    const auto count = [&](const MvrScene &, const Fixture &f) {
      return *source.allocations.at(f.uuid).offsets.at("0").rbegin();
    };
    const auto result = global
        ? AutoPatcher::AutoPatch(planned, o.startUniverse, o.startChannel, count)
        : AutoPatcher::AutoPatchSelection(planned, o.uuids, count);
    if (!result) return Failure(o, "plan_failed", result.detail, result.fixtureUuid);
    report.token = PreviewToken(o, revision, scene, source, planned, sceneEpoch);
    if (o.operation == kApply && report.token != o.token)
      return Failure(o, "stale_preview", "Scene, plan or patch changed. Preview again.");
  } else {
    for (std::size_t i = 0; i < o.uuids.size(); ++i) {
      const auto &id = o.uuids[i];
      auto &f = planned.fixtures.at(id);
      const auto &value = o.values[i];
      if (o.operation == kMode) {
        if (value.empty()) return Failure(o, "invalid_mode", "Expected an exact mode name.", id);
        f.gdtfMode = value;
      } else {
        if (!value.empty() && !patch::ParseFixturePatchAddress(value))
          return Failure(o, "invalid_address", "Use universe.channel or an empty string.", id);
        if (value.empty() && f.dmxAddresses) {
          for (const auto &entry : f.dmxAddresses->entries)
            if (patch::DmxInteger(entry.breakId.value_or("0"), true) == "0" &&
                patch::DmxPrimaryProjection(entry.value).empty())
              return Failure(o, "invalid_address", "Primary address outside editable range.", id);
        }
        const auto result = patch::SetFixturePrimaryPatch(f, value);
        if (!result) return Failure(o, "invalid_address", result.detail, id);
      }
    }
  }

  const auto snapshot = BuildSnapshot(planned, 0, resolve);
  bool changed = false;
  for (const auto &id : ids) {
    const auto &a = snapshot.allocations.at(id);
    const auto &before = scene.fixtures.at(id);
    const auto &after = planned.fixtures.at(id);
    if (o.operation == kMode) {
      const auto doc = resolve ? resolve(after) : nullptr;
      const auto *mode = doc ? doc->FindMode(after.gdtfMode) : nullptr;
      if (!a.known || !mode)
        return Failure(o, "unresolved_definition", "No unique mode in the active GDTF.", id);
      if (!Known(a))
        return Failure(o, "unknown_footprint", "Cannot verify physical mode channels.", id);
      const auto error = fixture_replacement::ValidateModePatch(after, *mode);
      if (!error.empty()) return Failure(o, "incompatible_patch", error, id);
    } else if (!after.address.empty() && !Fits(a))
      return Failure(o, Known(a) ? "incompatible_patch" : "unknown_footprint",
                     "Cannot verify mode breaks and channel range.", id);
    changed |= before.address != after.address || before.gdtfMode != after.gdtfMode;
  }
  Describe(report, snapshot, o, ids, scene, planned);
  if (o.operation == kPreview) return report;
  report.result.request = Request{o.operation, {}};
  if (!report.findings.empty())
    report.result.diagnostics.push_back({DiagnosticSeverity::Warning, DiagnosticPhase::Validation,
        "dmx.patch_warnings", "Review the returned patch findings."});
  if (!changed) return report;
  try {
    MutationTransaction transaction(context);
    for (const auto &id : ids) {
      auto &target = context.scene.fixtures.at(id);
      auto &next = planned.fixtures.at(id);
      if (o.operation == kMode) target.gdtfMode = std::move(next.gdtfMode);
      else {
        target.address = std::move(next.address);
        target.dmxAddresses = std::move(next.dmxAddresses);
      }
    }
    MutationSummary changes;
    changes.sceneChanged = true;
    report.result.mutation = transaction.Commit(changes, o.operation == kMode
        ? "Change fixture DMX modes" : automatic ? "AutoPatch" : "Edit DMX patch");
  } catch (const std::exception &error) {
    auto failure = Failure(o, "publication_failed", error.what());
    failure.result.outcome = Outcome::ExecutionError;
    failure.result.diagnostics.front().phase = DiagnosticPhase::Execution;
    return failure;
  }
  return report;
}
} // namespace perastage::command::dmx
