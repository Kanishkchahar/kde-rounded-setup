"""Build the rounded theme from the previously selected Plasma style."""
import json
import os
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parent.parent
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
saved = json.loads((state / "settings.json").read_text())
name = saved["theme"]
directories = [data, *(Path(p) for p in os.environ.get("XDG_DATA_DIRS", "/usr/local/share:/usr/share").split(":"))]
if name == "Default-Rounded-Popups":
    source = state / "original-theme"
else:
    source = next((p / "plasma/desktoptheme" / name for p in directories
                   if (p / "plasma/desktoptheme" / name).is_dir()), None)
if source is None or not source.is_dir():
    sys.exit("Cannot find the previous Plasma theme; installation stopped.")
destination = Path(sys.argv[1])
shutil.copytree(source, destination)
bundled = root / "assets/plasma/Default-Rounded-Popups"
shutil.copy2(bundled / "metadata.json", destination / "metadata.json")
# Some styles inherit these frames from Breeze.
for relative in ("dialogs/background", "opaque/dialogs/background",
                 "solid/dialogs/background", "translucent/dialogs/background",
                 "widgets/tooltip", "solid/widgets/tooltip", "translucent/widgets/tooltip",
                 "opaque/widgets/tooltip", "widgets/plasmoidheading"):
    if any((destination / relative).with_suffix(ext).exists() for ext in (".svg", ".svgz")):
        continue
    fallback = next((p / "plasma/desktoptheme/default" / (relative + ext)
                     for p in directories for ext in (".svgz", ".svg")
                     if (p / "plasma/desktoptheme/default" / (relative + ext)).is_file()), None)
    # Breeze itself can omit inherited compositor variants. Use our complete
    # frame set as the last fallback so validation and rounding still cover them.
    if fallback is None:
        fallback = bundled / (relative + ".svgz")
    if fallback:
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(fallback, target.with_suffix(fallback.suffix))
