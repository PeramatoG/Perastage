/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include "patch/fixture_breaks.h"
#include <wx/string.h>
#include <filesystem>

class ConfigManager;
class wxWindow;
class wxTextCtrl;
class wxChoice;
class wxFlexGridSizer;
class wxStaticText;

namespace gui::patching {
struct Revision { std::filesystem::file_time_type modified; std::uintmax_t size; };
using Revisions = std::map<std::string, Revision>;
dmx_patch::DocumentResolver Resolver(const MvrScene &scene, Revisions *sources = nullptr);
dmx_patch::Snapshot Snapshot(const MvrScene &scene);
dmx_patch::FixtureBreaks View(const MvrScene &scene, const Fixture &fixture);
wxString Summary(const dmx_patch::FixtureBreaks &view);
wxString Label(const dmx_patch::BreakChoice &, size_t total);
wxString Blocked();
wxString Unsafe();
bool AutoPatch(wxWindow &, ConfigManager &);

// Owns only the dialog's draft. Switching breaks preserves pending values.
class BreakFields {
public:
  void Add(wxWindow *, wxFlexGridSizer *, dmx_patch::FixtureBreaks,
           const wxString &universe, const wxString &channel);
  void ForSelection(const std::vector<dmx_patch::FixtureBreaks> &);
  std::optional<perastage::patch::BreakEdits> Edits() const;
  bool Dirty() const;
  bool Stage(Fixture &fixture) const;
  void Accept(const dmx_patch::FixtureBreaks &);
  void SelectMode(const dmx_patch::FixtureBreaks &);
private:
  using Pair = std::pair<std::string, std::string>;
  void Display();
  Pair Read() const;
  std::map<std::string, Pair> Values() const;
  dmx_patch::FixtureBreaks view;
  dmx_patch::BreakSelection choices;
  std::map<std::string, Pair> pending;
  std::string selected;
  wxChoice *selector = nullptr;
  wxStaticText *title = nullptr;
  wxTextCtrl *uni = nullptr, *ch = nullptr;
};
} // namespace gui::patching
