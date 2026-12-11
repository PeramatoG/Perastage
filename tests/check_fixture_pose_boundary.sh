#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if grep -En '^[[:space:]]*#include.*(wx/|GL/|configmanager|viewer[23]d|gui/)' "$root"/core/focus/*; then
  echo "Fixture pose math and caching must be independent of GUI and rendering." >&2
  exit 1
fi
