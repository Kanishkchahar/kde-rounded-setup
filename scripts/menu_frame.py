"""Preserve the native asset shared by Plasma menus and combo boxes."""
import gzip
from pathlib import Path
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET


MENU_FRAME = Path("solid/widgets/tooltip.svgz")
BUNDLED_FRAME = Path(__file__).resolve().parents[1] / "assets/plasma/Default-Rounded-Popups" / MENU_FRAME


def restore_menu_frame(theme):
    """Repair themes that were generated without Plasma's menu shadow prefix."""
    compressed = theme / MENU_FRAME
    plain = compressed.with_suffix(".svg")
    path = plain if plain.is_file() else compressed
    if not path.is_file():
        return  # Plasma inherits this asset from Breeze.
    artwork = path.read_bytes()
    if path == compressed:
        artwork = gzip.decompress(artwork)
    if any(element.get("id") == "shadow-center" for element in ET.fromstring(artwork)):
        return

    with tempfile.TemporaryDirectory(dir=compressed.parent) as directory:
        temporary = Path(directory) / compressed.name
        shutil.copyfile(BUNDLED_FRAME, temporary)
        temporary.replace(compressed)
    plain.unlink(missing_ok=True)


if __name__ == "__main__":
    restore_menu_frame(Path(sys.argv[1]))
