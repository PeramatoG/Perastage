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
