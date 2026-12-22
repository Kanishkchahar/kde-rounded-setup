"""Adapt the personal SVG palette to the current KDE window colors."""
import gzip
from pathlib import Path
import subprocess
import sys
import xml.etree.ElementTree as ET

theme = Path(sys.argv[1])


def color(group, key, fallback):
    value = subprocess.check_output(
        ["kreadconfig6", "--file", "kdeglobals", "--group", group,
         "--key", key, "--default", ""], text=True
    ).strip()
    try:
        rgb = tuple(int(v) for v in value.split(",")[:3])
        if len(rgb) == 3 and all(0 <= v <= 255 for v in rgb):
            return rgb
    except ValueError:
        pass
    return fallback


def hex_color(rgb):
    return "#" + "".join(f"{v:02x}" for v in rgb)


window = color("Colors:Window", "BackgroundNormal", (34, 38, 39))
accent = color("Colors:Selection", "BackgroundNormal", (196, 167, 231))
muted = tuple(round(x * .88 + y * .12) for x, y in zip(window, accent))
ET.register_namespace("", "http://www.w3.org/2000/svg")
for name in ("plasmoidheading", "tabbar"):
    path = theme / "widgets" / f"{name}.svgz"
    root = ET.fromstring(gzip.decompress(path.read_bytes()))
    for element in root.iter():
        if name == "plasmoidheading" and (element.get("id") or "").startswith("header-"):
            element.set("fill", hex_color(window))
        if name == "tabbar":
            if element.get("fill") == "#383340":
                element.set("fill", hex_color(muted))
            elif element.get("fill") == "#c4a7e7":
                element.set("fill", hex_color(accent))
    path.write_bytes(gzip.compress(ET.tostring(root, encoding="utf-8", xml_declaration=True)))
