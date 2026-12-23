#!/usr/bin/env python3
"""Writes catalogue.json from packages built by CMake (<name>-<system>.zip).

    python3 tools/catalogue.py <folder with the ZIPs> <address they will be served from> [catalogue.json]

An address, a SHA-256 and a size for each system; the name, description and version come from the manifest in the ZIP,
the author, home page and credits from plugins/<name>/about.json. launchme checks the SHA-256 before it opens a package.
A plugin which has no package in the folder keeps its earlier entry.
"""
import hashlib
import json
import pathlib
import re
import sys
import zipfile

root = pathlib.Path(__file__).resolve().parent.parent
folder, address = pathlib.Path(sys.argv[1]), sys.argv[2].rstrip("/")
target = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else root / "catalogue.json"

entries = {}
if target.exists():
    entries = {entry["id"]: entry for entry in json.loads(target.read_text("utf-8"))["plugins"]}

made = {}
for package in sorted(folder.glob("*.zip")):
    match = re.fullmatch(r"([a-z0-9_]+)-((?:windows|linux|macos)-(?:x64|arm64))\.zip", package.name)
    if not match:
        sys.exit(f"{package.name}: not <name>-<system>.zip")
    name, system = match.groups()
    data = package.read_bytes()
    with zipfile.ZipFile(package) as archive:
        manifest = json.loads(archive.read("plugin.json"))
    if manifest["architecture"] != system:
        sys.exit(f"{package.name}: made for {manifest['architecture']}")
    entry = made.get(manifest["id"])
    if entry is None:
        about = json.loads((root / "plugins" / name / "about.json").read_text("utf-8"))
        entry = made[manifest["id"]] = {
            "id": manifest["id"], "version": manifest["version"], "sdk": manifest.get("sdk", 1),
            "name": manifest["name"], "description": manifest["description"], "iconText": manifest.get("iconText", ""),
            "tags": manifest.get("tags", []), **about, "packages": {}}
    if entry["version"] != manifest["version"]:
        sys.exit(f"{package.name}: version {manifest['version']}, the others {entry['version']}")
    entry["packages"][system] = {"url": f"{address}/{package.name}", "sha256": hashlib.sha256(data).hexdigest(), "size": len(data)}

entries.update(made)
document = {"format": 1, "plugins": sorted(entries.values(), key=lambda entry: entry["id"])}
target.write_text(json.dumps(document, ensure_ascii=False, indent=2) + "\n", "utf-8")
print(f"{target}: {len(entries)} plugins, {len(made)} from these packages")
