"""Exercise the installer transformation without touching desktop settings."""
import gzip
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
source = root / "plasma/Default-Rounded-Popups"
with tempfile.TemporaryDirectory() as tmp:
    for size, radius in (("small", 12), ("medium", 18), ("large", 24)):
        theme = Path(tmp) / size
        shutil.copytree(source, theme)
        subprocess.run([sys.executable, root / "scripts/adapt-colors.py", theme,
                        size, "system"], check=True)
        frames = list(theme.glob("**/dialogs/background.svgz"))
        assert len(frames) == 4
        for path in frames:
            svg = ET.fromstring(gzip.decompress(path.read_bytes()))
            tiles = {item.get("id"): item for item in svg}
            for corner in ("topleft", "topright", "bottomleft", "bottomright"):
                tile = tiles[corner]
                mask = tiles["mask-" + corner]
                scale = f"scale({radius/16} {radius/16})"
                assert tile.get("transform") == scale
                assert mask.get("transform").startswith(scale)
                assert tile[0].get("d") == mask[0].get("d")
                assert tile[1].get("class") == "ColorScheme-Text"
                assert len(mask) == 1
        print(f"{size}: {radius}px corners and masks passed")
