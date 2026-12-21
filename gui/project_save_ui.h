/* This file is part of Perastage. */
#pragma once
#include "project_save_diagnostic.h"
#include <functional>
#include <string>
#include <wx/string.h>
class wxWindow;
namespace project_save_ui {
bool IsSaving();
struct Result {
  bool saved = false;
  bool threw = false;
  std::string exceptionDetail;
};
// The busy window and disabler are destroyed before this function returns.
Result Run(wxWindow &owner, const std::function<bool()> &save);
void ShowRecovery(wxWindow &owner, const std::string &path,
                  const std::string &canonicalError);
wxString FailureMessage(ProjectSaveFailureKind kind);
void ShowFailure(wxWindow &owner, const wxString &message,
                  const std::string &details);
} // namespace project_save_ui
