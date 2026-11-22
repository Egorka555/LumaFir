"""Verify relative Markdown link targets in the repository."""

import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit


ROOT = Path(__file__).resolve().parents[1]
LINKS = re.compile(r'\]\(([^\s)]+)\)|\bsrc="([^"]+)"')
failures = []

tracked = subprocess.check_output(
    ["git", "ls-files", "-z", "--", "*.md"], cwd=ROOT
).decode("utf-8")
for name in filter(None, tracked.split("\0")):
    document = ROOT / name
    for match in LINKS.finditer(document.read_text(encoding="utf-8")):
        target = urlsplit(match[1] or match[2])
        if target.scheme or target.netloc or not target.path:
            continue
        path = (document.parent / unquote(target.path)).resolve()
        if not path.is_relative_to(ROOT) or not path.exists():
            failures.append(f"{name} -> {target.path}")
if failures:
    print("\n".join(failures), file=sys.stderr)
    sys.exit(1)
print("Relative documentation links validated")
