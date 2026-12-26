"""Collect the native locked Cargo dependency notices from downloaded sources."""
import json
from pathlib import Path
import subprocess
import sys

cargo, rustc, manifest, output = sys.argv[1:]
host = next(line.split()[1] for line in subprocess.check_output(
    [rustc, "-vV"], text=True).splitlines() if line.startswith("host:"))
data = json.loads(subprocess.check_output([
    cargo, "metadata", "--offline", "--locked", "--format-version", "1",
    "--filter-platform", host, "--manifest-path", manifest]))
notices = []
apache = next(path for p in data["packages"]
              for path in Path(p["manifest_path"]).parent.glob("LICENSE-APACHE"))
for package in data["packages"]:
    if package["source"] is None:
        continue
    root = Path(package["manifest_path"]).parent
    files = sorted(path for path in root.iterdir()
                   if path.is_file() and path.name.upper().startswith(("LICENSE", "NOTICE", "COPYING")))
    if not files and package["license"] == "Apache-2.0":
        files = [apache]
    if not files:
        raise SystemExit(f"Missing dependency license for {root.name}")
    notices.append(f"{package['name']} {package['version']} ({package['license']})")
    notices.extend(path.read_text(encoding="utf-8") for path in files)
Path(output).write_text("\n\n".join(notices), encoding="utf-8")
