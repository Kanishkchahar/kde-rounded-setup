"""Scale popup SVGs and optionally apply a named accent preset."""
import gzip
import re
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

from menu_frame import MENU_FRAME, restore_menu_frame

theme = Path(sys.argv[1])
restore_menu_frame(theme)


def hex_color(rgb):
    return "#" + "".join(f"{v:02x}" for v in rgb)


accent_preset = sys.argv[3]
accent = {"lavender": (196, 167, 231), "blue": (100, 160, 235),
          "neutral": (150, 150, 150)}.get(accent_preset)
if re.fullmatch(r"#[0-9a-fA-F]{6}", accent_preset):
    accent = bytes.fromhex(accent_preset[1:])
glass = sys.argv[4:5] == ["glass"]
transparency = int(sys.argv[5]) if len(sys.argv) > 5 else 16
if not 0 <= transparency <= 100:
    sys.exit("Transparency must be between 0 and 100.")
opacity = f"{(100 - transparency) / 100:g}"
ET.register_namespace("xlink", "http://www.w3.org/1999/xlink")
ET.register_namespace("", "http://www.w3.org/2000/svg")
# Keep KDE's ColorScheme-Highlight roles intact in the default "system" mode.
# Plasma resolves those roles from the active color scheme and accent setting.
# The optional named presets replace the role with a fixed color.
if accent is not None:
    for path in theme.glob("**/widgets/*.svg*"):
        if path.suffix not in (".svg", ".svgz"):
            continue
        compressed = path.suffix == ".svgz"
        root = ET.fromstring(gzip.decompress(path.read_bytes()) if compressed else path.read_bytes())
        changed = False
        for element in root.iter():
            if element.get("class", "").strip() not in (
                    "ColorScheme-Highlight", "ColorScheme-ButtonFocus", "ColorScheme-ViewFocus",
                    "ColorScheme-ButtonHover", "ColorScheme-ViewHover"):
                continue
            element.attrib.pop("class")
            element.set("color", hex_color(accent))
            style = element.get("style")
            if style:
                element.set("style", style.replace("currentColor", hex_color(accent)))
            for attribute in ("fill", "stop-color", "stroke"):
                if element.get(attribute) == "currentColor":
                    element.set(attribute, hex_color(accent))
            if not any(element.get(attribute) for attribute in ("fill", "stop-color", "color", "style")):
                element.set("fill", hex_color(accent))
            changed = True
        if changed:
            output = ET.tostring(root, encoding="utf-8", xml_declaration=True)
            path.write_bytes(gzip.compress(output, mtime=0) if compressed else output)

# Resize the frame borders while preserving native center tiles, margins,
# palette roles, gradients and the one-pixel header/footer dividers.
from xml.dom import minidom


def inset_frame_mask(document, tile, name, scale):
    """Keep KWin's binary blur region inside the antialiased frame."""
    # KSvg includes every nonzero mask pixel, even a barely covered one.
    # Keep the same inset on the straight runs. A one-pixel offset in
    # KRunner otherwise exposes a saturated line between the corner tiles.
    # Transparent bounds keep KSvg from stretching the mask back to fit.
    inset = 1.25 / scale
    if name in ("left", "right", "top", "bottom"):
        edge = tile.getElementsByTagName("rect")[0]
        bounds = edge.cloneNode(False)
        bounds.setAttribute("fill", "none")
        tile.appendChild(bounds)
        axis, length = ("x", "width") if name in ("left", "right") else ("y", "height")
        if name in ("left", "top"):
            edge.setAttribute(axis, str(inset))
        edge.setAttribute(length, str(16 - inset))
        return
    x = 16 if "left" in name else 48
    y = 16 if "top" in name else 48
    shrink = 1 - inset / 16
    arc = tile.getElementsByTagName("path")[0]
    arc.setAttribute("transform", f"translate({x} {y}) scale({shrink}) translate({-x} {-y})")
    bounds = document.createElement("rect")
    bounds.setAttribute("x", "0" if x == 16 else "48")
    bounds.setAttribute("y", "0" if y == 16 else "48")
    bounds.setAttribute("width", "16")
    bounds.setAttribute("height", "16")
    bounds.setAttribute("fill", "none")
    tile.appendChild(bounds)


def add_rim(document, tile, name, scale):
    """Draw a one-pixel rim inside the antialiased silhouette."""
    outer = 1 / scale
    inner = 2 / scale
    # Coordinates in the 64-unit dialog template, before border scaling.
    edges = {
        "top": f"M16 {outer} H48 V{inner} H16 Z",
        "bottom": f"M16 {64-outer} H48 V{64-inner} H16 Z",
        "left": f"M{outer} 16 V48 H{inner} V16 Z",
        "right": f"M{64-outer} 16 V48 H{64-inner} V16 Z",
    }
    if name in edges:
        curve = edges[name]
    else:
        left, top = "left" in name, "top" in name
        x, y = (16 if left else 48), (16 if top else 48)
        outer_x, inner_x = (outer, inner) if left else (64 - outer, 64 - inner)
        outer_y, inner_y = (outer, inner) if top else (64 - outer, 64 - inner)
        outer_radius, inner_radius = 16 - outer, 16 - inner
        sweep = int(x != y)
        curve = (f"M{x} {outer_y} A{outer_radius} {outer_radius} 0 0 {sweep} {outer_x} {y} "
                 f"H{inner_x} A{inner_radius} {inner_radius} 0 0 {1-sweep} {x} {inner_y} Z")
    rim = document.createElement("path")
    rim.setAttribute("class", "ColorScheme-Text")
    rim.setAttribute("d", curve)
    rim.setAttribute("style", "fill:currentColor;opacity:0.14")
    tile.appendChild(rim)


tooltip_size = sys.argv[6] if len(sys.argv) > 6 and sys.argv[6] != "follow" else sys.argv[2]
square_frames = []
frames = [
    path
    for pattern in ("**/dialogs/background.svg*", "**/widgets/tooltip.svg*", "widgets/plasmoidheading.svg*")
    for path in theme.glob(pattern)
    if path.suffix in (".svg", ".svgz") and path.with_suffix(".svgz") != theme / MENU_FRAME
]
for path in frames:
    compressed = path.suffix == ".svgz"
    tooltip = path.stem == "tooltip"
    size = tooltip_size if tooltip else sys.argv[2]
    factor = {"small": 2, "medium": 3, "large": 4, "square": 2}[size]
    if size == "square" and path.stem != "plasmoidheading":
        square_frames.append(path)
    is_dialog = path.parent.name == "dialogs" or tooltip
    translucent = glass and path.relative_to(theme).parts[0] not in ("opaque", "solid")
    if is_dialog:
        # Use one palette-aware frame for every compositor variant.
        # The blur mask stays just inside the visible corner tiles.
        template = Path(__file__).resolve().parents[1] / "assets/plasma/Default-Rounded-Popups/dialogs/background.svgz"
        document = minidom.parseString(gzip.decompress(template.read_bytes()))
        tile_scale = (4 if tooltip else 6) * factor / 16
    else:
        document = minidom.parseString(gzip.decompress(path.read_bytes()) if compressed else path.read_bytes())
        tile_scale = factor
    for element in document.getElementsByTagName("*"):
        # Calendar headers can request only top/bottom borders. In that mode
        # KSvg stretches the center to the sides, bypassing the corner tiles.
        # Let the popup supply the fill; keep heading layout and divider art.
        if not is_dialog and "ColorScheme-Background" in element.getAttribute("class").split():
            element.setAttribute("fill-opacity", "0")
            element.setAttribute("opacity", "0")
        name = element.getAttribute("id")
        if is_dialog and translucent and element.getAttribute("class") == "ColorScheme-Background":
            element.setAttribute("style", f"fill:currentColor;opacity:{opacity}")
        if is_dialog and name.startswith("hint-") and name.endswith("-margin"):
            # Compact KRunner has a 30 px search row. At 46 px total height
            # KSvg drops the lower mask corners because two 24 px tiles overlap.
            axis = "height" if name in ("hint-top-margin", "hint-bottom-margin") else "width"
            padding = 6 if tooltip else 8
            if not tooltip and size == "large" and axis == "height":
                padding = 10
            element.setAttribute(axis, str(padding))
        for prefix in ("header-", "footer-", "mask-"):
            name = name.removeprefix(prefix)
        if name not in ("topleft", "topright", "bottomleft", "bottomright", "left", "right", "top", "bottom"):
            continue
        if is_dialog and not element.getAttribute("id").startswith("mask-"):
            add_rim(document, element, name, tile_scale)
        elif is_dialog and size != "square":
            inset_frame_mask(document, element, name, tile_scale)
        sx = tile_scale if "left" in name or "right" in name else 1
        sy = tile_scale if "top" in name or "bottom" in name else 1
        if element.getAttribute("id").startswith(("header-bottom", "footer-top")):
            sy = 1
        transform = element.getAttribute("transform")
        element.setAttribute("transform", f"scale({sx} {sy}) {transform}".strip())
    output = document.toxml(encoding="utf-8")
    path.write_bytes(gzip.compress(output, mtime=0) if compressed else output)

# Keep frame margins usable while replacing only the curved corner geometry.
if square_frames:
    for path in square_frames:
        compressed = path.suffix == ".svgz"
        frame = ET.fromstring(gzip.decompress(path.read_bytes()) if compressed else path.read_bytes())
        for element in frame:
            name = element.get("id", "").removeprefix("mask-")
            if name not in ("topleft", "topright", "bottomleft", "bottomright"):
                continue
            for child in list(element): element.remove(child)
            ET.SubElement(element, "{http://www.w3.org/2000/svg}rect", x="0" if "left" in name else "48",
                          y="0" if "top" in name else "48", width="16", height="16")
        result = ET.tostring(frame)
        path.write_bytes(gzip.compress(result, mtime=0) if compressed else result)
