#pragma once

#include <string>

class MainWindow;
class wxCommandEvent;

class MainWindowIoController {
public:
  explicit MainWindowIoController(MainWindow &owner);
  void OnImportMVR(wxCommandEvent &event);
  bool OpenPathFromCommandLine(const std::string &pathUtf8);
  bool ImportMvrWithUserChoice(const std::string &pathUtf8);
  bool OpenProjectFile(const std::string &pathUtf8);
  bool MergeMvrFromPath(const std::string &pathUtf8);

private:

  bool ImportMvrFromPath(const std::string &pathUtf8);
  bool ImportMvrWithOfficialPolicy(const std::string &pathUtf8, bool startup = false);
  void RefreshPanelsAfterMvrSceneChange(bool autoColorScene = true);
  MainWindow *ownerRef_ = nullptr; // Non-owning pointer; MainWindow owns this controller.
};
