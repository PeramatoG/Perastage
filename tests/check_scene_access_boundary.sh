#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if rg -n '^#include[[:space:]]*[<"](wx/|GL/|configmanager\.h|mainwindow\.h)' \
    "$root"/core/organization/scene_access*.{h,cpp} "$root"/core/properties/object_properties.{h,cpp}; then
  echo "Scene access evaluation and metadata must stay GUI-independent." >&2
  exit 1
fi

if rg -n 'scene_access(_persistence)?\.h|kProjectAccessKey' "$root/mvr"; then
  echo "Scene access flags belong to native project preferences, outside canonical MVR." >&2
  exit 1
fi
if ! rg -q 'ApplyProjectMerge\(' "$root/gui/mainwindow/controllers/mainwindow_io_controller.cpp" ||
   rg -q 'ApplyImportedSceneMergeAtomically\(' "$root/gui/mainwindow/controllers/mainwindow_io_controller.cpp"; then
  echo "Active project merges must use the access-aware adapter." >&2
  exit 1
fi
echo "OK: scene access policy is neutral and independent of MVR publication."
