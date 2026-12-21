#!/usr/bin/env python3
"""make-manifest.py - writes bussola-latest.json for a release (run by
.github/workflows/release.yml, not by the program).

The manifest tells each copy of Bussola which files of this release belong
to its system and their SHA-256. Bussola builds the download addresses
itself from the fixed repository, the version and these file names, and
checks every file against its SHA-256 before installing (app/update/).

Usage: python3 scripts/make-manifest.py <folder with the release files> <notes output file>
"""
import datetime
import hashlib
import json
import os
import re
import sys

folder, notes_out = sys.argv[1], sys.argv[2]
text = open("common/include/bs_version.h", encoding="utf-8").read()
version = re.search(r'BUSSOLA_VERSION "([0-9.]+)"', text).group(1)


def sha(name):
    h = hashlib.sha256()
    with open(os.path.join(folder, name), "rb") as f:
        for block in iter(lambda: f.read(1 << 16), b""):
            h.update(block)
    return h.hexdigest()


def entry(name, install_as=""):
    if not os.path.exists(os.path.join(folder, name)):
        sys.exit(f"missing release file: {name}")
    e = {"name": name, "sha256": sha(name)}
    if install_as:
        e["install_as"] = install_as
    return e


# Release notes: this version's section of CHANGELOG.md.
changelog = open("CHANGELOG.md", encoding="utf-8").read()
m = re.search(r"^## " + re.escape(version) + r"\b.*?\n(.*?)(?=^## |\Z)", changelog, re.S | re.M)
notes = (m.group(1).strip() if m else "See the release page.")
open(notes_out, "w", encoding="utf-8").write(notes + "\n")
short = " ".join(line.strip("- ").strip() for line in notes.splitlines() if line.strip())
if len(short) > 450:
    short = short[:447].rsplit(" ", 1)[0] + "..."

targets = {
    "macos-arm64": {"files": [entry(f"Bussola-{version}-macOS-arm64.zip")]},
    "windows-x64": {"files": [entry(f"Bussola-{version}-windows-x64.exe", "Bussola.exe"),
                              entry(f"bussola-cli-{version}-windows-x64.exe", "bussola-cli.exe")]},
}
manifest = {
    "format": "bussola-release/1",
    "version": version,
    "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    "notes": short,
    "targets": targets,
}
with open(os.path.join(folder, "bussola-latest.json"), "w", encoding="utf-8") as f:
    json.dump(manifest, f, indent=2)
    f.write("\n")
with open(os.path.join(folder, "SHA256SUMS.txt"), "w", encoding="utf-8") as f:
    for name in sorted(os.listdir(folder)):
        if name != "SHA256SUMS.txt":
            f.write(f"{sha(name)}  {name}\n")
print(json.dumps(manifest, indent=2))
