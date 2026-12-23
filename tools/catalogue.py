#!/usr/bin/env python3
"""Writes catalogue.json from packages built by CMake (<name>-<system>.zip).

    python3 tools/catalogue.py <folder with the ZIPs> <address they will be served from> [catalogue.json]

An address, a SHA-256 and a size for each system; the name, description and version come from the manifest in the ZIP,
the author, home page and credits from plugins/<name>/about.json, the picture from plugins/<name>/ on the main branch. launchme checks the SHA-256 before it opens a package.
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
pictures = "https://raw.githubusercontent.com/uxandai/launchme-plugins/main/plugins"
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
        picture = manifest.get("thumbnail")
        if picture and picture not in archive.namelist() and f"./{picture}" not in archive.namelist():
            sys.exit(f"{package.name}: no {picture} inside")
    if manifest["architecture"] != system:
        sys.exit(f"{package.name}: made for {manifest['architecture']}")
    # What the plugin shop shows: a picture and at most 160 characters.
    if not picture or not (root / "plugins" / name / picture).exists():
        sys.exit(f"{package.name}: a plugin needs a thumbnail (16:9, 960x540)")
    description = manifest["description"]
    for language, words in (description.items() if isinstance(description, dict) else [("all", description)]):
        if not 1 <= len(words) <= 160:
            sys.exit(f"{package.name}: the description ({language}) has {len(words)} characters, 160 at most")
    entry = made.get(manifest["id"])
    if entry is None:
        about = json.loads((root / "plugins" / name / "about.json").read_text("utf-8"))
        entry = made[manifest["id"]] = {
            "id": manifest["id"], "version": manifest["version"], "sdk": manifest.get("sdk", 1),
            "name": manifest["name"], "description": manifest["description"], "iconText": manifest.get("iconText", ""),
            "tags": manifest.get("tags", []), "network": manifest.get("network", []),
            "image": f"{pictures}/{name}/{picture}", **about, "packages": {}}
    if entry["version"] != manifest["version"]:
        sys.exit(f"{package.name}: version {manifest['version']}, the others {entry['version']}")
    entry["packages"][system] = {"url": f"{address}/{package.name}", "sha256": hashlib.sha256(data).hexdigest(), "size": len(data)}

entries.update(made)
document = {"format": 1, "plugins": sorted(entries.values(), key=lambda entry: entry["id"])}
target.write_text(json.dumps(document, ensure_ascii=False, indent=2) + "\n", "utf-8")
print(f"{target}: {len(entries)} plugins, {len(made)} from these packages")
