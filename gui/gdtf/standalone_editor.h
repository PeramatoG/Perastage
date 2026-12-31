#pragma once

#include <filesystem>

class wxWindow;

namespace gui {
void OpenDefinition(const std::filesystem::path &path);
void ChooseDefinition(wxWindow *parent);
} // namespace gui
