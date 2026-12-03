#include "scene_navigator_actions.h"
#include "tools/fixture_category_assignment_tool.h"
#include "filesystem_path_utils.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <wx/msgdlg.h>

#include "configmanager.h"
#include "fixture.h"
#include "gdtf_fixture_category.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "guiconfigservices.h"
#include "mainwindow.h"

namespace tools {

namespace {

std::string ToLowerCopy(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool ContainsToken(const std::string &text, const char *needle) {
  return text.find(needle) != std::string::npos;
}

std::string ResolveFixtureGdtfPath(const std::string &basePath,
                                   const std::string &gdtfSpec) {
  if (gdtfSpec.empty())
    return {};

  const std::filesystem::path specPath = PathUtils::PathFromUtf8(gdtfSpec);
  if (specPath.is_absolute() && std::filesystem::exists(specPath))
    return specPath.string();

  if (!basePath.empty()) {
    const std::filesystem::path joined = PathUtils::PathFromUtf8(basePath) / specPath;
    if (std::filesystem::exists(joined))
      return joined.string();
  }

  if (std::filesystem::exists(specPath))
    return specPath.string();

  return {};
}

bool LooksLikeWashFromChannels(const std::string &gdtfPath,
                               const std::string &modeName) {
  struct ModeSignals {
    bool hasChannels = false;
    bool looksWash = false;
  };
  const auto evaluateMode = [&](const std::string &mode) -> ModeSignals {
    const std::vector<GdtfChannelInfo> channels = GetGdtfModeChannels(gdtfPath, mode);
    bool hasPan = false;
    bool hasTilt = false;
    bool hasGobo = false;
    bool hasAnyChannel = !channels.empty();
    for (const GdtfChannelInfo &channel : channels) {
      const std::string functionLower = ToLowerCopy(channel.function);
      if (ContainsToken(functionLower, "pan"))
        hasPan = true;
      if (ContainsToken(functionLower, "tilt"))
        hasTilt = true;
      if (ContainsToken(functionLower, "gobo"))
        hasGobo = true;
    }
    return {hasAnyChannel, hasPan && hasTilt && !hasGobo};
  };

  if (!modeName.empty()) {
    const ModeSignals selectedMode = evaluateMode(modeName);
    if (selectedMode.hasChannels)
      return selectedMode.looksWash;
  }

  for (const std::string &mode : GetGdtfModes(gdtfPath)) {
    if (evaluateMode(mode).looksWash)
      return true;
  }
  return false;
}

} // namespace

void RunFixtureCategoryAssignment(MainWindow &window) {
  ConfigManager &cfg = GetDefaultGuiConfigServices().LegacyConfigManager();
  const std::vector<std::string> selectedUuids = cfg.GetSelectedFixtures();
  if (selectedUuids.empty()) {
    wxMessageBox(_("Select at least one fixture first."),
                 _("Auto-assign fixture categories"), wxOK | wxICON_INFORMATION,
                 &window);
    return;
  }

  auto &scene = cfg.GetScene();
  struct CategoryEdit {
    std::string category;
    std::string reason;
  };
  using namespace perastage::scene_identity;
  std::vector<ObjectReference> targets;
  std::vector<CategoryEdit> edits;
  std::size_t unknownCount = 0;
  for (const std::string &uuid : selectedUuids) {
    auto it = scene.fixtures.find(uuid);
    if (it == scene.fixtures.end())
      continue;

    const Fixture &fixture = it->second;
    const std::string preferredName =
        fixture.typeName.empty() ? fixture.instanceName : fixture.typeName;
    auto inferred = GdtfFixtureCategory::InferFromName(preferredName);

    const std::string resolvedGdtfPath =
        ResolveFixtureGdtfPath(scene.basePath, fixture.gdtfSpec);
    const bool washFromChannels = !resolvedGdtfPath.empty() &&
                                  LooksLikeWashFromChannels(resolvedGdtfPath,
                                                            fixture.gdtfMode);
    if (inferred.category == GdtfFixtureCategory::kUnknown &&
        !resolvedGdtfPath.empty()) {
      inferred = GdtfFixtureCategory::InferFromGdtf(resolvedGdtfPath);
    }

    if (washFromChannels &&
        (inferred.category == GdtfFixtureCategory::kUnknown ||
         inferred.category == GdtfFixtureCategory::kHybrid)) {
      inferred = {GdtfFixtureCategory::kWash,
                  inferred.category == GdtfFixtureCategory::kHybrid
                      ? "channel hints override hybrid: pan+tilt without gobo"
                      : "channel hints: pan+tilt without gobo"};
    }

    std::string inferredCategory =
        GdtfFixtureCategory::NormalizeCategory(inferred.category);
    if (inferredCategory.empty())
      inferredCategory = GdtfFixtureCategory::kUnknown;
    if (inferredCategory == GdtfFixtureCategory::kUnknown)
      ++unknownCount;

    if (fixture.category == inferredCategory &&
        fixture.categorySource == GdtfFixtureCategory::kAutoFallbackSource) {
      continue;
    }

    targets.push_back({ObjectKind::Fixture, uuid});
    edits.push_back({std::move(inferredCategory), std::move(inferred.reason)});
  }

  if (edits.empty()) {
    wxMessageBox(_("Selected fixtures are already up to date."),
                 _("Auto-assign fixture categories"), wxOK | wxICON_INFORMATION,
                 &window);
    return;
  }

  if (!gui::organization::CheckTargetsEditable(window, cfg, targets, false))
    return;
  cfg.PushUndoState("auto assign fixture categories");
  for (std::size_t i = 0; i < targets.size(); ++i) {
    auto &fixture = scene.fixtures.at(targets[i].uuid);
    fixture.category = std::move(edits[i].category);
    fixture.categorySource = GdtfFixtureCategory::kAutoFallbackSource;
    fixture.categorySourceReason = std::move(edits[i].reason);
  }

  window.RefreshAfterToolSceneUpdate();

  wxMessageBox(wxString::Format(
                   _("Auto-assigned categories to %zu fixture(s). Unknown: %zu."),
                   edits.size(), unknownCount),
               _("Auto-assign fixture categories"), wxOK | wxICON_INFORMATION,
               &window);
}

} // namespace tools
