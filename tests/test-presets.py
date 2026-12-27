"""Exercise every popup finish; --render also checks pixels with QtSvg."""
import gzip
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

from menu_frame import MENU_FRAME

if "--render" in sys.argv:
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    from PySide6.QtCore import QRectF
    from PySide6.QtGui import QGuiApplication, QImage, QPainter
    from PySide6.QtSvg import QSvgRenderer
    app = QGuiApplication([])


def render_corners(path, radius, opacity, square=False):
    renderer = QSvgRenderer(str(path))
    assert renderer.isValid(), path
    for scale in (1, 1.25, 1.5, 1.75, 2):
        size = round(radius * scale)
        for side in ("top", "bottom", "left", "right"):
            mask = QImage(size, size, QImage.Format_ARGB32)
            mask.fill(0)
            painter = QPainter(mask)
            renderer.render(painter, "mask-" + side, QRectF(0, 0, size, size))
            painter.end()
            # Check the outer pixel and the join with the center tile.
            def alpha(offset):
                if side in ("right", "bottom"):
                    offset = size - 1 - offset
                point = (offset, size // 2) if side in ("left", "right") else (size // 2, offset)
                return mask.pixelColor(*point).alpha()
            assert alpha(0) == (255 if square else 0), (path, side, scale)
            assert alpha(round(2 * scale)) == alpha(size - 1) == 255
        for corner in ("topleft", "topright", "bottomleft", "bottomright"):
            images = []
            for prefix in ("", "mask-"):
                image = QImage(size, size, QImage.Format_ARGB32)
                image.fill(0)
                painter = QPainter(image)
                renderer.render(painter, prefix + corner, QRectF(0, 0, size, size))
                painter.end()
                images.append(image)
            visible, mask = images
            # Normalize all four corners to top-left orientation.
            def color(image, x, y):
                return image.pixelColor(size - 1 - x if "right" in corner else x,
                                        size - 1 - y if "bottom" in corner else y)
            def pixel(image, x, y):
                return color(image, x, y).alpha()
            if square:
                assert pixel(mask, 0, 0) == 255
                assert abs(pixel(visible, 0, 0)-round(255*opacity)) <= 1
            else:
                assert pixel(visible, 0, 0) == pixel(mask, 0, 0) == 0, (path, corner, scale)
            assert pixel(mask, size - 2, size - 2) == 255
            assert abs(pixel(visible, size - 2, size - 2) - round(255 * opacity)) <= 1
            fill = color(visible, size - 2, size - 2).getRgb()[:3]
            for y in range(size):
                for x in range(size):
                    coverage = pixel(mask, x, y)
                    edge = color(visible, x, y)
                    # KSvg's binary blur region includes even one unit of mask
                    # alpha. It must never reach a faint antialiased pixel.
                    if coverage:
                        assert edge.alpha() >= round(255 * opacity) - 3, (path, corner, scale, x, y)
                    # Guard against shrinking the mask too far into the frame.
                    if (size-x)**2 + (size-y)**2 <= (size-1.5*scale)**2:
                        assert coverage >= 250, (path, corner, scale, x, y)
                    if 0 < edge.alpha() <= 128 * opacity:
                        # Compare in premultiplied space to account for 8-bit rounding on the edge.
                        difference = max(abs(a - b) for a, b in zip(edge.getRgb()[:3], fill))
                        assert difference * edge.alphaF() <= 3, (path, corner, scale, x, y)


root = Path(__file__).resolve().parents[1]
source = root / "assets/plasma/Default-Rounded-Popups"
with tempfile.TemporaryDirectory() as tmp:
    for size, radius in (("small", 12), ("medium", 18), ("large", 24)):
        for finish in ("solid", "glass"):
            theme = Path(tmp) / f"{size}-{finish}"
            shutil.copytree(source, theme)
            subprocess.run([sys.executable, root / "scripts/adapt-colors.py", theme,
                            size, "system", finish], check=True)
            frames = list(theme.glob("**/dialogs/background.svgz"))
            tooltips = [path for path in theme.glob("**/widgets/tooltip.svgz") if path != theme / MENU_FRAME]
            assert len(frames) == 4 and len(tooltips) == 3
            assert (theme / MENU_FRAME).read_bytes() == (source / MENU_FRAME).read_bytes()
            for path in frames + tooltips:
                svg = ET.fromstring(gzip.decompress(path.read_bytes()))
                tiles = {item.get("id"): item for item in svg}
                for edge, axis in (("left", "width"), ("right", "width"), ("top", "height"), ("bottom", "height")):
                    padding = "6" if path.stem == "tooltip" else "8"
                    if path in frames and size == "large" and axis == "height":
                        padding = "10"
                    assert tiles[f"hint-{edge}-margin"].get(axis) == padding
                    run, bounds = tiles["mask-" + edge]
                    assert bounds.get("fill") == "none"
                    assert float(run.get(axis)) < float(bounds.get(axis))
                if path in frames:
                    height = 30 + sum(int(tiles[f"hint-{edge}-margin"].get("height"))
                                      for edge in ("top", "bottom"))
                    assert height > 2 * radius, (path, "compact KRunner", height, radius)
                tile_radius = radius * 2 / 3 if path.stem == "tooltip" else radius
                opacity = 0.84 if finish == "glass" and path.relative_to(theme).parts[0] not in (
                    "solid", "opaque") else 1
                for corner in ("topleft", "topright", "bottomleft", "bottomright"):
                    tile = tiles[corner]
                    mask = tiles["mask-" + corner]
                    scale = f"scale({tile_radius/16} {tile_radius/16})"
                    assert tile.get("transform") == scale
                    assert mask.get("transform").startswith(scale)
                    assert tile[0].get("d") == mask[0].get("d")
                    assert tile[1].get("class") == "ColorScheme-Text"
                    assert mask[0].get("transform") and mask[1].get("fill") == "none"
                for name in ("center", "top", "bottom", "left", "right", "topleft", "topright",
                             "bottomleft", "bottomright"):
                    assert f"opacity:{opacity}" in tiles[name].get("style")
                    assert "opacity" not in tiles["mask-" + name].get("style", "")
                if "--render" in sys.argv:
                    render_corners(path, tile_radius, opacity)
            print(f"{size} {finish}: dialog/tooltip variants, opacity and masks passed")

with tempfile.TemporaryDirectory() as tmp:
    for transparency in (0, 37, 100):
        theme = Path(tmp) / str(transparency)
        shutil.copytree(source, theme)
        subprocess.run([sys.executable, root / "scripts/adapt-colors.py", theme,
                        "large", "system", "glass", str(transparency)], check=True)
        for path in theme.glob("**/dialogs/background.svgz"):
            opacity = 1 if path.relative_to(theme).parts[0] in ("solid", "opaque") else (100-transparency)/100
            svg = ET.fromstring(gzip.decompress(path.read_bytes()))
            center = next(item for item in svg if item.get("id") == "center")
            assert f"opacity:{opacity:g}" in center.get("style")
            if "--render" in sys.argv:
                render_corners(path, 24, opacity)
        print(f"{transparency}% transparency: alpha, opaque variants and masks passed")

with tempfile.TemporaryDirectory() as tmp:
    theme = Path(tmp) / "square"
    shutil.copytree(source, theme)
    subprocess.run([sys.executable, root / "scripts/adapt-colors.py", theme,
                    "square", "system", "glass"], check=True)
    assert (theme / MENU_FRAME).read_bytes() == (source / MENU_FRAME).read_bytes()
    for path in [*theme.glob("**/dialogs/background.svgz"), *theme.glob("**/widgets/tooltip.svgz")]:
        if path == theme / MENU_FRAME:
            continue
        svg = ET.fromstring(gzip.decompress(path.read_bytes()))
        tiles = {item.get("id"): item for item in svg}
        for corner in ("topleft", "topright", "bottomleft", "bottomright"):
            assert tiles[corner][0].tag.endswith("rect")
            assert tiles["mask-"+corner][0].attrib == tiles[corner][0].attrib
        if "--render" in sys.argv:
            opacity = 1 if path.relative_to(theme).parts[0] in ("solid", "opaque") else 0.84
            render_corners(path, 12, opacity, square=True)
    print("square: all dialog/tooltip masks and opacity passed")

with tempfile.TemporaryDirectory() as tmp:
    theme = Path(tmp) / "independent"
    shutil.copytree(source, theme)
    for popup, tip in (("large", "square"), ("square", "small")):
        subprocess.run([sys.executable, root / "scripts/adapt-colors.py", theme,
                        popup, "system", "glass", "16", tip], check=True)
        for name, size in (("dialogs/background",popup), ("widgets/tooltip",tip)):
            frame = ET.fromstring(gzip.decompress((theme / (name+".svgz")).read_bytes()))
            corner = next(tile for tile in frame if tile.get("id") == "topleft")
            assert corner[0].tag.endswith("rect") == (size == "square")
        assert (theme / MENU_FRAME).read_bytes() == (source / MENU_FRAME).read_bytes()
