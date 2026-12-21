/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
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
#include "layer_identity.h"
#include "mvrimporter.h"
#include "apppaths.h"
#include "build_info.h"
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "mvr_import_application_read_services.h"
#include "mvr_import_package.h"
#include "mvr_import_project_application.h"
#include "mvr_import_resource_resolver.h"
#include "mvr_read_service.h"
#include "mvr_scene_node_reader.h"
#ifdef PERASTAGE_ENABLE_MVR_GDTF_DOWNLOAD_API
#include "../gui/mvr_gdtf_resolution_workflow.h"
#include "file_import_utils.h"
#endif
#include "dummyprofilelibrary.h"
#include "gdtfdictionary.h"
#include "fixture_visual_color.h"
#include "fixture_network_reference.h"
#include "gdtf_fixture_category.h"
#include "gdtf_import_matching.h"
#include "gdtf_patch_evidence.h"
#include "fixture_patch_service.h"
#include "gdtfloader.h"
#include "geometry_bounds_resolver.h"
#include "groupobject.h"
#include "layer_service.h"
#include "matrixutils.h"
#include "primitive_model_resources.h"
#include "projectutils.h"
#include "runtime_storage.h"
#include "scene_grouping.h"
#include "sceneobject.h"
#include "support.h"
#include "truss_dimension_resolution.h"
#include "trussloader.h"
#include "utf8_utils.h"
#include "uuidutils.h"

#include "consolepanel.h"
#include <chrono>
#include "json.hpp"
#include "logger.h"

#include <algorithm>
#include <map>
#include <array>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream> // Required for std::ofstream
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <wx/filename.h>
#include <wx/scrolwin.h>
#include <wx/intl.h>
#include <wx/mstream.h>
#include <wx/stdpaths.h>
#include <wx/wfstream.h>
#include <wx/wx.h>

namespace fs = std::filesystem;

// Helper to convert between std::u8string and std::string without
// losing the underlying UTF-8 byte sequence.
static std::string ToString(const std::u8string &s) {
  return std::string(s.begin(), s.end());
}

static std::string Trim(const std::string &s) {
  const char *ws = " \t\r\n";
  size_t start = s.find_first_not_of(ws);
  if (start == std::string::npos)
    return {};
  size_t end = s.find_last_not_of(ws);
  return s.substr(start, end - start + 1);
}

// Builds a stable per-parent key for SceneObject child geometry instances.
static std::string BuildSceneObjectGeometryInstanceKey(
    const std::string &parentUuid, const std::string &childKind,
    size_t childIndex, const std::string &symdefUuid = {}) {
  std::ostringstream key;
  key << parentUuid << '/' << childKind << '/' << childIndex;
  if (!symdefUuid.empty())
    key << '/' << symdefUuid;
  return key.str();
}

static std::string ToLowerCopy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return s;
}

static std::string NormalizeSlashes(std::string path) {
  std::replace(path.begin(), path.end(), '\\', '/');
  return path;
}

static bool IsNearlyEqualRelative(float a, float b, float relEps) {
  if (!std::isfinite(a) || !std::isfinite(b))
    return false;
  const float scale = std::max(std::max(std::fabs(a), std::fabs(b)), 1.0e-6f);
  return std::fabs(a - b) <= relEps * scale;
}

static bool IsGeometryMatrixContext(const std::string &contextTag) {
  if (contextTag == "SceneObject/Geometry3D" ||
      contextTag == "Truss/Geometry3D" || contextTag == "Symbol") {
    return true;
  }
  return contextTag.find("Geometry3D") != std::string::npos;
}

static std::string
JoinMatrixContextCounts(const std::unordered_map<std::string, size_t> &counts) {
  if (counts.empty())
    return "none";

  std::vector<std::pair<std::string, size_t>> sorted(counts.begin(),
                                                     counts.end());
  std::sort(sorted.begin(), sorted.end(), [](const auto &lhs, const auto &rhs) {
    if (lhs.second != rhs.second)
      return lhs.second > rhs.second;
    return lhs.first < rhs.first;
  });

  std::ostringstream oss;
  for (size_t i = 0; i < sorted.size(); ++i) {
    if (i > 0)
      oss << ", ";
    oss << sorted[i].first << "=" << sorted[i].second;
  }
  return oss.str();
}

static std::string GenerateShortToken(size_t length = 10) {
  static constexpr char kAlphabet[] = "0123456789abcdefghijklmnopqrstuvwxyz";
  std::random_device rd;
  std::mt19937_64 rng(rd());
  std::uniform_int_distribution<size_t> dist(0, sizeof(kAlphabet) - 2);

  std::string token;
  token.reserve(length);
  for (size_t i = 0; i < length; ++i)
    token.push_back(kAlphabet[dist(rng)]);
  return token;
}

// Parses a trimmed float token and accepts only full-token numeric input.
static bool TryParseFloat(const std::string &text, float &out) {
  if (text.empty())
    return false;

  const auto first =
      std::find_if_not(text.begin(), text.end(),
                       [](unsigned char c) { return std::isspace(c); });
  if (first == text.end())
    return false;
  const auto last =
      std::find_if_not(text.rbegin(), text.rend(), [](unsigned char c) {
        return std::isspace(c);
      }).base();
  std::string_view trimmed(&(*first), static_cast<size_t>(last - first));

  errno = 0;
  std::string trimmedText(trimmed);
  char *endPtr = nullptr;
  const double parsed = std::strtod(trimmedText.c_str(), &endPtr);
  if (endPtr == trimmedText.c_str() + trimmedText.size() && errno != ERANGE &&
      std::isfinite(parsed) && std::isfinite(static_cast<float>(parsed))) {
    out = static_cast<float>(parsed);
    return true;
  }
  return false;
}

static std::string CieToHex(const std::string &cie) {
  std::string t = cie;
  std::replace(t.begin(), t.end(), ',', ' ');
  std::stringstream ss(t);
  double x = 0.0, y = 0.0, Yv = 0.0;
  if (!(ss >> x >> y >> Yv) || y <= 0.0)
    return {};
  double X = x * (Yv / y);
  double Z = (1.0 - x - y) * (Yv / y);
  double r = 3.2406 * X - 1.5372 * Yv - 0.4986 * Z;
  double g = -0.9689 * X + 1.8758 * Yv + 0.0415 * Z;
  double b = 0.0557 * X - 0.2040 * Yv + 1.0570 * Z;
  auto gamma = [](double c) {
    c = std::max(0.0, c);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
  };
  r = gamma(r);
  g = gamma(g);
  b = gamma(b);
  r = std::clamp(r, 0.0, 1.0);
  g = std::clamp(g, 0.0, 1.0);
  b = std::clamp(b, 0.0, 1.0);
  int R = static_cast<int>(std::round(r * 255.0));
  int G = static_cast<int>(std::round(g * 255.0));
  int B = static_cast<int>(std::round(b * 255.0));
  std::ostringstream os;
  os << '#' << std::uppercase << std::hex << std::setfill('0') << std::setw(2)
     << R << std::setw(2) << G << std::setw(2) << B;
  return os.str();
}

// Describes the import source kind for diagnostic logging.
static const char *DescribeMvrImportSourceKind(MvrImportSourceKind sourceKind) {
  switch (sourceKind) {
  case MvrImportSourceKind::ExternalImport:
    return "ExternalImport";
  case MvrImportSourceKind::ProjectRestore:
    return "ProjectRestore";
  case MvrImportSourceKind::MergeImport:
    return "MergeImport";
  }
  return "Unknown";
}

static bool IsDetailedMvrImportLogEnabled() {
  return ConfigManager::Get().GetFloat("mvr_import_detailed_log") >= 0.5f;
}

enum class ConsoleOutput { Normal, GroupedDiagnostic, LogOnly };

static void LogMessage(Logger::Level level, const std::string &msg,
                       ConsoleOutput output = ConsoleOutput::Normal) {
  if (level == Logger::Level::Debug && !IsDetailedMvrImportLogEnabled())
    return;

  Logger::Instance().Log(level, msg);
  if (output != ConsoleOutput::LogOnly && ConsolePanel::Instance() && wxTheApp) {
    constexpr size_t kMaxConsoleMessageLength = 8 * 1024;
    const std::string suffix = "... (truncated)";
    std::string panelMsg = msg;
    if (panelMsg.size() > kMaxConsoleMessageLength) {
      size_t keepLength = kMaxConsoleMessageLength > suffix.size()
                              ? kMaxConsoleMessageLength - suffix.size()
                              : 0;
      panelMsg = panelMsg.substr(0, keepLength) + suffix;
    }
    wxString wmsg = wxString::FromUTF8(panelMsg.c_str());
    const bool diagnostic = output == ConsoleOutput::GroupedDiagnostic;
    wxTheApp->CallAfter([wmsg, diagnostic]() {
      if (auto *panel = ConsolePanel::Instance()) {
        const auto start = std::chrono::steady_clock::now();
        panel->AppendMessage(wmsg);
        if (diagnostic) {
          const auto elapsed = std::chrono::steady_clock::now() - start;
          LogMessage(Logger::Level::Info, "MVR grouped console append [us] " +
              std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(
                  elapsed).count()), ConsoleOutput::LogOnly);
        }
      }
    });
  }
}

static void LogMessage(const std::string &msg) {
  LogMessage(Logger::Level::Info, msg);
}

using GdtfConflict = mvr::SceneReadGdtfConflict;

enum class GdtfConflictChoice { Mvr, App, Download };

struct GdtfConflictSelection {
  GdtfConflictChoice choice = GdtfConflictChoice::App;
};

static std::unordered_map<std::string, GdtfConflictSelection>
PromptGdtfConflicts(const std::vector<GdtfConflict> &conflicts) {
  std::unordered_map<std::string, GdtfConflictSelection> chosen;
  if (conflicts.empty())
    return chosen;

  auto selectAll = [](const std::vector<wxRadioButton *> &buttons) {
    for (wxRadioButton *button : buttons) {
      if (button)
        button->SetValue(true);
    }
  };

  wxDialog dlg(nullptr, wxID_ANY, _("Resolve GDTF source conflicts"),
               wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  wxBoxSizer *topSizer = new wxBoxSizer(wxVERTICAL);
  wxStaticText *subtitle = new wxStaticText(
      &dlg, wxID_ANY, _("Choose which source to keep for each fixture type."));
  subtitle->SetForegroundColour(wxColour(145, 145, 145));
  topSizer->Add(subtitle, 0, wxLEFT | wxRIGHT | wxTOP, 10);

  auto *scroll = new wxScrolledWindow(&dlg, wxID_ANY);
  scroll->SetScrollRate(dlg.FromDIP(12), dlg.FromDIP(20));
  wxFlexGridSizer *grid = new wxFlexGridSizer(4, 8, 10);
  grid->AddGrowableCol(0, 1);

  wxStaticText *typeHeader = new wxStaticText(scroll, wxID_ANY, _("Type"));
  wxStaticText *mvrHeader = new wxStaticText(scroll, wxID_ANY, _("MVR"));
  wxStaticText *appHeader = new wxStaticText(scroll, wxID_ANY, _("App"));
  wxStaticText *downloadHeader =
      new wxStaticText(scroll, wxID_ANY, _("Download GDTF"));
  wxFont headerFont = typeHeader->GetFont();
  headerFont.SetWeight(wxFONTWEIGHT_BOLD);
  typeHeader->SetFont(headerFont);
  mvrHeader->SetFont(headerFont);
  appHeader->SetFont(headerFont);
  downloadHeader->SetFont(headerFont);
  grid->Add(typeHeader, 0, wxALIGN_CENTER_VERTICAL);
  grid->Add(mvrHeader, 0, wxALIGN_CENTER_HORIZONTAL);
  grid->Add(appHeader, 0, wxALIGN_CENTER_HORIZONTAL);
  grid->Add(downloadHeader, 0, wxALIGN_CENTER_HORIZONTAL);

  wxButton *selectAllMvrButton = new wxButton(scroll, wxID_ANY, _("Select all"));
  wxButton *selectAllAppButton = new wxButton(scroll, wxID_ANY, _("Select all"));
  wxButton *selectAllDownloadButton =
      new wxButton(scroll, wxID_ANY, _("Select all"));
  grid->Add(new wxStaticText(scroll, wxID_ANY, wxEmptyString));
  grid->Add(selectAllMvrButton, 0, wxALIGN_CENTER_HORIZONTAL);
  grid->Add(selectAllAppButton, 0, wxALIGN_CENTER_HORIZONTAL);
  grid->Add(selectAllDownloadButton, 0, wxALIGN_CENTER_HORIZONTAL);

  std::vector<wxRadioButton *> mvrBtns;
  std::vector<wxRadioButton *> appBtns;
  std::vector<wxRadioButton *> downloadBtns;
  for (const auto &c : conflicts) {
    grid->Add(
        new wxStaticText(scroll, wxID_ANY, wxString::FromUTF8(c.type.c_str())));
    wxRadioButton *mvr = new wxRadioButton(
        scroll, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    wxRadioButton *app = nullptr;
    wxRadioButton *download = new wxRadioButton(scroll, wxID_ANY, "");
    grid->Add(mvr, 0, wxALIGN_CENTER);
    if (c.hasDictionaryEntry) {
      app = new wxRadioButton(scroll, wxID_ANY, "");
      app->SetValue(true);
      grid->Add(app, 0, wxALIGN_CENTER);
    } else {
      grid->Add(new wxStaticText(scroll, wxID_ANY, "-"), 0, wxALIGN_CENTER);
    }
    grid->Add(download, 0, wxALIGN_CENTER);
    mvrBtns.push_back(mvr);
    appBtns.push_back(app);
    downloadBtns.push_back(download);
  }

  selectAllAppButton->Bind(wxEVT_BUTTON,
                           [&appBtns, &selectAll](wxCommandEvent &) {
                             std::vector<wxRadioButton *> existing;
                             for (wxRadioButton *btn : appBtns) {
                               if (btn)
                                 existing.push_back(btn);
                             }
                             selectAll(existing);
                           });
  selectAllMvrButton->Bind(
      wxEVT_BUTTON,
      [&mvrBtns, &selectAll](wxCommandEvent &) { selectAll(mvrBtns); });
  selectAllDownloadButton->Bind(wxEVT_BUTTON,
                                [&downloadBtns, &selectAll](wxCommandEvent &) {
                                  selectAll(downloadBtns);
                                });
  scroll->SetSizer(grid);
  const auto content = grid->GetMinSize();
  const auto area = wxGetClientDisplayRect();
  const int margin = dlg.FromDIP(28);
  scroll->SetMinSize(wxSize(std::min(content.x + margin, area.width * 4 / 5),
                            std::min(content.y + margin, area.height * 3 / 5)));
  scroll->FitInside();
  topSizer->Add(scroll, 1, wxEXPAND | wxALL, 10);
  topSizer->Add(dlg.CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0,
                wxEXPAND | wxALL, 10);
  dlg.SetSizerAndFit(topSizer);
  dlg.CentreOnScreen();

  if (dlg.ShowModal() != wxID_OK)
    return chosen;

  for (size_t i = 0; i < conflicts.size(); ++i) {
    const auto &c = conflicts[i];
    GdtfConflictSelection selection;
    if (mvrBtns[i]->GetValue()) {
      selection.choice = GdtfConflictChoice::Mvr;
    } else if (downloadBtns[i]->GetValue()) {
      selection.choice = GdtfConflictChoice::Download;
    } else if (appBtns[i] && appBtns[i]->GetValue()) {
      selection.choice = GdtfConflictChoice::App;
    } else {
      selection.choice = GdtfConflictChoice::Mvr;
    }
    chosen[c.type] = selection;
  }
  return chosen;
}

// Returns the preferred fallback GDTF path for download conflicts, prioritizing
// app fixtures over MVR fixtures.
static std::string GetDownloadFallbackPath(const GdtfConflict &conflict) {
  return !conflict.appPath.empty() ? conflict.appPath : conflict.mvrPath;
}

// Logs each structured MVR import diagnostic exactly once for discarded
// results.
void MvrImporter::LogMvrImportDiagnostics(const std::vector<MvrImportDiagnostic> &diagnostics) {
  // Keep the full log but enqueue just one console update per diagnostic code.
  std::unordered_map<std::string, size_t> counts;
  for (const auto &issue : diagnostics) ++counts[issue.code];
  for (const auto &issue : diagnostics) {
    auto &count = counts[issue.code];
    const auto suffix = count > 1 ? " (" + std::to_string(count) + " total)" : "";
    LogMessage(Logger::Level::Warn, "MVR metadata diagnostic [" + issue.code +
               "]: " + issue.message + suffix,
               count ? ConsoleOutput::GroupedDiagnostic : ConsoleOutput::LogOnly);
    count = 0;
  }
}

// Applies application conflict choices after the shared structural parse.
static void ApplyApplicationDictionaryMappings(
    MvrImportResult &result, mvr::MvrImportResourceResolver &resources,
    const mvr::MvrReadContext &readContext, const MvrImportOptions &options,
    MvrImporter::ProgressCallback progressCallback) {
  MvrScene &scene = result.scene;
  std::unordered_map<std::string, GdtfConflict> pendingGdtfConflictByType;
  for (const GdtfConflict &conflict : readContext.gdtfConflicts)
    pendingGdtfConflictByType[conflict.type] = conflict;
  auto reportProgress = [&](std::string stage, int completed = 0,
                            int total = 0) {
    if (progressCallback)
      progressCallback({std::move(stage), completed, total});
  };
  auto resolveFixtureGdtfPathForRead = [&](const std::string &spec) {
    return resources.ResolveGdtfPath(spec);
  };
  auto getFixtureMetadata =
      [&](const std::string &path) -> const mvr::ImportGdtfMetadata & {
    return resources.FixtureMetadata(path);
  };
  auto getGdtfModeChannelCountCached = [&](const std::string &path,
                                           const std::string &mode) {
    return resources.GdtfModeChannelCount(path, mode);
  };
  auto getDictionaryEntryCached = [&](const std::string &type)
      -> const std::optional<GdtfDictionary::Entry> & {
    return resources.DictionaryEntry(type);
  };
  auto resolveExistingGdtfModeCached = [&](const std::string &path,
                                           const std::string &mode,
                                           std::optional<int> count) {
    return resources.ResolveGdtfMode(path, mode, count);
  };
  auto resolvedGdtfFileExists = [&](const std::string &path) {
    return resources.GdtfFileExists(path);
  };
  // After parsing the entire scene, resolve any GDTF conflicts using the
  // dictionary only if requested. This occurs before rendering so user choices
  // are applied to the final scene data.
  if (options.applyDictionary) {
    std::unordered_map<std::string, GdtfConflict> gdtfConflictByType =
        pendingGdtfConflictByType;
    const int totalFixturesForConflictScan =
        static_cast<int>(scene.fixtures.size());
    int scannedFixturesForConflictScan = 0;
    std::unordered_set<std::string> reportedMetadataTypes;
    for (const auto &[uid, f] : scene.fixtures) {
      (void)uid;
      ++scannedFixturesForConflictScan;
      if (totalFixturesForConflictScan > 0 &&
          (scannedFixturesForConflictScan == 1 ||
           scannedFixturesForConflictScan == totalFixturesForConflictScan ||
           scannedFixturesForConflictScan % 50 == 0)) {
        reportProgress("Preparing GDTF conflict analysis...",
                       scannedFixturesForConflictScan,
                       totalFixturesForConflictScan);
      }
      if (f.typeName.empty())
        continue;
      GdtfConflict &conflict = gdtfConflictByType[f.typeName];
      conflict.type = f.typeName;
      if (conflict.mvrPath.empty())
        conflict.mvrPath = f.gdtfSpec;
      if (conflict.requestedFixtureName.empty()) {
        conflict.requestedFixtureName =
            f.requestedFixtureName.empty()
                ? mvr::gdtf_import_matching::ExtractFixtureNameFromGdtfSpec(
                      f.gdtfSpec)
                : f.requestedFixtureName;
      }
      if (conflict.fixtureName.empty())
        conflict.fixtureName = f.typeName;
      if (conflict.modeName.empty())
        conflict.modeName = f.gdtfMode;
      if ((conflict.fixtureTypeId.empty() || conflict.manufacturer.empty()) &&
          reportedMetadataTypes.insert(conflict.type).second) {
        reportProgress("Reading GDTF metadata: " + conflict.type,
                       scannedFixturesForConflictScan, totalFixturesForConflictScan);
        const auto &metadata = getFixtureMetadata(resolveFixtureGdtfPathForRead(conflict.mvrPath));
        if (conflict.fixtureTypeId.empty())
          conflict.fixtureTypeId = metadata.fixtureTypeId;
        if (conflict.manufacturer.empty())
          conflict.manufacturer = metadata.manufacturer;
      }
      if (conflict.footprint <= 0) {
        const std::string resolvedGdtfPath =
            resolveFixtureGdtfPathForRead(f.gdtfSpec);
        if (!resolvedGdtfPath.empty() && !f.gdtfMode.empty())
          conflict.footprint =
              getGdtfModeChannelCountCached(resolvedGdtfPath, f.gdtfMode);
      }

      const auto &dictEntry = getDictionaryEntryCached(f.typeName);
      if (dictEntry) {
        conflict.appPath = dictEntry->path;
        conflict.hasDictionaryEntry = true;
      }
    }

    std::vector<GdtfConflict> gdtfConflicts;
    gdtfConflicts.reserve(gdtfConflictByType.size());
    for (const auto &[typeName, conflict] : gdtfConflictByType) {
      (void)typeName;
      if (conflict.type.empty())
        continue;
      gdtfConflicts.push_back(conflict);
    }
    if (!gdtfConflicts.empty()) {
      if (options.promptConflicts) {
        reportProgress("Conflict dialog:show");
        auto choices = PromptGdtfConflicts(gdtfConflicts);
        reportProgress("Conflict dialog:hide");
        if (!choices.empty()) {
          std::unordered_map<std::string, std::string> selectedPathByType;
          std::unordered_map<std::string, std::string> selectedModeByType;
          std::unordered_map<std::string, std::string> confirmed;
          std::map<std::pair<std::string, std::string>,
                   std::pair<std::string, std::string>> perMode;
          std::unordered_map<std::string, gdtf_package::Provenance> packages;
          std::vector<GdtfConflict> downloadRequests;
          for (const auto &conflict : gdtfConflicts) {
            const auto it = choices.find(conflict.type);
            if (it == choices.end() ||
                it->second.choice == GdtfConflictChoice::App) {
              selectedPathByType[conflict.type] = conflict.appPath;
            } else if (it->second.choice == GdtfConflictChoice::Mvr) {
              selectedPathByType[conflict.type] = conflict.mvrPath;
            } else {
              downloadRequests.push_back(conflict);
              const std::string fallbackPath =
                  GetDownloadFallbackPath(conflict);
              selectedPathByType[conflict.type] = fallbackPath;
            }
          }

          if (!downloadRequests.empty()) {
            reportProgress("Conflict dialog:show");
#ifdef PERASTAGE_ENABLE_MVR_GDTF_DOWNLOAD_API
            std::vector<mvr::gdtf_patch_evidence::Entry> patch;
            for (const auto &[uuid, fixture] : scene.fixtures) {
              (void)uuid;
              const auto &addresses = fixture.dmxAddresses;
              if (!addresses || addresses->entries.empty()) {
                patch.push_back({fixture.typeName, fixture.gdtfMode, fixture.address});
                continue;
              }
              for (const auto &entry : addresses->entries) {
                const auto start = perastage::patch::DmxPrimaryProjection(entry.value);
                const bool unsupported = addresses->entries.size() > 1 || start.empty() ||
                    perastage::patch::DmxInteger(entry.breakId.value_or("0"), true) != "0";
                patch.push_back({fixture.typeName, fixture.gdtfMode, start, unsupported});
              }
            }
            // Other patched nodes occupy space even though they are not download targets.
            const auto reserveStarts = [&](const auto &nodes) {
              for (const auto &[id, node] : nodes)
                if (node.dmxAddresses)
                  for (const auto &entry : node.dmxAddresses->entries)
                    patch.push_back({{}, {}, perastage::patch::DmxPrimaryProjection(entry.value), true});
            };
            reserveStarts(scene.supports);
            reserveStarts(scene.trusses);
            const auto space = mvr::gdtf_patch_evidence::AvailableSpace(patch);
            const auto patchHints = mvr::gdtf_patch_evidence::RepeatedSpacing(patch);
            // Resolve existing resources before handing presentation to the GUI.
            for (auto &request : downloadRequests) {
              if (const auto limit = space.find(request.type); limit != space.end())
                request.patchCapacity = limit->second;
              if (const auto hint = patchHints.find(request.type); hint != patchHints.end())
                request.patchSpacingHint = hint->second;
              request.mvrPath = resources.ResolveGdtfPath(request.mvrPath);
              request.appPath = resources.ResolveGdtfPath(request.appPath);
            }
            std::unordered_map<std::string, std::vector<std::string>> importedModes;
            for (const auto &[uuid, fixture] : scene.fixtures) {
              (void)uuid;
              auto &modes = importedModes[fixture.typeName];
              if (std::find(modes.begin(), modes.end(), fixture.gdtfMode) == modes.end())
                modes.push_back(fixture.gdtfMode);
            }
            const auto resolutions = RunMvrGdtfResolution(
                wxTheApp ? wxTheApp->GetTopWindow() : nullptr, downloadRequests,
                resources.ResolveScenePath({}),
                [](std::string message) {
                  if (message.empty())
                    return;
                  std::replace(message.begin(), message.end(), '\n', ' ');
                  std::replace(message.begin(), message.end(), '\r', ' ');
                  Logger::Instance().Log(Logger::Level::Info, message);
                }, importedModes);
            for (const auto &[type, resolution] : resolutions) {
              for (const auto &choice : resolution.availableResources) {
                const auto name = resolution.packageNames.find(choice.path);
                if (name != resolution.packageNames.end())
                  packages[choice.path] = {{}, name->second, choice.revisionId.empty() ? "local" : "share",
                                           choice.revisionId};
              }
              if (resolution.status != gdtf_resolution::Status::Canceled)
                for (const auto &[name, choice] : resolution.perImportedMode)
                  perMode[{type, name}] = {choice.path, choice.mode};
              if (!resolution.applied.path.empty()) {
                selectedPathByType[type] = resolution.applied.path;
                selectedModeByType[type] = resolution.applied.mode;
                using namespace gdtf_resolution;
                if (resolution.origin == SelectionOrigin::User &&
                    (resolution.status == Status::Local || resolution.status == Status::Downloaded ||
                     resolution.status == Status::Reused || resolution.status == Status::Identical) &&
                    !resolution.applied.mode.empty() && resolution.perImportedMode.empty()) {
                  if (auto hash = FileImportUtils::ComputeFileSha256(
                          PathUtils::PathFromUtf8(resolution.applied.path)))
                    confirmed[type] = *hash;
                }
              } else {
                selectedPathByType.erase(type);
                selectedModeByType.erase(type);
              }
            }
#endif
            reportProgress("Conflict dialog:hide");
          }

          reportProgress("Applying GDTF conflict selection...");
          const int totalFixturesForConflictApply =
              static_cast<int>(scene.fixtures.size());
          int appliedFixturesForConflictApply = 0;
          for (auto &[uid, f] : scene.fixtures) {
            ++appliedFixturesForConflictApply;
            if (totalFixturesForConflictApply > 0 &&
                (appliedFixturesForConflictApply == 1 ||
                 appliedFixturesForConflictApply ==
                     totalFixturesForConflictApply ||
                 appliedFixturesForConflictApply % 50 == 0)) {
              reportProgress("Applying GDTF conflict selection...",
                             appliedFixturesForConflictApply,
                             totalFixturesForConflictApply);
            }
            auto typeKey = f.typeName;
            auto it = choices.find(typeKey);
            if (it != choices.end()) {
              const std::string resolvedGdtfPath =
                  resolveFixtureGdtfPathForRead(f.gdtfSpec);
              const int previousChannelCount =
                  (!resolvedGdtfPath.empty() && !f.gdtfMode.empty())
                      ? getGdtfModeChannelCountCached(resolvedGdtfPath,
                                                      f.gdtfMode)
                      : -1;
              const auto bindPackage = [&](const std::string &path) {
                if (const auto found = packages.find(path); found != packages.end()) {
                  f.package = found->second;
                  f.package.binding = f.gdtfSpec;
                }
              };
              if (const auto match = perMode.find({typeKey, f.gdtfMode}); match != perMode.end()) {
                const auto &[path, mode] = match->second;
                if (const auto check = fixture_network::InspectReferences(f, PathUtils::PathFromUtf8(path)); check) {
                  f.gdtfSpec = resources.MakeSceneRelative(PathUtils::PathFromUtf8(path));
                  bindPackage(path);
                  f.gdtfMode = mode;
                } else reportProgress(check.detail);
                continue;
              }
              const auto selectedPathIt = selectedPathByType.find(typeKey);
              if (selectedPathIt == selectedPathByType.end())
                continue;
              if (selectedPathIt->second.empty())
                continue;
              if (const auto check = fixture_network::InspectReferences(f,
                    PathUtils::PathFromUtf8(resolveFixtureGdtfPathForRead(selectedPathIt->second))); !check) {
                reportProgress(check.detail);
                continue;
              }
              f.gdtfSpec = selectedPathIt->second;
              f.gdtfSpec = resources.MakeSceneRelative(PathUtils::PathFromUtf8(
                  resolveFixtureGdtfPathForRead(f.gdtfSpec)));
              bindPackage(selectedPathIt->second);
              const auto selectedModeIt = selectedModeByType.find(typeKey);
              if (selectedModeIt != selectedModeByType.end()) {
                if (!selectedModeIt->second.empty())
                  f.gdtfMode = selectedModeIt->second;
                if (const auto match = confirmed.find(typeKey); match != confirmed.end()) {
                  f.confirmedProfileHash = match->second;
                  f.confirmedProfileType = typeKey;
                  f.confirmedProfileMode = f.gdtfMode;
                }
                continue;
              }
              const auto &dictEntry = getDictionaryEntryCached(typeKey);
              if (dictEntry) {
                if (f.gdtfMode.empty())
                  f.gdtfMode = dictEntry->mode;
              }
              f.gdtfMode = resolveExistingGdtfModeCached(
                  resolveFixtureGdtfPathForRead(f.gdtfSpec), f.gdtfMode,
                  previousChannelCount > 0
                      ? std::optional<int>(previousChannelCount)
                      : std::nullopt);
            }
          }
        }
      } else {
        const int totalFixturesForDictionaryApply =
            static_cast<int>(scene.fixtures.size());
        int appliedFixturesForDictionaryApply = 0;
        for (auto &[uid, f] : scene.fixtures) {
          ++appliedFixturesForDictionaryApply;
          if (totalFixturesForDictionaryApply > 0 &&
              (appliedFixturesForDictionaryApply == 1 ||
               appliedFixturesForDictionaryApply ==
                   totalFixturesForDictionaryApply ||
               appliedFixturesForDictionaryApply % 50 == 0)) {
            reportProgress("Applying dictionary GDTF mappings...",
                           appliedFixturesForDictionaryApply,
                           totalFixturesForDictionaryApply);
          }
          const auto &dictEntry = getDictionaryEntryCached(f.typeName);
          if (dictEntry && !dictEntry->path.empty()) {
            const std::string dictionaryResolvedPath =
                resolveFixtureGdtfPathForRead(dictEntry->path);
            std::error_code dictionaryPathEc;
            if (dictionaryResolvedPath.empty() ||
                !fs::exists(PathUtils::PathFromUtf8(dictionaryResolvedPath),
                            dictionaryPathEc) ||
                dictionaryPathEc) {
              LogMessage(Logger::Level::Warn,
                         "Skipping dictionary GDTF mapping for fixture '" +
                             f.instanceName +
                             "' because the mapped path is unavailable: " +
                             dictEntry->path);
              continue;
            }
            const std::string resolvedGdtfPath =
                resolveFixtureGdtfPathForRead(f.gdtfSpec);
            const int previousChannelCount =
                (!resolvedGdtfPath.empty() && !f.gdtfMode.empty())
                    ? getGdtfModeChannelCountCached(resolvedGdtfPath,
                                                    f.gdtfMode)
                    : -1;
            if (const auto check = fixture_network::InspectReferences(f,
                  PathUtils::PathFromUtf8(dictionaryResolvedPath)); !check) {
              reportProgress(check.detail);
              continue;
            }
            f.gdtfSpec = resources.MakeSceneRelative(
                PathUtils::PathFromUtf8(dictionaryResolvedPath));
            if (f.gdtfMode.empty())
              f.gdtfMode = dictEntry->mode;
            f.gdtfMode = resolveExistingGdtfModeCached(
                dictionaryResolvedPath, f.gdtfMode,
                previousChannelCount > 0
                    ? std::optional<int>(previousChannelCount)
                    : std::nullopt);
            std::string parsed =
                Trim(GetGdtfFixtureName(dictionaryResolvedPath));
            if (!parsed.empty())
              f.typeName = parsed;
          }
        }
      }
    }
  }
}

// Logs application-specific GDTF resolution results after mapping policy.
static void
LogApplicationGdtfResolutionSummary(const MvrImportResult &result,
                                    size_t originalAvailable,
                                    const MvrImportOptions &options) {
  std::unordered_set<std::string> originals, effective;
  size_t available = 0, missing = 0;
  std::vector<std::string> unresolvedExamples;
  for (const auto &[uuid, fixture] : result.scene.fixtures) {
    const auto &source = fixture.originalMvrGdtfSpec;
    if (!source.empty()) originals.insert(source);
    if (!fixture.gdtfSpec.empty()) {
      effective.insert(fixture.gdtfSpec);
      ++available;
    } else {
      ++missing;
      if (unresolvedExamples.size() < 5) unresolvedExamples.push_back(source);
    }
  }
  std::ostringstream summary;
  summary << "MVR import GDTF diagnostics: fixtures=" << result.scene.fixtures.size()
          << ", originalReferences=" << originals.size()
          << ", originalFilesAvailable=" << originalAvailable
          << ", effectiveDefinitions=" << effective.size()
          << ", resolvedFixtureGdtfs=" << available
          << ", unresolvedFixtureGdtfs=" << missing
          << ", dictionaryMapping="
          << (options.applyDictionary ? "enabled" : "disabled");
  if (!unresolvedExamples.empty()) {
    summary << ", unresolvedExamples=";
    for (std::size_t index = 0; index < unresolvedExamples.size(); ++index) {
      if (index > 0)
        summary << "; ";
      summary << unresolvedExamples[index];
    }
  }
  LogMessage(Logger::Level::Info, summary.str());
}

// Applies application-only category, mode, and default-layer enrichment.
static void
ApplyApplicationSceneEnrichment(MvrImportResult &result, bool applyDictionary,
                                mvr::MvrImportResourceResolver &resources,
                                MvrImporter::ProgressCallback progress) {
  std::unordered_map<std::string, mvr::SceneReadCachedCategory> byType;
  std::unordered_map<std::string, GdtfFixtureCategory::InferenceResult>
      byResolvedPath;
  std::unordered_map<std::string, size_t> fallbackReasons;
  std::unordered_map<std::string, size_t> fallbackCategories;
  int fallbackCount = 0;
  int completed = 0;
  const int total = static_cast<int>(result.scene.fixtures.size());
  if (progress)
    progress({"Applying fixture categories...", 0, total});
  for (auto &[uuid, fixture] : result.scene.fixtures) {
    (void)uuid;
    const std::string key =
        !fixture.typeName.empty() ? fixture.typeName : fixture.gdtfSpec;
    if (applyDictionary && fixture.category.empty() && !fixture.typeName.empty()) {
      const auto &entry = resources.DictionaryEntry(fixture.typeName);
      if (entry)
        fixture.category =
            GdtfFixtureCategory::NormalizeCategory(entry->category);
      if (!fixture.category.empty()) {
        fixture.categorySource = GdtfFixtureCategory::kManualSource;
        fixture.categorySourceReason.clear();
      }
    }
    if (fixture.category.empty() && !key.empty() && byType.contains(key)) {
      const auto &cached = byType.at(key);
      fixture.category = cached.category;
      fixture.categorySource = cached.source;
      fixture.categorySourceReason = cached.reason;
    }
    if (fixture.category.empty() && (!fixture.gdtfSpec.empty() ||
                                     !fixture.originalMvrGdtfSpec.empty())) {
      const std::string resolved = resources.ResolveGdtfPath(fixture.gdtfSpec);
      auto [it, inserted] = byResolvedPath.try_emplace(resolved);
      if (inserted) {
        if (!resolved.empty() && resources.GdtfFileExists(resolved))
          it->second = GdtfFixtureCategory::InferFromGdtf(resolved);
        else
          it->second.reason = "GDTF file is missing";
      }
      fixture.category =
          GdtfFixtureCategory::NormalizeCategory(it->second.category);
      if (fixture.category.empty())
        fixture.category = GdtfFixtureCategory::kUnknown;
      fixture.categorySource = GdtfFixtureCategory::kAutoFallbackSource;
      fixture.categorySourceReason = it->second.reason;
      ++fallbackCount;
      ++fallbackReasons[it->second.reason.empty() ? "unknown"
                                                  : it->second.reason];
      ++fallbackCategories[fixture.category];
      LogMessage(Logger::Level::Debug,
                 "Auto category fallback: " + fixture.instanceName + " -> " +
                     fixture.category + " [" + it->second.reason + "]");
    }
    if (!fixture.category.empty() && !key.empty())
      byType[key] = {
          fixture.category,
          fixture.categorySource.empty() ? GdtfFixtureCategory::kManualSource
                                         : fixture.categorySource,
          fixture.categorySourceReason.empty() ? "cached"
                                               : fixture.categorySourceReason};
    ++completed;
    if (progress && (completed == total || completed % 10 == 0))
      progress({"Applying fixture categories...", completed, total});
  }
  LogMessage(
      Logger::Level::Info,
      "Auto category fallback applied to " + std::to_string(fallbackCount) +
          " fixtures; reasons: " + JoinMatrixContextCounts(fallbackReasons) +
          "; categories: " + JoinMatrixContextCounts(fallbackCategories));
  if (progress)
    progress({"Building fixtures, trusses, and objects...", 0, 0});
  completed = 0;
  if (progress)
    progress({"Resolving GDTF modes...", 0, total});
  for (auto &[uuid, fixture] : result.scene.fixtures) {
    (void)uuid;
    if (!fixture.gdtfSpec.empty()) {
      const std::string resolved = resources.ResolveGdtfPath(fixture.gdtfSpec);
      const int channelCount =
          (!resolved.empty() && !fixture.gdtfMode.empty())
              ? resources.GdtfModeChannelCount(resolved, fixture.gdtfMode)
              : -1;
      fixture.gdtfMode = resources.ResolveGdtfMode(
          resolved, fixture.gdtfMode,
          channelCount > 0 ? std::optional<int>(channelCount) : std::nullopt);
    }
    ++completed;
    if (progress && (completed == total || completed % 50 == 0))
      progress({"Resolving GDTF modes...", completed, total});
  }
  layerdomain::EnsureDefaultLayer(result.scene);
  layerdomain::MigrateLayerMembership(result.scene);

}

// Persists manually authored fixture categories after an application import.
static void PersistManualFixtureCategories(const MvrImportResult &result) {
  std::unordered_map<std::string, std::string> updates;
  for (const auto &[uuid, fixture] : result.scene.fixtures) {
    (void)uuid;
    if (!fixture.typeName.empty() && !fixture.category.empty() &&
        fixture.categorySource == GdtfFixtureCategory::kManualSource)
      updates[fixture.typeName] = fixture.category;
  }
  GdtfDictionary::UpdateCategoriesBulk(updates);
}

// Imports an MVR file into the global application scene.
bool MvrImporter::ImportFromFile(const std::string &filePath,
                                 bool promptConflicts, bool applyDictionary,
                                 ProgressCallback progressCallback) {
  MvrImportResult importResult;
  const bool imported =
      ImportFromFile(filePath, importResult, MvrImportMode::ReplaceProject,
                     promptConflicts, applyDictionary, progressCallback);
  LogMvrImportDiagnostics(importResult.diagnostics);
  return imported;
}

// Imports an MVR file into an import result and optionally replaces the global
// project.
bool MvrImporter::ImportFromFile(const std::string &filePath,
                                 MvrImportResult &importResult,
                                 MvrImportMode mode, bool promptConflicts,
                                 bool applyDictionary,
                                 ProgressCallback progressCallback) {
  MvrImportOptions options;
  options.promptConflicts = promptConflicts;
  options.applyDictionary = applyDictionary;
  return ImportFromFile(filePath, importResult, mode, options,
                        progressCallback);
}

// Imports an MVR file into an import result using explicit import behavior
// options.
bool MvrImporter::ImportFromFile(const std::string &filePath,
                                 MvrImportResult &importResult,
                                 MvrImportMode mode,
                                 const MvrImportOptions &options,
                                 ProgressCallback progressCallback) {
  const bool imported = ImportFromFileIntoResult(filePath, importResult,
                                                 options, progressCallback);
  if (imported && mode == MvrImportMode::ReplaceProject) {
    mvr::MvrImportProjectApplication application(ConfigManager::Get());
    application.Apply(importResult);
  }
  return imported;
}

// Imports an MVR file into the provided scene without resetting global
// configuration.
bool MvrImporter::ImportSceneFromFile(const std::string &filePath,
                                      MvrScene &targetScene,
                                      bool promptConflicts,
                                      bool applyDictionary,
                                      ProgressCallback progressCallback) {
  MvrImportOptions options;
  options.promptConflicts = promptConflicts;
  options.applyDictionary = applyDictionary;
  return ImportSceneFromFile(filePath, targetScene, options, progressCallback);
}

// Imports an MVR file into the provided scene using explicit import behavior
// options.
bool MvrImporter::ImportSceneFromFile(const std::string &filePath,
                                      MvrScene &targetScene,
                                      const MvrImportOptions &options,
                                      ProgressCallback progressCallback) {
  MvrImportResult importResult;
  const bool imported =
      ImportFromFile(filePath, importResult, MvrImportMode::ParseOnly, options,
                     progressCallback);
  LogMvrImportDiagnostics(importResult.diagnostics);
  if (!imported)
    return false;

  targetScene = std::move(importResult.scene);
  return true;
}

// Extracts an MVR package and parses its scene data into an import result
// payload.
bool MvrImporter::ImportFromFileIntoResult(const std::string &filePath,
                                           MvrImportResult &importResult,
                                           const MvrImportOptions &options,
                                           ProgressCallback progressCallback) {
  auto reportProgress = [&](std::string stage, int completed = 0,
                            int total = 0) {
    if (!progressCallback)
      return;
    progressCallback(ProgressState{std::move(stage), completed, total});
  };

  pathRemap.clear();
  importResult = MvrImportResult{};
  // Treat the incoming path as UTF-8 to preserve any non-ASCII characters
  fs::path path = PathUtils::PathFromUtf8(filePath);

  std::string ext = path.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return std::tolower(c); });

  reportProgress("Preparing import...");

  // macOS Finder can treat .mvr ZIP archives as packages, and in that case
  // std::filesystem::exists() may report false for a valid double-click path.
  // Keep the strict filesystem check on Windows, but on macOS fall back to
  // wxFileName::FileExists() before aborting so Finder-opened MVR imports work.
  std::error_code importExistsEc;
#if defined(__WXMSW__)
  if (!fs::exists(path, importExistsEc) || importExistsEc) {
    LogMessage("MVR file does not exist: " + filePath);
    return false;
  }
#elif defined(__WXOSX__) || defined(__APPLE__)
  if (!fs::exists(path, importExistsEc) || importExistsEc) {
    wxFileName finderPath(wxString::FromUTF8(filePath));
    wxFileInputStream stream(finderPath.GetFullPath());
    if (!finderPath.FileExists() && !stream.IsOk()) {
      LogMessage("MVR file does not exist: " + filePath);
      return false;
    }
  }
#else
  if (!fs::exists(path, importExistsEc) || importExistsEc) {
    LogMessage("MVR file does not exist: " + filePath);
    return false;
  }
#endif
  if (ext != ".mvr") {
    LogMessage("MVR file has invalid extension: " + ext);
    return false;
  }

  wxFileInputStream input(wxString::FromUTF8(filePath.c_str()));
  if (!input.IsOk()) {
    LogMessage("Failed to open MVR file.");
    return false;
  }
  return ImportFromStreamIntoResult(input, importResult, options,
                                    progressCallback);
}

// Imports an MVR byte payload without a project-level temporary archive.
bool MvrImporter::ImportFromBuffer(const std::vector<std::uint8_t> &bytes,
                                   MvrImportResult &importResult,
                                   MvrImportMode mode,
                                   const MvrImportOptions &options,
                                   ProgressCallback progressCallback) {
  if (bytes.empty())
    return false;
  wxMemoryInputStream input(bytes.data(), bytes.size());
  const bool imported = ImportFromStreamIntoResult(input, importResult, options,
                                                   progressCallback);
  if (imported && mode == MvrImportMode::ReplaceProject) {
    mvr::MvrImportProjectApplication application(ConfigManager::Get());
    application.Apply(importResult);
  }
  return imported;
}

// Extracts and parses an MVR archive from an already-open stream.
bool MvrImporter::ImportFromStreamIntoResult(
    wxInputStream &input, MvrImportResult &importResult,
    const MvrImportOptions &options, ProgressCallback progressCallback) {
  auto reportProgress = [&](std::string stage, int completed = 0,
                            int total = 0) {
    if (progressCallback)
      progressCallback(ProgressState{std::move(stage), completed, total});
  };
  pathRemap.clear();
  importResult = MvrImportResult{};
  reportProgress("Extracting package resources...");

  std::optional<mvr::ImportPackage> package =
      mvr::AcquireImportPackage(input, importResult.diagnostics);
  if (!package)
    return false;

  pathRemap = package->pathRemap;
  reportProgress("Parsing scene data...");
  mvr::MvrImportResourceResolver resources(
      package->rootPath,
      [&](const std::string &path) { return RemapArchivePathIfNeeded(path); });
  mvr::MvrReadEnvironment environment =
      mvr::MakeApplicationReadEnvironment(resources);
  mvr::MvrReadContext readContext;
  auto readProgress = [&](std::string stage, int completed, int total) {
    reportProgress(std::move(stage), completed, total);
  };
  const bool parsed = mvr::ReadAcquiredMvrPackage(
      *package, importResult, options, &environment, &readContext, readProgress,
      [](mvr::MvrReadLogLevel level, const std::string &message) {
        const Logger::Level mapped =
            level == mvr::MvrReadLogLevel::Error     ? Logger::Level::Error
            : level == mvr::MvrReadLogLevel::Warning ? Logger::Level::Warn
            : level == mvr::MvrReadLogLevel::Debug   ? Logger::Level::Debug
                                                     : Logger::Level::Info;
        LogMessage(mapped, message);
      });
  if (!parsed)
    return false;
  // Snapshot only scene-owned bindings before applying external selections.
  std::unordered_map<std::string, std::pair<std::string, std::string>> originals;
  std::unordered_map<std::string, bool> available;
  for (const auto &[id, fixture] : importResult.scene.fixtures) {
    if (fixture.gdtfSpec.empty()) continue;
    auto [entry, first] = available.try_emplace(fixture.gdtfSpec);
    if (first)
      entry->second = resources.FixtureMetadata(
          resources.ResolveGdtfPath(fixture.gdtfSpec)).hasProperties;
    if (entry->second)
      originals.emplace(id, std::make_pair(fixture.gdtfSpec, fixture.gdtfMode));
  }
  const auto originalAvailable = std::count_if(available.begin(), available.end(),
      [](const auto &entry) { return entry.second; });
  ApplyApplicationDictionaryMappings(importResult, resources, readContext,
                                     options, progressCallback);
  std::string retentionDiagnostic;
  if (!resources.RetainSceneGdtfs(importResult.scene, retentionDiagnostic)) {
    LogMessage(Logger::Level::Error, retentionDiagnostic);
    reportProgress(retentionDiagnostic);
    return false;
  }
  if (!retentionDiagnostic.empty()) {
    for (const auto &[id, binding] : originals) {
      auto &fixture = importResult.scene.fixtures.at(id);
      if (!fixture.gdtfSpec.empty()) continue;
      const auto &path = resources.ResolveGdtfPath(binding.first);
      const auto &modes = resources.GdtfModes(path);
      if (resources.GdtfFileExists(path) &&
          std::count(modes.begin(), modes.end(), binding.second) == 1) {
        fixture.gdtfSpec = binding.first;
        fixture.gdtfMode = binding.second;
        retentionDiagnostic += "Restored original binding for " + id + "\n";
      }
    }
    importResult.diagnostics.push_back({"gdtf_retention_failed", retentionDiagnostic});
  }
  ApplyApplicationSceneEnrichment(importResult, options.applyDictionary, resources, progressCallback);
  LogApplicationGdtfResolutionSummary(importResult, originalAvailable, options);
  PersistManualFixtureCategories(importResult);

  importResult.scene.runtimeResourceLeases.push_back(
      package->workspace.TransferToSceneLease());

  return true;
}

// Normalizes an MVR archive path so extracted resources can be found reliably.
std::string
MvrImporter::NormalizeArchivePath(const std::string &archivePath) const {
  return mvr::NormalizeImportArchivePath(archivePath);
}

// Returns a remapped extraction path for long archive entries when one exists.
std::string
MvrImporter::RemapArchivePathIfNeeded(const std::string &archivePath) const {
  const std::string normalized = NormalizeArchivePath(archivePath);
  auto it = pathRemap.find(normalized);
  if (it != pathRemap.end())
    return it->second;
  return archivePath;
}

// Imports an MVR file and migrates labels after replacing the active project
// scene.
bool MvrImporter::ImportAndRegister(const std::string &filePath,
                                    bool promptConflicts, bool applyDictionary,
                                    ProgressCallback progressCallback) {
  MvrImportOptions options;
  options.promptConflicts = promptConflicts;
  options.applyDictionary = applyDictionary;
  return ImportAndRegister(filePath, options, progressCallback);
}

// Imports and registers in-memory MVR bytes with explicit project options.
bool MvrImporter::ImportAndRegisterFromBuffer(
    const std::vector<std::uint8_t> &bytes, const MvrImportOptions &options,
    ProgressCallback progressCallback) {
  MvrImporter importer;
  MvrImportResult importResult;
  const bool imported = importer.ImportFromBuffer(bytes, importResult,
                                                  MvrImportMode::ReplaceProject,
                                                  options, progressCallback);
  LogMvrImportDiagnostics(importResult.diagnostics);
  if (!imported)
    return false;
  return true;
}

// Imports and registers an MVR file with explicit import behavior options.
bool MvrImporter::ImportAndRegister(const std::string &filePath,
                                    const MvrImportOptions &options,
                                    ProgressCallback progressCallback) {
  MvrImporter importer;
  MvrImportResult importResult;
  const bool imported = importer.ImportFromFile(filePath, importResult,
                                                MvrImportMode::ReplaceProject,
                                                options, progressCallback);
  LogMvrImportDiagnostics(importResult.diagnostics);
  if (!imported)
    return false;

  return true;
}
