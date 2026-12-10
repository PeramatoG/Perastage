// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
class MainWindow;
class wxWindow;

namespace gui {
void InstallSceneFileDropTarget(MainWindow &owner, wxWindow &canvas);
}
