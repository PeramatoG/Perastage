/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "mvr_gdtf_resolution_dialog.h"
#include "filesystem_path_utils.h"
#include "gdtf_catalog_index.h"
#include "gdtf_import_matching.h"
#include "gdtf_compound_review.h"
#include <wx/wx.h>
#include <algorithm>
#include <exception>
#include <stdexcept>
#include <chrono>
#include <memory>
#include <mutex>

namespace {
// CatalogIndex borrows its entries. Keep both in the same immutable generation
// and compare the payload too, so fingerprint collisions cannot reuse an index.
struct IndexedCatalog {
  const std::string payload, fingerprint;
  const std::vector<mvr::gdtf_catalog_matcher::GdtfCatalogEntry> entries;
  const mvr::gdtf_catalog_matcher::CatalogIndex index;

  IndexedCatalog(const MvrGdtfCatalog &catalog, const std::function<bool()> &cancel)
      : payload(catalog.payload), fingerprint(catalog.fingerprint),
        entries(catalog.entries), index(entries, cancel) {}
};

auto IndexGeneration(const MvrGdtfCatalog &catalog, const std::function<bool()> &cancel) {
  static std::mutex mutex;
  static std::shared_ptr<const IndexedCatalog> previous;
  const bool reusable = !catalog.fingerprint.empty() && !catalog.payload.empty();
  if (reusable) {
    std::lock_guard lock(mutex);
    if (previous && previous->fingerprint == catalog.fingerprint &&
        previous->payload == catalog.payload)
      return previous;
  }
  auto next = std::make_shared<const IndexedCatalog>(catalog, cancel);
  if (reusable && !cancel()) {
    std::lock_guard lock(mutex);
    previous = next;
  }
  return next;
}
} // namespace

using namespace gdtf_resolution;

void MvrGdtfResolutionDialog::StartCatalog() {
  if (stop) {
    ProcessNext();
    return;
  }
  SetBusy(true);
  SetWorkPhase(_("Checking the catalog cache..."));
  worker = std::thread([this] {
    WorkerResult result;
    result.catalogLoaded = true;
    const auto canceled = [this] { return stop.load(); };
    const auto milliseconds = [](auto started) {
      return std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - started).count();
    };
    try {
      const auto catalogStarted = std::chrono::steady_clock::now();
      result.catalog = callbacks.loadCatalog(canceled);
      if (stop) throw std::runtime_error("Canceled");
      *callbacks.stage = CatalogStage::Index;
      bool needsDownload = false;
      const auto catalogMs = milliseconds(catalogStarted);
      const auto generation = IndexGeneration(result.catalog, canceled);
      mvr::gdtf_catalog_matcher::CatalogSearch search(generation->index);
      *callbacks.stage = CatalogStage::Idle;
      std::vector<AnalysisProgress> batch;
      std::unordered_map<std::string, Profile> profiles;
      for (std::size_t index = 0; index < rows.size() && !stop; ++index) {
        const auto request = rows[index].request;
        const auto originalEvidence = rows[index].evidence;
        const auto profilesStarted = std::chrono::steady_clock::now();
        std::vector<Choice> resources;
        Choice fallback;
        auto evidence = originalEvidence;
        evidence.policy = callbacks.policy;
        decltype(result.profileLabels) labels;
        for (const auto &[source, path] :
             std::vector<std::pair<Source, std::string>>{
                 {Source::OriginalMvr, request.mvrPath},
                 {Source::Application, request.appPath}}) {
          if (stop || path.empty())
            continue;
          auto [cached, inserted] = profiles.try_emplace(path);
          if (inserted)
            cached->second = ReadProfile(PathUtils::PathFromUtf8(path), canceled);
          const auto &profile = cached->second;
          if (!profile.usable)
            continue;
          labels[path] = profile.manufacturer + " / " + profile.model;
          if (source == Source::OriginalMvr) {
            resources.push_back({source, {}, path, {}});
            fallback = resources.back();
          }
          for (const auto &mode : profile.modes) {
            Choice choice{source, {}, path, mode.name};
            resources.push_back(choice);
            const bool compatibleFallback = source == Source::OriginalMvr ||
                evidence.requestedFootprint <= 0 || mode.footprint == evidence.requestedFootprint;
            if (evidence.importedModes.size() <= 1 && mode.name == request.modeName &&
                compatibleFallback)
              fallback = choice;
          }
          if (source == Source::OriginalMvr) {
            if (callbacks.replacing) {
              evidence = mvr::gdtf_import_matching::BuildDownloadRequest(
                  {request.type, profile.model, request.requestedFixtureName,
                   profile.manufacturer, profile.fixtureTypeId, request.modeName, 0});
              evidence.patchCapacity = request.patchCapacity;
              evidence.policy = callbacks.policy;
            }
            if (ProfileIdentityCompatible(profile, evidence))
              evidence.embeddedShortName = profile.shortName;
            const auto originalMode = ResolveAutomaticMode(profile, evidence);
            if (originalMode.evidence == ModeEvidence::ImportedName)
              for (const auto &mode : profile.modes)
                if (mode.name == originalMode.mode && mode.footprint > 0)
                  evidence.requestedFootprint = mode.footprint;
          }
          if (evidence.importedModes.size() > 1 &&
              std::all_of(evidence.importedModes.begin(), evidence.importedModes.end(),
                          [&](const auto &mode) { return HasMode(profile, mode); })) {
            Choice preserve{source, {}, path, {}};
            resources.push_back(preserve);
            if (source == Source::OriginalMvr)
              fallback = preserve;
          }
        }
        if (stop)
          break;
        // A missing binding is still a valid decision to keep this group
        // unchanged when confirming replacements for other selected groups.
        if (callbacks.replacing && fallback.source == Source::Unresolved) {
          fallback = {Source::OriginalMvr, {}, {}, {}};
          resources.push_back(fallback);
        }
        evidence.catalogSnapshotSource = result.catalog.online ? "online" : "cache";
        evidence.catalogUpdatedAt = result.catalog.updatedAt;
        evidence.catalogPayloadFingerprint = result.catalog.fingerprint;
        evidence.catalogPayloadBytes = result.catalog.payload.size();
        evidence.catalogParsedEntryCount = result.catalog.entries.size();
        const auto profilesMs = milliseconds(profilesStarted);
        const auto rankingStarted = std::chrono::steady_clock::now();
        auto resolution = Analyze(evidence, result.catalog.entries,
                                  std::move(resources), fallback, {}, canceled,
                                  CatalogIntent::DownloadRequested, search.Rank(evidence, canceled));
        if (stop) break;
        // Partial names can tie before a packaging suffix is removed.
        // Never displace an eligible model, even under always-review.
        const auto &candidates = resolution.ranking.candidates;
        if (!resolution.ranking.downloadRid &&
            std::none_of(candidates.begin(), candidates.end(),
                         [](const auto &candidate) { return candidate.modelSafe; })) {
          if (auto review = mvr::gdtf_catalog_matcher::ReviewConsoleAlternatives(
                  evidence, search, canceled)) {
            evidence = std::move(review->evidence);
            resolution.ranking = std::move(review->ranking);
          }
        }
        if (evidence.policy.preselect &&
            (resolution.ranking.confidence != mvr::gdtf_catalog_matcher::MatchConfidence::Ambiguous ||
             (evidence.policy.infer &&
              evidence.policy.acceptance != mvr::gdtf_catalog_matcher::Acceptance::Strict))) {
          for (const auto &candidate : resolution.ranking.candidates) {
            if (!candidate.modelSafe) continue;
            const auto &rid = resolution.ranking.downloadRid;
            if (rid && *rid != candidate.rid) continue;
            const auto preview = CatalogProfile(candidate);
            // Keep normal downloads for safe matches and incomplete metadata.
            if (rid && (candidate.automaticSafe || preview.modes.empty() ||
                        !ResolveAutomaticMode(preview, evidence, request.patchSpacingHint).mode.empty()))
              break;
            const auto mode = ReviewMode(preview, evidence, request.patchSpacingHint);
            if (mode.empty()) continue;
            if (Select(resolution, {Source::Catalog, candidate.rid, {}, mode},
                       SelectionOrigin::ReviewProposal))
              resolution.ranking.diagnostics += "; review-proposal=" + candidate.rid + "/" + mode;
            break;
          }
        }
        resolution.ranking.diagnostics += "; catalog_load_ms=" + std::to_string(catalogMs) +
            "; profile_read_ms=" + std::to_string(profilesMs) +
            "; ranking_ms=" + std::to_string(milliseconds(rankingStarted));
        if (stop)
          break;
        needsDownload |= resolution.status == Status::Pending || resolution.status == Status::Proposed;
        batch.push_back({index, std::move(resolution), std::move(labels), std::move(evidence)});
        if (index == 0 || batch.size() == 16 || index + 1 == rows.size()) {
          auto *progress = new wxThreadEvent(EVT_MVR_GDTF_ANALYSIS);
          progress->SetPayload(std::move(batch));
          wxQueueEvent(this, progress);
          batch.clear();
        }
      }
      if (needsDownload && !stop && callbacks.prepareCredentials)
        callbacks.prepareCredentials();
    } catch (const std::exception &error) {
      result.catalog.diagnostic = error.what();
    }
    auto *event = new wxThreadEvent(EVT_MVR_GDTF_DONE);
    event->SetPayload(std::make_shared<WorkerResult>(std::move(result)));
    wxQueueEvent(this, event);
  });
}

void MvrGdtfResolutionDialog::OnWorkerDone(wxThreadEvent &event) {
  if (worker.joinable())
    worker.join();
  *callbacks.stage = CatalogStage::Idle;
  if (stop) {
    busy = false;
    ProcessNext();
    return;
  }
  auto result = std::move(*event.GetPayload<std::shared_ptr<WorkerResult>>());
  if (result.catalogLoaded) {
    catalog = std::move(result.catalog);
    if (!catalog.diagnostic.empty())
      phase->SetLabel(wxString::FromUTF8(catalog.diagnostic));
  } else {
    activeDownload = SIZE_MAX;
    FinishDownload(result);
  }
  busy = false;
  if (!result.catalogLoaded)
    RefreshRows(result.row, result.row + 1);
  // Browsing a revision must not advance other rows or accept the dialog.
  const auto next = result.catalogLoaded ? 0 : result.row + 1;
  ProcessNext(previewingCandidate ? rows.size() : next);
}

void MvrGdtfResolutionDialog::ProcessNext(size_t begin) {
  if (stop) {
    for (auto &row : rows)
      gdtf_resolution::Cancel(row.resolution);
    SetBusy(false);
    RefreshRows();
    SetWorkPhase(_("Queue canceled. Original MVR profiles retained."));
    EndModal(wxID_CANCEL);
    return;
  }
  const auto end = previewingCandidate ? std::min(rows.size(), begin + 1) : rows.size();
  for (std::size_t i = begin; i < end; ++i) {
    auto &resolution = rows[i].resolution;
    if (resolution.status != Status::Pending)
      continue;
    const auto attempt = resolution.selected;
    std::optional<MvrGdtfDownload> cached;
    if (const auto found = packages.find(attempt.revisionId); found != packages.end()) {
      if (std::filesystem::is_regular_file(PathUtils::PathFromUtf8(found->second.path)))
        cached = found->second;
      else
        packages.erase(found);
    }
    if (!cached && !callbacks.authenticate()) {
      for (auto j = i; j < end; ++j)
        if (rows[j].resolution.status == Status::Pending)
          Fail(rows[j].resolution, rows[j].resolution.selected,
               "GDTF Share authentication unavailable or canceled.");
      break;
    }
    resolution.status = Status::Downloading;
    activeDownload = i;
    SetBusy(true);
    RefreshRows(i, i + 1);
    determinateProgress = false;
    SetWorkPhase(wxString::Format(_("Connecting and downloading: %s"),
                                  wxString::FromUTF8(rows[i].request.type)));
    const auto evidence = rows[i].evidence;
    const auto origin = resolution.origin;
    const auto originalPath = rows[i].request.mvrPath;
    const auto spacing = rows[i].request.patchSpacingHint;
    worker = std::thread([this, i, attempt, evidence, origin, originalPath, cached, spacing] {
      WorkerResult result;
      result.row = i;
      result.attempt = attempt;
      try {
        result.reused = cached.has_value();
        if (cached)
          result.download = *cached;
        else
          result.download = callbacks.download(attempt, [this, last = std::chrono::steady_clock::time_point{}]
              (long long bytes, long long total) mutable {
          const auto now = std::chrono::steady_clock::now();
          if ((total <= 0 || bytes != total) && now - last < std::chrono::milliseconds(80))
            return;
          last = now;
          auto *event = new wxThreadEvent(EVT_MVR_GDTF_PROGRESS);
          event->SetPayload(std::make_pair(bytes, total));
          wxQueueEvent(this, event);
        }, [this] { return stop.load(); });
        if (!result.download.path.empty()) {
          const auto &profile = result.download.profile;
          bool compatible = true;
          if (origin == SelectionOrigin::Automatic)
            compatible = AutomaticProfileCompatible(profile, evidence, attempt.mode);
          else if (origin == SelectionOrigin::ReviewProposal)
            compatible = !attempt.mode.empty() && ReviewMode(profile, evidence, spacing) == attempt.mode;
          else if (origin == SelectionOrigin::DownloadRequested)
            compatible = ProfileIdentityCompatible(profile, evidence);
          if (!compatible) {
            result.download.path.clear();
            result.download.diagnostic = origin == SelectionOrigin::ReviewProposal
                ? "The package does not validate the proposed model or DMX mode."
                : "Downloaded package differs from catalog model evidence.";
          } else if (!stop) {
            result.identicalToOriginal = SameProfileBytes(PathUtils::PathFromUtf8(originalPath),
                PathUtils::PathFromUtf8(result.download.path), [this] { return stop.load(); });
          }
        }
      } catch (const std::exception &error) {
        result.download.diagnostic = error.what();
      }
      auto *event = new wxThreadEvent(EVT_MVR_GDTF_DONE);
      event->SetPayload(std::make_shared<WorkerResult>(std::move(result)));
      wxQueueEvent(this, event);
    });
    return;
  }
  SetBusy(false);
  RefreshRows();
  const bool missingModes = std::any_of(rows.begin(), rows.end(), [](const auto &row) {
    return row.resolution.status == Status::ModeRequired;
  });
  phase->SetLabel(missingModes ? _("Downloads finished. Choose a DMX mode or another source.")
                               : _("Queue finished."));
  gauge->SetValue(100);
  if (previewingCandidate) {
    previewingCandidate = false;
    return;
  }
  const bool needsReview = std::any_of(rows.begin(), rows.end(), [&](const Row &row) {
    if (callbacks.policy.review == mvr::gdtf_catalog_matcher::Review::Uncertain &&
        row.resolution.origin != SelectionOrigin::User &&
        row.resolution.ranking.confidence == mvr::gdtf_catalog_matcher::MatchConfidence::Ambiguous)
      return true;
    return row.resolution.status == Status::Proposed ||
        row.automaticModeUnresolved || row.resolution.status == Status::ModeRequired ||
        row.resolution.status == Status::DownloadFailed ||
        row.resolution.status == Status::Unresolved ||
        (row.resolution.origin == SelectionOrigin::Automatic &&
         !row.resolution.ranking.downloadRid);
  });
  // Existing visible fallbacks were accepted by OK. Only new problems in this
  // batch need another review before its requested close.
  const bool acceptanceNeedsReview = std::any_of(acceptanceRows.begin(), acceptanceRows.end(),
      [&](std::size_t index) {
        const auto &row = rows[index];
        return row.resolution.status == Status::Proposed ||
            row.automaticModeUnresolved || row.resolution.status == Status::ModeRequired ||
            row.resolution.status == Status::DownloadFailed || row.resolution.status == Status::Unresolved;
      });
  const bool accept = (acceptWhenFinished && !acceptanceNeedsReview) ||
      (automaticClose && !needsReview &&
       callbacks.policy.review != mvr::gdtf_catalog_matcher::Review::Always);
  acceptWhenFinished = false;
  acceptanceRows.clear();
  if (accept)
    EndModal(wxID_OK);
}

void MvrGdtfResolutionDialog::ApplyAndAccept() {
  if (busy || stop)
    return;
  acceptWhenFinished = true;
  acceptanceRows.clear();
  for (std::size_t index = 0; index < rows.size(); ++index) {
    auto &row = rows[index];
    if (row.resolution.status == Status::Proposed) {
      row.resolution.status = Status::Pending;
      row.resolution.ranking.diagnostics += "; review-accepted=" + row.resolution.selected.revisionId;
    }
    if (row.resolution.status == Status::Pending || row.resolution.status == Status::DownloadFailed ||
        row.resolution.status == Status::ModeRequired)
      acceptanceRows.push_back(index);
    if (row.resolution.status == Status::DownloadFailed) {
      if (row.resolution.origin == SelectionOrigin::ReviewProposal)
        row.resolution.status = Status::Pending;
      else
        Select(row.resolution, row.resolution.selected, row.resolution.origin);
    }
  }
  ProcessNext();
}

void MvrGdtfResolutionDialog::EndModal(int code) {
  if (worker.joinable()) {
    RequestCancel();
    return;
  }
  wxDialog::EndModal(code);
}

void MvrGdtfResolutionDialog::RequestCancel() {
  stop = true;
  cancelRequested = true;
  if (busy) {
    cancel->Disable();
    SetWorkPhase(_("Canceling..."));
  } else {
    for (auto &row : rows)
      gdtf_resolution::Cancel(row.resolution);
    EndModal(wxID_CANCEL);
  }
}
