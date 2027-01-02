/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/break_editor.h"
#include "filesystem_path_utils.h"
#include "fixture_patch_workflow.h"
#include "configmanager.h"
#include "fixtures/fixture_gdtf_resolution.h"
#include "gdtf_archive_reader.h"
#include <wx/wx.h>

namespace gui::patching {
using namespace dmx_patch;
namespace {
struct Profile {
  std::filesystem::file_time_type modified;
  std::uintmax_t size;
  std::shared_ptr<const gdtf::GdtfModeChannelDocument> document;
};
}

// Resolve each spec once per refresh. Reuse parsed profiles across GUI surfaces,
// but never cache a fixture assignment, selection or mode choice.
DocumentResolver Resolver(const MvrScene &scene, Revisions *sources) {
  return [&scene, sources, resolved = std::map<std::string, decltype(Profile::document)>{}]
      (const Fixture &f) mutable -> decltype(Profile::document) {
    if (f.gdtfSpec.empty()) return {};
    auto [slot, inserted] = resolved.try_emplace(f.gdtfSpec);
    if (!inserted) return slot->second;
    fixtures::FixtureGdtfResolution source;
    std::string message;
    if (!fixtures::ResolveFixtureGdtfDeterministic(f, scene, source, message, "DMX Patch")) return {};
    const auto path = PathUtils::PathFromUtf8(source.selectedPath);
    std::error_code ec;
    const auto modified = std::filesystem::last_write_time(path, ec);
    if (ec) return {};
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) return {};
    if (sources) (*sources)[source.selectedPath] = {modified, size};
    static thread_local std::map<std::string, Profile> profiles;
    if (profiles.size() >= 256 && !profiles.contains(source.selectedPath)) profiles.erase(profiles.begin());
    auto &profile = profiles[source.selectedPath];
    if (!profile.document || profile.modified != modified || profile.size != size) {
      auto archive = gdtf::ReadGdtfArchive(path);
      if (!archive.Success()) return {};
      profile = {modified, size, std::make_shared<gdtf::GdtfModeChannelDocument>(
          gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml))};
    }
    return slot->second = profile.document;
  };
}

dmx_patch::Snapshot Snapshot(const MvrScene &scene) { return BuildSnapshot(scene, 0, Resolver(scene)); }
FixtureBreaks View(const MvrScene &scene, const Fixture &f) {
  Allocation allocation;
  if (auto doc = Resolver(scene)(f)) ResolveAllocation(*doc, f.gdtfMode, allocation);
  return InspectBreaks(f, allocation);
}
bool AutoPatch(wxWindow &owner, ConfigManager &config) {
  const auto snapshot = Snapshot(config.GetScene());
  const auto ids = config.GetSelectedFixtures();
  std::set<std::string> targets(ids.begin(), ids.end());
  if (targets.empty())
    for (const auto &[id, _] : snapshot.allocations) targets.insert(id);
  if (UnsafePlacement(snapshot, targets)) {
    wxMessageBox(Unsafe(), _("DMX Patch"), wxOK | wxICON_WARNING, &owner);
    return false;
  }
  return fixture_patch_workflow::AutoPatch(config, [&](const MvrScene &, const Fixture &f) {
    return *snapshot.allocations.at(f.uuid).offsets.at("0").rbegin();
  });
}
} // namespace gui::patching
