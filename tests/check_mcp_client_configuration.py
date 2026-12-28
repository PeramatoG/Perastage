"""Parse the actual Preferences output, including paths foreign to the test OS."""
import json
import subprocess
import sys

try:
    import tomllib
except ImportError:  # Python 3.10 on Ubuntu 22.04
    tomllib = None

paths = [
    r"C:\Program Files\Perastage 灯\perastage-mcp.exe",
    r"C:\Users\Me\AppData\Local\Microsoft\WindowsApps\perastage-cli.exe",
    "/Applications/Perastage.app/Contents/MacOS/perastage-mcp",
    '/home/Ángela/"Lighting" 灯.AppImage',
    "/opt/perastage/perastage-mcp",
]
lines = subprocess.check_output([sys.argv[1], "--mcp-config"],
                                input="\n".join(paths).encode(), timeout=30).splitlines()
assert len(lines) == len(paths) * 5
answers = iter(json.loads(line) for line in lines)
for path in paths:
    expected = {"command": path, "args": ["--mcp"] if path.endswith((".AppImage", "perastage-cli.exe")) else []}
    expected["env"] = {"PERASTAGE_LIVE_AUTH_FILE": path + ".auth"}
    codex = next(answers)
    if tomllib:
        assert tomllib.loads(codex) == {"mcp_servers": {"perastage": expected}}
    else:
        section, command, args, env =  codex.splitlines()
        assert section == "[mcp_servers.perastage]"
        assert json.loads(command.removeprefix("command = ")) == path
        assert json.loads(args.removeprefix("args = ")) == expected["args"]
        assert json.loads(env.removeprefix("env = { PERASTAGE_LIVE_AUTH_FILE = ").removesuffix(" }")) == path + ".auth"
    generic = {"mcpServers": {"perastage": expected}}
    assert json.loads(next(answers)) == generic
    assert json.loads(next(answers)) == {"servers": {"perastage": {"type": "stdio", **expected}}}
    assert json.loads(next(answers)) == generic
    assert json.loads(next(answers)) == generic
