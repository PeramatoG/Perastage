#pragma once
#include "preferences_task.h"

#include <wx/panel.h>

class wxButton;
class wxTextCtrl;

class GdtfCredentialsPanel : public wxPanel {
public:
  explicit GdtfCredentialsPanel(wxWindow *parent);

  void LoadCredentials();
  bool ApplyCredentials();

private:
  PreferencesTask task;
  void OnValidateCredentials(wxCommandEvent &event);

  wxTextCtrl *usernameCtrl = nullptr;
  wxTextCtrl *passwordCtrl = nullptr;
  wxButton *validateButton = nullptr;
};
