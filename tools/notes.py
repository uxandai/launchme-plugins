"""The part of CHANGELOG.md for one tag, as the release's notes: python3 tools/notes.py packages-3"""
import pathlib
import re
import sys

text = (pathlib.Path(__file__).resolve().parent.parent / "CHANGELOG.md").read_text(encoding="utf-8")
part = re.search(rf"^## {re.escape(sys.argv[1])}\b[^\n]*\n(.*?)(?=^## |\Z)", text, re.M | re.S)
if not part:
    sys.exit(f"CHANGELOG.md has nothing about {sys.argv[1]}")
sys.stdout.reconfigure(encoding="utf-8")
print("Installed from launchme: Stores → Plugins.\n\n" + part.group(1).strip())
