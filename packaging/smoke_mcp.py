"""Probe the distributed stdio adapter and its own CLI without a desktop session."""
import json
import os
from pathlib import Path
import queue
import socket
import subprocess
import sys
import threading

EXPECTED = set("""
discover_capabilities inspect_gdtf inspect_mvr live_autopatch_apply live_autopatch_preview
live_build_asset
live_build_assets
live_build_assign
live_build_context
live_build_definition_create
live_build_definition_rename
live_build_fixtures_create
live_build_fixtures_preview
live_build_group_add
live_build_group_create
live_build_group_remove
live_build_group_ungroup
live_build_membership
live_build_pipes_create
live_build_pipes_resize
live_build_properties
live_build_rename
live_build_run_create
live_build_run_preview
live_build_screens_create
live_build_trusses_create
live_build_trusses_preview
live_batch_transform live_current_selection live_fixture_mode live_fixture_modes
live_gdtf_cancel live_gdtf_download live_gdtf_job live_gdtf_rank live_gdtf_refresh
live_gdtf_replace_apply live_gdtf_replace_preview live_gdtf_revision live_gdtf_search
live_gdtf_status live_groups_list live_layers_list live_object_get live_objects_list
live_patch_status live_patch_update live_patch_validate live_position_transform
live_rotation_transform live_scene_summary live_selection_clear live_selection_update
""".split())


def smoke(command, installed_msix=False):
    env = os.environ.copy()
    env.pop("PERASTAGE_CLI", None)
    version = (Path(__file__).resolve().parents[1] / "VERSION").read_text().strip()
    executable = Path(command[0]) if installed_msix else Path(command[0]).resolve()
    root = executable.parent
    if executable.name == "AppRun":
        root = root / "usr/bin"
    elif root.name == "MacOS":
        root = root.parent / "Resources"
    if not installed_msix and executable.suffix != ".AppImage":
        assert "rmcp " in (root / "licenses/MCP-NOTICES.txt").read_text(encoding="utf-8")
    flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
    output = subprocess.check_output([*command, "--version"], env=env, timeout=30,
                                     stdin=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=flags)
    assert output.decode().strip() == f"perastage-mcp {version}", output
    process = subprocess.Popen(command, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               creationflags=flags)
    lines = queue.Queue()

    def read():
        for line in process.stdout:
            lines.put(line)
        lines.put(None)

    def send(method, params, number=None):
        data = {"jsonrpc": "2.0", "method": method, "params": params}
        if number is not None:
            data["id"] = number
        process.stdin.write(json.dumps(data).encode() + b"\n")
        process.stdin.flush()
        if number is not None:
            response = json.loads(lines.get(timeout=30))
            assert response["jsonrpc"] == "2.0" and response["id"] == number, response
            return response["result"]

    try:
        threading.Thread(target=read, daemon=True).start()
        init = send("initialize", {"protocolVersion": "2025-11-25", "capabilities": {},
                            "clientInfo": {"name": "package-test", "version": "1"}}, 1)
        assert init["protocolVersion"] == "2025-11-25", init
        assert "tools" in init["capabilities"], init
        send("notifications/initialized", {})
        tools = send("tools/list", {}, 2)["tools"]
        assert {t["name"] for t in tools} == EXPECTED and len(tools) == len(EXPECTED)
        discovery = send("tools/call", {"name": "discover_capabilities", "arguments": {}}, 3)
        assert not discovery.get("isError") and "scene.gdtf.replace.preview" in json.dumps(discovery)
        # A reserved, non-listening port cannot reach someone's active project.
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            closed = send("tools/call", {"name": "live_scene_summary",
                          "arguments": {"port": sock.getsockname()[1]}}, 4)
            assert closed.get("isError"), closed
            result = closed["structuredContent"]
            assert result["exit_code"] == 4 and "connection_failed" in result["stderr"], result
        process.stdin.close()
        assert process.wait(timeout=15) == 0
        assert lines.get(timeout=5) is None, "Unexpected stdout"
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
    print(f"MCP {version} passed stdio checks for {len(tools)} tools")


if __name__ == "__main__":
    if sys.argv[1:] == ["--installed-msix"]:
        if os.name != "nt":
            raise SystemExit("Installed MSIX testing requires Windows.")
        alias = Path(os.environ["LOCALAPPDATA"]) / "Microsoft/WindowsApps/perastage-cli.exe"
        if not alias.is_absolute():
            raise SystemExit("Missing absolute alias directory.")
        smoke([str(alias), "--mcp"], installed_msix=True)
    else:
        smoke(sys.argv[1:])
