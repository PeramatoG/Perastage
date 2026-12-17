#include "scene_navigator_actions.h"
#include "mainwindow.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

#include <wx/choicdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/msgdlg.h>

#include "configmanager.h"
#include "fixture.h"
#include "fixture_network_reference.h"
#include "fixture_patch_service.h"
#include "fixtures/fixture_gdtf_resolution.h"
#include "gdtf/fixture_replacement_choices.h"
#include "gdtf/gdtf_mode_channel_browser.h"
#include "gdtf_resolution_resources.h"
#include "filesystem_path_utils.h"
#include "fixturetablepanel.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "gdtf_archive_reader.h"
#include "gdtf_description_reader.h"
#include "guiconfigservices.h"
#include "projectutils.h"

namespace {

// Normalizes a GDTF path into a comparable lowercase filename token.
std::string BuildGdtfFileKey(const std::string &gdtfSpec) {
  if (gdtfSpec.empty())
    return {};
  std::string key = PathUtils::PathToUtf8(PathUtils::PathFromUtf8(gdtfSpec).filename());
  std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return key;
}

// Generates a random color in #RRGGBB format for assigning new fixture groups.
std::string GenerateAutoColor() {
  static std::mt19937 rng(std::random_device{}());
  std::uniform_int_distribution<int> dist(0, 255);
  return wxString::Format("#%02X%02X%02X", dist(rng), dist(rng), dist(rng))
      .ToStdString();
}

// Resolves the replacement color by reusing existing fixture-file color or
// creating a new group color.
std::string ResolveReplacementColor(
    const MvrScene &scene, const std::vector<std::string> &selectedUuids,
    const std::string &replacementSpec, const std::string &fallbackColor) {
  const std::string replacementKey = BuildGdtfFileKey(replacementSpec);
  if (replacementKey.empty())
    return fallbackColor.empty() ? GenerateAutoColor() : fallbackColor;

  std::unordered_set<std::string> selectedSet(selectedUuids.begin(),
                                              selectedUuids.end());
  for (const auto &[uuid, fixture] : scene.fixtures) {
    if (selectedSet.find(uuid) != selectedSet.end())
      continue;
    if (BuildGdtfFileKey(fixture.gdtfSpec) != replacementKey)
      continue;
    if (!fixture.visualColorHex.empty())
      return fixture.visualColorHex;
  }

  if (!fallbackColor.empty())
    return fallbackColor;
  return GenerateAutoColor();
}

// Extracts the list of selected fixture UUIDs that still exist in the current
// scene.
std::vector<std::string> GetSelectedExistingFixtureUuids(ConfigManager &cfg) {
  const auto &scene = cfg.GetScene();
  std::vector<std::string> selected;
  for (const std::string &uuid : cfg.GetSelectedFixtures()) {
    if (scene.fixtures.find(uuid) != scene.fixtures.end())
      selected.push_back(uuid);
  }
  return selected;
}

// Prompts the user to select a fixture mode when multiple modes exist.
std::optional<std::string> ChooseFixtureMode(wxWindow *parent,
                                             const std::vector<std::string> &modes,
                                             const std::string &preferred) {
  if (modes.size() == 1)
    return modes.front();

  wxArrayString choices;
  int initialSelection = wxNOT_FOUND;
  for (size_t i = 0; i < modes.size(); ++i) {
    choices.push_back(wxString::FromUTF8(modes[i]));
    if (modes[i] == preferred)
      initialSelection = static_cast<int>(i);
  }

  wxSingleChoiceDialog dlg(parent, _("Select fixture mode"), _("Fixture mode"),
                           choices);
  if (initialSelection != wxNOT_FOUND)
    dlg.SetSelection(initialSelection);
  if (dlg.ShowModal() != wxID_OK)
    return std::nullopt;
  return std::string(dlg.GetStringSelection().ToUTF8());
}

std::string ValidateReplacementPatch(
    const Fixture &candidate, const gdtf::GdtfDmxModeNode &mode,
    const std::optional<fixture_network::WireNames> &wireNames) {
  using namespace perastage::patch;
  const auto network = fixture_network::CheckReferences(candidate, wireNames);
  if (!network)
    return network.detail;
  const auto patch = ResolveFixturePatch(candidate);
  if (!patch)
    return patch.detail;
  if (!patch.addresses)
    return {};
  for (const auto &entry : patch.addresses->entries) {
    const auto key = DmxInteger(entry.breakId.value_or("0"), false);
    int index = -1;
    if (key) {
      const auto number = std::from_chars(key->data(), key->data() + key->size(), index);
      if (number.ec != std::errc{})
        index = -1;
    }
    const auto footprint = index < 0 || index == std::numeric_limits<int>::max()
        ? mode.footprintsByBreak.end() : mode.footprintsByBreak.find(index + 1);
    // Primary addresses may represent planning for a zero-channel fixture.
    if (index != 0 && footprint == mode.footprintsByBreak.end())
      return "DMX break " + entry.breakId.value_or("0") +
             " does not exist in mode " + candidate.gdtfMode;
    if (footprint != mode.footprintsByBreak.end()) {
      // Computing a channel does not require the universe to fit in the
      // legacy editable integer range.
      const auto value = TrimDmx(entry.value);
      const auto dot = value.find('.');
      const auto digits = DmxInteger(dot == std::string_view::npos
                                        ? value : value.substr(dot + 1), false);
      if (!digits)
        return "Invalid DMX address: " + entry.value;
      int channel = 0;
      for (const char digit : *digits)
        channel = (channel * 10 + digit - '0') % 512;
      if (channel == 0)
        channel = 512;
      if (footprint->second > 513 - channel)
        return "DMX address " + entry.value + " exceeds the universe in mode " +
               candidate.gdtfMode;
    }
  }
  return {};
}

} // namespace

// Replaces selected fixtures with a fixture chosen from scene, dictionary, or
// file source.
void MainWindow::OnReplaceSelectedFixtures(wxCommandEvent &WXUNUSED(event)) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  auto selectedUuids = GetSelectedExistingFixtureUuids(cfg);
  if (selectedUuids.empty()) {
    wxMessageBox(_("Select at least one fixture before running Replace Fixtures."),
                 _("Replace Fixtures"), wxOK | wxICON_INFORMATION, this);
    return;
  }
  using namespace perastage::scene_identity;
  std::vector<ObjectReference> targets;
  targets.reserve(selectedUuids.size());
  for (const auto &uuid : selectedUuids)
    targets.push_back({ObjectKind::Fixture, uuid});
  if (!gui::organization::CheckTargetsEditable(*this, cfg, targets, false))
    return;

  const auto epoch = cfg.GetSceneEpoch();
  const auto revision = cfg.GetRenderRevision();
  const auto selectionRevision = cfg.GetSelectionRevision();
  wxArrayString sourceChoices;
  sourceChoices.push_back(_("Fixture from scene"));
  sourceChoices.push_back(_("Fixture from dictionary"));
  sourceChoices.push_back(_("GDTF file"));
  wxSingleChoiceDialog sourceDlg(
      this,
      _("Choose the source for the replacement fixture:"), _("Replace Fixtures"),
      sourceChoices);
  if (sourceDlg.ShowModal() != wxID_OK)
    return;

  fixture_replacement::Choice replacement;
  std::string fallbackColor;
  const int sourceSelection = sourceDlg.GetSelection();

  if (sourceSelection == 0) {
    const auto &scene = cfg.GetScene();
    const auto sceneOptions = fixture_replacement::CollectChoices(scene, [&](const Fixture &fixture) {
      gui::fixtures::FixtureGdtfResolution resolution;
      std::string error;
      if (!gui::fixtures::ResolveFixtureGdtfDeterministic(
              fixture, scene, resolution, error, "Replace Fixtures"))
        return std::pair{"unresolved:" + fixture.gdtfSpec, std::string{}};
      return std::pair{PathUtils::BuildFilesystemIdentityKey(resolution.selectedPath),
                       resolution.selectedPath};
    });
    if (sceneOptions.empty()) {
      wxMessageBox(_("There are no fixtures with GDTF data in the scene."),
                   _("Replace Fixtures"), wxOK | wxICON_WARNING, this);
      return;
    }
    wxArrayString choices;
    for (const auto &choice : sceneOptions) {
      const wxString mode = choice.mode.empty() ? _("(no mode)") : wxString::FromUTF8(choice.mode);
      choices.push_back(wxString::Format(_("%s | %s | %s"),
          wxString::FromUTF8(choice.typeName), mode, wxString::FromUTF8(choice.reference)));
    }
    wxSingleChoiceDialog pickDlg(
        this, _("Choose a fixture from the scene:"), _("Replace Fixtures"), choices);
    if (pickDlg.ShowModal() != wxID_OK || pickDlg.GetSelection() == wxNOT_FOUND)
      return;
    replacement = sceneOptions.at(static_cast<size_t>(pickDlg.GetSelection()));
  } else if (sourceSelection == 1) {
    auto dict = GdtfDictionary::Load();
    if (!dict || dict->empty()) {
      wxMessageBox(_("The fixture dictionary is empty."), _("Replace Fixtures"),
                   wxOK | wxICON_WARNING, this);
      return;
    }
    wxArrayString choices;
    std::vector<std::pair<std::string, GdtfDictionary::Entry>> entries;
    for (const auto &[typeName, entry] : *dict) {
      if (entry.path.empty())
        continue;
      choices.push_back(wxString::FromUTF8(typeName));
      entries.emplace_back(typeName, entry);
    }
    if (entries.empty()) {
      wxMessageBox(_("No dictionary entries contain a GDTF path."),
                   _("Replace Fixtures"), wxOK | wxICON_WARNING, this);
      return;
    }
    wxSingleChoiceDialog pickDlg(this, _("Choose a fixture from the dictionary:"),
                                 _("Replace Fixtures"), choices);
    if (pickDlg.ShowModal() != wxID_OK)
      return;
    const int idx = pickDlg.GetSelection();
    if (idx < 0 || idx >= static_cast<int>(entries.size()))
      return;
    replacement.typeName = entries[static_cast<size_t>(idx)].first;
    replacement.reference = entries[static_cast<size_t>(idx)].second.path;
    replacement.mode = entries[static_cast<size_t>(idx)].second.mode;
    fallbackColor =
        entries[static_cast<size_t>(idx)].second.visualColorHex;
  } else {
    wxString fixDir =
        wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("fixtures"));
    wxFileDialog fdlg(this, _("Select GDTF file"), fixDir, wxEmptyString, "*.gdtf",
                      wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fdlg.ShowModal() != wxID_OK)
      return;
    replacement.reference = std::string(fdlg.GetPath().ToUTF8());
    replacement.typeName = GetGdtfFixtureName(replacement.reference);
    if (replacement.typeName.empty()) {
      wxFileName fn(fdlg.GetPath());
      replacement.typeName = std::string(fn.GetName().ToUTF8());
    }
  }

  if (replacement.reference.empty()) {
    wxMessageBox(_("Invalid replacement fixture selection."), _("Replace Fixtures"),
                 wxOK | wxICON_ERROR, this);
    return;
  }

  if (replacement.physicalPath.empty()) {
    Fixture definition;
    definition.gdtfSpec = replacement.reference;
    gui::fixtures::FixtureGdtfResolution resolution;
    std::string error;
    if (gui::fixtures::ResolveFixtureGdtfDeterministic(
            definition, cfg.GetScene(), resolution, error, "Replace Fixtures"))
      replacement.physicalPath = std::move(resolution.selectedPath);
  }

  const auto physicalPath = PathUtils::PathFromUtf8(replacement.physicalPath);
  const auto archive = gdtf::ReadGdtfArchive(physicalPath);
  const auto description = gdtf::ReadGdtfDescription(archive.descriptionXml);
  if (!archive.Success() || description.dmxModeNames.empty()) {
    wxMessageBox(wxString::Format(
                     _("Could not read fixture modes from the selected GDTF.\n\n%s"),
                     wxString::FromUTF8(replacement.reference)),
                 _("Replace Fixtures"), wxOK | wxICON_ERROR, this);
    return;
  }
  const auto selectedMode = ChooseFixtureMode(this, description.dmxModeNames, replacement.mode);
  if (!selectedMode || cfg.GetSceneEpoch() != epoch ||
      cfg.GetRenderRevision() != revision || cfg.GetSelectionRevision() != selectionRevision ||
      !gui::organization::CheckTargetsEditable(*this, cfg, targets, false))
    return;
  const auto channelDocument = gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml);
  const auto *mode = channelDocument.FindMode(*selectedMode);
  if (!mode || std::ranges::count(description.dmxModeNames, *selectedMode) != 1) {
    wxMessageBox(_("The selected GDTF mode is ambiguous or invalid."),
                 _("Replace Fixtures"), wxOK | wxICON_ERROR, this);
    return;
  }

  auto &scene = cfg.GetScene();
  const auto base = PathUtils::PathFromUtf8(scene.basePath);
  std::string reference = PathUtils::PathToUtf8(physicalPath);
  const auto useProjectReference = [&](const std::filesystem::path &path) {
    const std::string relative = PathUtils::PortablePathToUtf8(path.lexically_relative(base));
    if (!base.empty() && !PathUtils::ResolveSceneResourcePath(relative, base).empty()) {
      reference = relative;
      return true;
    }
    return false;
  };
  const bool inProject = useProjectReference(physicalPath);
  const auto wireNames = fixture_network::ReadWireNames(physicalPath);
  const std::string replacementColor = ResolveReplacementColor(
      scene, selectedUuids, reference,
      fallbackColor.empty() ? description.modelColorHex : fallbackColor);
  std::vector<std::pair<std::string, Fixture>> candidates;
  candidates.reserve(selectedUuids.size());
  for (const auto &uuid : selectedUuids) {
    const auto found = scene.fixtures.find(uuid);
    if (found == scene.fixtures.end())
      return;
    Fixture candidate = found->second;
    candidate.typeName = description.fixtureTypeName.empty() ? replacement.typeName
                                                             : description.fixtureTypeName;
    candidate.gdtfSpec = reference;
    if (!candidate.package.Matches(reference))
      candidate.package = {reference, PathUtils::PathToUtf8(physicalPath.filename()), "local", {}};
    if (candidate.originalMvrGdtfSpec.empty())
      candidate.originalMvrGdtfSpec = reference;
    candidate.gdtfMode = *selectedMode;
    candidate.weightKg = description.weightKg;
    candidate.SetSourcePlanningPower(description.electricalPower.planningW);
    candidate.physicalPropertiesSource = candidate.planningPowerOverrideW
        ? FixturePhysicalPropertiesSource::Manual : FixturePhysicalPropertiesSource::Gdtf;
    candidate.physicalPropertiesDirty = candidate.planningPowerOverrideW.has_value();
    candidate.automaticVisualColorHex = replacementColor;
    const auto error = ValidateReplacementPatch(candidate, *mode, wireNames);
    if (!error.empty()) {
      wxMessageBox(wxString::Format(
                       _("The existing fixture patch is incompatible with the selected GDTF.\n\n%s"),
                       wxString::FromUTF8(error)),
                   _("Replace Fixtures"), wxOK | wxICON_ERROR, this);
      return;
    }
    candidates.emplace_back(uuid, std::move(candidate));
  }
  if (!inProject && !base.empty()) {
    std::string error;
    const auto imported = gdtf_resolution::CopyIntoScene(physicalPath, base, error);
    if (imported.empty() || !useProjectReference(imported)) {
      wxMessageBox(wxString::Format(
                       _("The replacement GDTF could not be copied into the project.\n\n%s"),
                       wxString::FromUTF8(error)),
                   _("Replace Fixtures"), wxOK | wxICON_ERROR, this);
      return;
    }
  }

  cfg.PushUndoState("replace selected fixtures");
  for (auto &[uuid, candidate] : candidates) {
    candidate.gdtfSpec = reference;
    candidate.package.binding = reference;
    scene.fixtures.at(uuid) = std::move(candidate);
  }

  // Restores the fixture selection so replacement keeps internal UUID targeting
  // stable.
  cfg.SetSelectedFixtures(selectedUuids);
  if (fixturePanel)
    fixturePanel->SelectByUuid(selectedUuids, false);

  RefreshAfterSceneChange();
}
