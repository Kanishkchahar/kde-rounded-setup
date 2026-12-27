#!/usr/bin/env python3
"""Validate the theme assets and report KDE compatibility."""
import argparse
import gzip
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument("--theme", type=Path, default=ROOT / "assets/plasma/Default-Rounded-Popups")
parser.add_argument("--assets-only", action="store_true")
parser.add_argument("--dialogs-only", action="store_true")
parser.add_argument("--preview", type=Path, metavar="PNG")
args = parser.parse_args()
errors = []
tiles = ("topleft", "top", "topright", "left", "center", "right",
         "bottomleft", "bottom", "bottomright")


def inspect(path, prefixes):
    try:
        if not path.exists() and path.with_suffix(".svg").exists():
            path = path.with_suffix(".svg")
        root = ET.fromstring(gzip.decompress(path.read_bytes()) if path.suffix == ".svgz" else path.read_bytes())
        ids = {element.get("id") for element in root.iter()}
        for prefix in prefixes:
            for tile in tiles:
                name = prefix + tile
                if name not in ids:
                    errors.append(f"{path}: missing {name}")
        # Native Breeze tabbar/viewitem assets may intentionally tile borders.
        if not args.dialogs_only and "hint-stretch-borders" not in ids and path.name not in ("viewitem.svgz", "tabbar.svgz"):
            errors.append(f"{path}: missing border stretch hint")
    except (OSError, ValueError, ET.ParseError) as exc:
        errors.append(f"{path}: {exc}")


for relative in ("dialogs/background.svgz", "translucent/dialogs/background.svgz",
                 "solid/dialogs/background.svgz", "opaque/dialogs/background.svgz"):
    inspect(args.theme / relative, ["", "mask-"])
if not args.dialogs_only:
    inspect(args.theme / "widgets/plasmoidheading.svgz", ["header-", "footer-"])
    inspect(args.theme / "widgets/tabbar.svgz", ["north-active-tab-", "south-active-tab-"])
    inspect(args.theme / "widgets/viewitem.svgz", ["selected-", "hover-"])

if not args.assets_only:
    for command in ("plasmashell", "plasma-apply-desktoptheme", "kreadconfig6", "kwriteconfig6"):
        if not shutil.which(command):
            errors.append("Missing command: " + command)
    if shutil.which("plasmashell"):
        version = subprocess.run(["plasmashell", "--version"], capture_output=True, text=True).stdout.strip()
        print(version)
        match = re.search(r"(\d+)\.(\d+)", version)
        if not match or int(match.group(1)) < 6:
            errors.append("Plasma 6 or newer is required.")
    print("KWin rounding remains optional and requires a compatible effect.")

if errors:
    print("\n".join(errors), file=sys.stderr)
    sys.exit(1)
print("Theme assets passed.")
if args.preview:
    subprocess.run([sys.executable, str(ROOT / "scripts/render-preview.py"),
                    str(args.theme.resolve()), str(args.preview.resolve())], check=True)
