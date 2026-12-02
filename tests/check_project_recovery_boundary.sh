#!/usr/bin/env bash
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test_tool_requirements.sh"
cd "$(dirname "${BASH_SOURCE[0]}")/.."
run_test_python - <<'PY'
from pathlib import Path

recovery = Path("core/project_recovery_scene.cpp").read_text()
assert "MvrExporter" not in recovery and "MvrImporter" not in recovery
assert "from_cbor" in recovery and "to_cbor" in recovery
save = Path("core/configmanager.cpp").read_text()
assert "WriteProject(path, nullptr)" in save
assert "WriteProject(recoveryPath, &path)" in save
writer = Path("core/configservices.cpp").read_text()
assert writer.index("project_archive::Verify(tempPath") < writer.index("project_archive::Publish(tempPath")
for dimension in (2, 3):
    viewer = Path(f"viewer{dimension}d/viewer{dimension}dpanel.cpp").read_text()
    assert "uuid_%lld" not in viewer
    assert "continuous_placement::CloneElement(" in viewer
print("Project recovery and placement identity boundaries passed.")
PY
