#pragma once
#include "layouts/LayoutContent.h"
class wxWindow;
class MvrScene;

bool EditLayoutContent(wxWindow *parent, const MvrScene &scene,
                       layouts::LayoutContentFilter &filter);
