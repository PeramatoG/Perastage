#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if rg -n '^#include.*(wx/|GL/|gui/|configmanager|viewer[23]d)' \
    core/layouts/{LayoutContent,LayoutContentJson,LegendPopulation}.h core/layouts/LayoutVisibility.*; then
  echo 'Layout content queries must remain independent of viewers and GUI state.' >&2
  exit 1
fi
if rg -n 'LayoutContentFilter|LegendFilter|ResolveContentLayers' mvr; then
  echo 'Canonical MVR publication cannot depend on Layout presentation.' >&2
  exit 1
fi
