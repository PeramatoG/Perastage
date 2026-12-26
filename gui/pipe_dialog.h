#pragma once
#include "truss.h"
class wxWindow;
namespace gui {
std::optional<Truss> PromptPipe(wxWindow *parent,
                                const Truss *original = nullptr);
}
