#!/usr/bin/env bash
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test_tool_requirements.sh"
require_ripgrep
cd "$(dirname "${BASH_SOURCE[0]}")/.."

if rg -n '#\s*include\s*[<"]wx/|\b(wxString|wxVariant|ConfigManager)\b' core/properties core/tables; then
    echo "The scene property and table schema core must stay toolkit independent." >&2
    exit 1
fi

for panel in fixturetablepanel trusstablepanel supporttablepanel sceneobjecttablepanel layerpanel; do
    if ! rg -q 'scene_tables::AppendColumns' "gui/$panel.cpp"; then
        echo "The primary table must use the common schema: $panel" >&2
        exit 1
    fi
done
