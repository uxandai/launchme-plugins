#!/usr/bin/env python3
"""Writes catalogue.json from packages built by CMake (<name>-<system>.zip).

    python3 tools/catalogue.py <folder with the ZIPs> <address they will be served from> [catalogue.json]

An address, a SHA-256 and a size for each system; the name, description and version come from the manifest in the ZIP,
the author, home page and credits from plugins/<name>/about.json, the picture from plugins/<name>/ on the main branch. launchme checks the SHA-256 before it opens a package.
A plugin which has no package in the folder keeps its earlier entry.

A plugin from a repository of its own (plugins/<name>/source.json) is read from external/<name>, where cmake/external.cmake put it; its
picture is copied to plugins/<name>/, the only place launchme takes pictures from.
"""
import hashlib
import json
import pathlib
import re
import shutil
import sys
import zipfile

root = pathlib.Path(__file__).resolve().parent.parent
folder, address = pathlib.Path(sys.argv[1]), sys.argv[2].rstrip("/")
pictures = "https://raw.githubusercontent.com/uxandai/launchme-plugins/main/plugins"
target = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else root / "catalogue.json"

entries = {}
if target.exists():
    entries = {entry["id"]: entry for entry in json.loads(target.read_text("utf-8"))["plugins"]}

def home(name):
    """The folder with the plugin's about.json and picture, and what source.json says (None: it lives here)."""
    where = root / "plugins" / name / "source.json"
    if not where.exists():
        return root / "plugins" / name, None
    source = json.loads(where.read_text("utf-8"))
    return root / "external" / name / source.get("folder", ""), source


made = {}
owners = {}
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
    place, source = home(name)
    if source and (manifest["id"].startswith("launchme.") or picture != "thumbnail.jpg"):
        sys.exit(f"{package.name}: an id of your own (not launchme.…), and the picture named thumbnail.jpg")
    if owners.setdefault(manifest["id"], name) != name:
        sys.exit(f"{package.name}: {manifest['id']} is already plugins/{owners[manifest['id']]}")
    if not picture or not (place / picture).exists():
        sys.exit(f"{package.name}: a plugin needs a thumbnail (16:9, 960x540)")
    description = manifest["description"]
    for language, words in (description.items() if isinstance(description, dict) else [("all", description)]):
        if not 1 <= len(words) <= 160:
            sys.exit(f"{package.name}: the description ({language}) has {len(words)} characters, 160 at most")
    entry = made.get(manifest["id"])
    if entry is None:
        about = json.loads((place / "about.json").read_text("utf-8"))
        about.pop("systems", None)
        for needed in ("author", "homepage", "license"):
            if not about.get(needed):
                sys.exit(f"{package.name}: about.json has no {needed}")
        if source:
            about["source"] = {"repository": source["repository"], "commit": source["commit"]}
            shutil.copyfile(place / picture, root / "plugins" / name / picture)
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
