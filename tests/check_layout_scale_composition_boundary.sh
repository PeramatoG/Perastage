#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if grep -En '^[[:space:]]*#include.*(wx/|GL/|configmanager|viewer[23]d|gui/)' "$root"/core/layouts/LayoutScale*.h; then
  echo "Scale composition must remain independent of GUI and rendering." >&2
  exit 1
fi
for adapter in gui/layout_scale_preview.cpp viewer2d/pdf/layout_pdf_text_renderer.cpp; do
  grep -q 'layouts::ComposeScaleAnnotation(' "$root/$adapter"
done
