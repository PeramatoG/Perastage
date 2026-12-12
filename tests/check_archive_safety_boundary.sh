#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test_tool_requirements.sh"
require_ripgrep
cd "$(dirname "${BASH_SOURCE[0]}")/.."

if rg -n 'wx/|wxString|gui/|ConfigManager' core/archive_resource_limits.h; then
  echo "Archive accounting must remain independent of UI and ZIP libraries." >&2
  exit 1
fi

for source in mvr/mvr_import_package.cpp core/configservices.cpp \
  core/archive_zip_entry_reader.cpp core/gdtf_archive_reader.cpp \
  core/gdtf_canonicalizer.cpp core/project_fixture_gdtf_consolidator.cpp \
  core/trussloader.cpp core/dictionary_bundle.cpp; do
  if ! rg -q '\bBoundedZip\b' "$source"; then
    echo "$source must use the shared bounded ZIP transfer policy." >&2
    exit 1
  fi
done
