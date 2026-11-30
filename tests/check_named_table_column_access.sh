#!/usr/bin/env bash
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test_tool_requirements.sh"
require_ripgrep

readonly files=(
  gui/fixturetablepanel.cpp
  gui/fixtureeditdialog.cpp
  gui/fixturetablepanel_patch_diagnostics.cpp
  gui/sceneobjecttablepanel.cpp
  gui/trusstablepanel.cpp
  gui/supporttablepanel.cpp
  gui/riggingpanel.cpp
  gui/layerpanel.cpp
  gui/summarypanel.cpp
  gui/dictionaryeditdialog.cpp
)

readonly raw_access_pattern='Get(Value|TextValue)\([^[:cntrl:]]*,[[:space:]]*[0-9]+\)|SetValue\([^[:cntrl:]]*,[[:space:]]*[0-9]+\)|GetColumn\([0-9]+\)|columnLabels\[[0-9]+\]|\b(col|column|editedColumn)[[:space:]]*(==|!=|>=|<=)[[:space:]]*[0-9]+|\b(SetCellTextColour|ClearCellTextColour)\([^,]+,[[:space:]]*[0-9]+\b|\b(event|evt)\.GetColumn\('

if rg -n "${raw_access_pattern}" "${files[@]}"; then
  echo "ERROR: table model columns must use table-specific named indexes." >&2
  exit 1
fi

echo "OK: table model access uses table-specific named column indexes."
