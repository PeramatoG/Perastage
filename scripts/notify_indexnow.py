"""Submit changed canonical website URLs after a successful Pages deployment."""
import json
import os
import subprocess
import time
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path
from urllib.parse import urlsplit, unquote

HOST = "perastage.luismaperamato.com"
KEY = "903fa37275eb4ae8901a510ab5fa4d4d"
BASE = "https://" + HOST
NS = "{http://www.sitemaps.org/schemas/sitemap/0.9}"

def git(*args):
    return subprocess.check_output(["git", *args], text=True)

def urls(xml):
    return {n.text for n in ET.fromstring(xml).iter(NS + "loc")
            if n.text and urlsplit(n.text).scheme == "https"
            and urlsplit(n.text).netloc == HOST}

def previous_deployment(event):
    current = event["deployment"]["id"]
    repo = os.environ["GITHUB_REPOSITORY"]
    data = json.loads(subprocess.check_output(
        ["gh", "api", f"repos/{repo}/deployments?environment=github-pages&per_page=100"],
        text=True))
    for deployment in data:
        if deployment["id"] >= current:
            continue
        statuses = json.loads(subprocess.check_output(
            ["gh", "api", f"repos/{repo}/deployments/{deployment['id']}/statuses"],
            text=True))
        if any(s["state"] == "success" for s in statuses):
            return deployment["sha"]
    return None

def main():
    current = urls(Path("docs/sitemap.xml").read_text(encoding="utf-8"))
    selected = current
    if os.environ.get("GITHUB_EVENT_NAME") == "deployment_status":
        event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text())
        previous = previous_deployment(event)
        if previous:
            try:
                old = urls(git("show", previous + ":docs/sitemap.xml"))
                changed = set(git("diff", "--name-only", previous, "HEAD", "--", "docs/").splitlines())
                def path(url):
                    p = unquote(urlsplit(url).path).lstrip("/")
                    return "docs/" + (p + "index.html" if not p or p.endswith("/") else p)
                selected = (old ^ current) | {u for u in current & old if path(u) in changed}
                # Shared templates, styles and scripts can affect every page.
                if any(p.endswith((".css", ".js", ".md")) or "/_layouts/" in p or "/_includes/" in p or p == "docs/_config.yml" for p in changed):
                    selected |= current
            except subprocess.CalledProcessError:
                print("Previous sitemap unavailable; submitting current sitemap.")
    if not selected:
        print("No changed canonical URLs.")
        return
    key_url = BASE + "/" + KEY + ".txt"
    for attempt in range(6):
        try:
            with urllib.request.urlopen(key_url, timeout=20) as response:
                if response.read().decode().strip() == KEY:
                    break
        except OSError:
            pass
        if attempt == 5:
            raise RuntimeError("Published ownership key not available")
        time.sleep(20)
    ordered = sorted(selected)
    for start in range(0, len(ordered), 10000):
        batch = ordered[start:start+10000]
        payload = json.dumps({"host": HOST, "key": KEY, "keyLocation": key_url, "urlList": batch}).encode()
        request = urllib.request.Request("https://api.indexnow.org/indexnow", data=payload,
                                         headers={"Content-Type": "application/json; charset=utf-8"})
        with urllib.request.urlopen(request, timeout=60) as response:
            if response.status not in (200, 202):
                raise RuntimeError(f"Unexpected IndexNow status: {response.status}")
            print(f"IndexNow HTTP {response.status}: {len(batch)} URLs submitted")

if __name__ == "__main__":
    main()
