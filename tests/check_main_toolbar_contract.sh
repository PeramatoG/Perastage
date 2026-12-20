#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
menu_source="$repo_root/gui/mainwindow_menu.cpp"
window_source="$repo_root/gui/mainwindow.cpp"
inspector_icon="$repo_root/resources/icons/outline/code-xml.svg"

test -f "$inspector_icon"
grep -Fq '<!-- @license lucide-static v0.562.0 - ISC -->' "$inspector_icon"
rg -U -q 'ID_View_Layout_Inspector[^;]*loadToolbarIcon\("code-xml"' "$menu_source"

for icon in scale-label scale-bar grid-3x3 patch-cable; do
  for variant in "$icon" "$icon-disabled"; do
    test -f "$repo_root/resources/icons/outline/$variant.svg"
    grep -Fq 'viewBox="0 0 24 24"' "$repo_root/resources/icons/outline/$variant.svg"
  done
done

required_tools=(
  ID_Edit_AddFixture
  ID_Edit_AddTruss
  ID_Edit_AddSceneObject
  ID_Tools_DownloadGdtf
  ID_Tools_ImportRiderText
  ID_View_Layout_Default
  ID_View_Layout_2D
  ID_View_Layout_Mode
  ID_View_Layout_Inspector
)

for tool_id in "${required_tools[@]}"; do
  if ! rg -U -q "(?s)(AddTool|addToolWithDisabledIcon)\\([^;]*${tool_id}" \
      "$menu_source"; then
    echo "Missing required main-toolbar tool: ${tool_id}" >&2
    exit 1
  fi
done

"${PERASTAGE_TEST_PYTHON:-python3}" - "$menu_source" <<'PY'
import re
import sys

text = open(sys.argv[1], encoding="utf-8").read()
start = text.index("void MainWindow::CreateToolBars()")
end = text.index("void MainWindow::CreateMenuBar()", start)
body = text[start:end]
sections = [
    ("fileToolBar", "editToolBar", 7),
    ("editToolBar", "layoutViewsToolBar", 5),
    ("layoutViewsToolBar", "toolsToolBar", 17),
    ("toolsToolBar", "layoutToolBar", 5),
    ("layoutToolBar", "UpdateToolBarAvailability();", 8),
]
for toolbar, next_marker, expected in sections:
    section_start = body.index(toolbar + " =")
    section_end = body.index(next_marker, section_start)
    section = body[section_start:section_end]
    direct = len(re.findall(rf"{toolbar}->AddTool\s*\(", section))
    wrapped = len(re.findall(rf"addToolWithDisabledIcon\s*\(\s*{toolbar}\s*,", section))
    actual = direct + wrapped
    if actual != expected:
        raise SystemExit(
            f"{toolbar} tool count changed: expected {expected}, found {actual}"
        )

layout_tools = body[body.index("layoutToolBar ="):body.index("CreateAlignmentToolBar();")]
if not re.search(r'ID_View_Layout_SnapGrid[^;]*"grid-3x3"[^;]*wxITEM_CHECK', layout_tools):
    raise SystemExit("Layout grid tool must be a toggle")
for tool_id, asset in (("ID_View_Layout_ScaleLabel", "scale-label"),
                       ("ID_View_Layout_ScaleBar", "scale-bar")):
    if not re.search(rf"addToolWithDisabledIcon\s*\(\s*layoutToolBar\s*,\s*{tool_id}\b[^;]*\"{asset}\"", layout_tools):
        raise SystemExit(f"Missing Layout scale tool: {tool_id}")

layout_start = body.index("layoutViewsToolBar =")
layout_end = body.index("toolsToolBar", layout_start)
layout_section = body[layout_start:layout_end]
if not re.search(r'ID_View_InteractivePatch[^;]*"patch-cable"[^;]*wxITEM_CHECK', layout_section):
    raise SystemExit("Interactive DMX Patch must be a toggle on the scene toolbar")
switch_ids = [
    "ID_View_Layout_Default",
    "ID_View_Layout_2D",
    "ID_View_Layout_Mode",
    "ID_View_Layout_Inspector",
]
switch_positions = [layout_section.index(tool_id) for tool_id in switch_ids]
first_separator = layout_section.index("layoutViewsToolBar->AddSeparator()")
if switch_positions != sorted(switch_positions) or switch_positions[-1] >= first_separator:
    raise SystemExit(
        "Layout View switching tools must remain grouped before viewport tools"
    )
PY

availability_body="$({ sed -n '/void MainWindow::UpdateToolBarAvailability()/,/^}/p' "$window_source"; })"
if [[ "$availability_body" == *"DeleteTool("* ||
      "$availability_body" == *"RemoveTool("* ]]; then
  echo "Toolbar availability updates must disable tools without removing them." >&2
  exit 1
fi

echo "OK: main toolbar tools remain registered while availability changes."

# Alignment must be appended after the existing bars with a bounded dock position.
"${PERASTAGE_TEST_PYTHON:-python3}" - "$repo_root" <<'PYTEST'
from pathlib import Path
import sys
root = Path(sys.argv[1])
menu = (root/'gui/mainwindow_menu.cpp').read_text()
body = menu[menu.index('void MainWindow::CreateToolBars()'):menu.index('void MainWindow::CreateMenuBar()')]
assert body.index('CreateAlignmentToolBar();') > body.index('layoutToolBar =')
alignment = (root/'gui/mainwindow_alignment.cpp').read_text()
assert 'Position(10000)' not in alignment
assert 'GetClientSize().x' in alignment
layout = (root/'gui/mainwindow_layout.cpp').read_text()
assert 'alignment.dock_pos >= GetClientSize().x' in layout
PYTEST
