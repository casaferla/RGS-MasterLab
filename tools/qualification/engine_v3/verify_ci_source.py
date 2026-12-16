"""V3 exact-source and legacy-workflow isolation guard (nonrelease)."""
import os
import subprocess
from pathlib import Path

BASE = "c0fecfc63793a3bacd5f38e3311e4d40df39750d"
FOCUSED = "refs/heads/engine-v3/focused"

def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()

def main():
    if os.environ.get("GITHUB_EVENT_NAME") != "push":
        raise SystemExit("V3: expected dedicated push event")
    if os.environ.get("GITHUB_REF") != FOCUSED:
        raise SystemExit("V3: unexpected ref")
    head = git("rev-parse", "HEAD")
    if head != os.environ.get("GITHUB_SHA"):
        raise SystemExit("V3: wrong checkout")
    subprocess.run(["git", "merge-base", "--is-ancestor", BASE, head], check=True)
    changed = git("diff", "--name-only", BASE, head, "--", ".github/workflows").splitlines()
    permitted = {".github/workflows/engine-v3-focused.yml"}
    if set(changed) != permitted:
        raise SystemExit(f"V3: workflow isolation failed: {changed}")
    if not Path(".github/workflows/engine-v3-focused.yml").is_file():
        raise SystemExit("V3: dedicated workflow missing")
    print(f"V3 exact source {head}; baseline {BASE}; inherited workflows unchanged")

if __name__ == "__main__":
    main()
