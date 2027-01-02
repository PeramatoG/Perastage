/* This file is part of Perastage. License: GPL-3.0-or-later. */
#pragma once
#include <functional>
#include <string>
class ConfigManager;
struct Fixture;
class wxWindow;
namespace gui::viewport {
struct QuickEdit { std::string name, layer; const Fixture *patched = nullptr; };
bool ApplyFixturePatch(ConfigManager &config, const std::string &uuid,
                       int fixtureId, const std::string &address,
                       std::string &error, const QuickEdit *edit = nullptr);
bool ApplyFixtureMode(ConfigManager &config, const std::string &uuid,
                      const std::string &mode);
bool EditFixturePatch(wxWindow *parent, const std::string &uuid,
                      const std::function<bool()> &contextCurrent = {});
} // namespace gui::viewport
