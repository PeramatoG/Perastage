#!/usr/bin/env bash
# This file is part of Perastage. License: GPL-3.0-or-later.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if rg -n '#include.*(wx/|viewer2d|viewer3d|mainwindow|configmanager)' "$root/core/dimensions"; then
  echo "Dimension measurement and composition must remain independent of viewers and wxWidgets." >&2
  exit 1
fi
if rg -n 'technical_dimensions|DimensionDocument\.h' "$root/mvr"; then
  echo "Native dimensions must stay outside the MVR exchange schema." >&2
  exit 1
fi

rg -q 'SetToolDropDown\(ID_View_Viewport_DimensionTool, true\)' "$root/gui/mainwindow_menu.cpp"
rg -q 'AppendSubMenu\(BuildDimensionsMenu\(' "$root/gui/mainwindow_menu_builders.cpp"
if rg -q 'ID_View_Viewport_DimensionTool' "$root/viewer2d/viewer2drenderpanel.cpp"; then
  echo "Rendering preferences must not contain dimension creation tools." >&2
  exit 1
fi
