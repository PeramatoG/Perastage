#pragma once

#include "local_access.h"
#include "mcp_installation.h"
#include "preferences/preferences_page.h"
#include <wx/timer.h>

class wxChoice;
class wxCheckBox;
class wxButton;
class wxProcess;

class ExternalControlPage final : public PreferencesPage {
public:
  ExternalControlPage(wxWindow *, local_access::Session &);
  ~ExternalControlPage() override;
  void LoadPreferences(const IGuiPreferencesService &) override;
  void ApplyPreferences(IGuiPreferencesService &) override;
  bool Commit();

private:
  void UpdateStatus();
  void UpdateHint();
  wxChoice *client_;
  wxStaticText *hint_;
  void Probe(bool adapter);
  void StopProbe();
  void Finish(bool ok);
  local_access::Session &session_;
  local_access::Installation installation_;
  wxCheckBox *allow_;
  wxStaticText *status_, *result_;
  wxButton *test_;
  wxTimer timer_{this};
  wxProcess *process_ = nullptr;
  bool checkingAdapter_ = false;
};
