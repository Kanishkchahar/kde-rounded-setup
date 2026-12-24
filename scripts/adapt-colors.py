"""Scale popup SVGs and optionally apply a named accent preset."""
import gzip
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

theme = Path(sys.argv[1])


def hex_color(rgb):
    return "#" + "".join(f"{v:02x}" for v in rgb)


accent_preset = sys.argv[3]
accent = {"lavender": (196, 167, 231), "blue": (100, 160, 235),
          "neutral": (150, 150, 150)}.get(accent_preset)
ET.register_namespace("", "http://www.w3.org/2000/svg")
# Keep KDE's ColorScheme-Highlight roles intact in the default "system" mode.
# Plasma resolves those roles from the active color scheme and accent setting.
# The optional named presets replace the role with a fixed color.
if accent is not None:
    for path in theme.glob("widgets/*.svgz"):
        root = ET.fromstring(gzip.decompress(path.read_bytes()))
        changed = False
        for element in root.iter():
            if element.get("class") != "ColorScheme-Highlight":
                continue
            element.attrib.pop("class")
            element.set("color", hex_color(accent))
            style = element.get("style")
            if style:
                element.set("style", style.replace("currentColor", hex_color(accent)))
            for attribute in ("fill", "stop-color", "color"):
                if element.get(attribute) == "currentColor":
                    element.set(attribute, hex_color(accent))
            if not any(element.get(attribute) for attribute in ("fill", "stop-color", "color", "style")):
                element.set("fill", hex_color(accent))
            changed = True
        if changed:
            path.write_bytes(gzip.compress(ET.tostring(root, encoding="utf-8", xml_declaration=True)))

# Scale the SVG's natural size while retaining its coordinate system.
scale = {"small": .75, "medium": 1.125, "large": 1.25}[sys.argv[2]]
for path in [*theme.glob("**/dialogs/background.svgz"),
             theme / "widgets/plasmoidheading.svgz"]:
    root = ET.fromstring(gzip.decompress(path.read_bytes()))
    _, _, width, height = map(float, root.attrib["viewBox"].split())
    root.set("width", str(width * scale))
    root.set("height", str(height * scale))
    if path.parent.name == "dialogs":
        inset = 1
        margin_attributes = {
            "hint-top-margin": ("height", inset),
            "hint-bottom-margin": ("y", -inset, "height", inset),
            "hint-left-margin": ("width", inset),
            "hint-right-margin": ("x", -inset, "width", inset),
        }
        for element in root.iter():
            values = margin_attributes.get(element.get("id"))
            if values:
                for attribute, delta in zip(values[::2], values[1::2]):
                    element.set(attribute, str(float(element.get(attribute, "0")) + delta))
    path.write_bytes(gzip.compress(ET.tostring(root, encoding="utf-8", xml_declaration=True)))
