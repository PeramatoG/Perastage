#pragma once
#include "preferences_task.h"
#include "cache_limits.h"
#include "preferences/preferences_page.h"

class wxChoice;
class wxCheckBox;
class wxSpinCtrl;
class wxButton;

class CachePreferencesPage : public PreferencesPage {
public:
  explicit CachePreferencesPage(wxWindow *parent);
  void LoadPreferences(const IGuiPreferencesService &) override;
  void ApplyPreferences(IGuiPreferencesService &) override;
  void CommitLimits(const IGuiPreferencesService &);
private:
  wxChoice *preset, *policy;
  wxCheckBox *warnings;
  wxSpinCtrl *custom;
  wxButton *clear;
  void UpdateControls();
  CacheService::Limits applied;
  PreferencesTask task;
  void RefreshSize();
  void ClearCache();
  void OpenFolder();
  wxStaticText *sizeLabel = nullptr;
};
