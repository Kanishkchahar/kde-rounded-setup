"""Save and restore only the KDE settings managed by this installer."""
import configparser
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

root = Path(__file__).resolve().parent.parent
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
record = state / "settings.json"
theme = data / "plasma/desktoptheme/Default-Rounded-Popups"


def run(*args):
    return subprocess.check_output(args, text=True).strip()


if sys.argv[1] == "save":
    if record.exists():
        sys.exit(0)
    state.mkdir(parents=True, exist_ok=True)
    listing = run("plasma-apply-desktoptheme", "--list-themes")
    match = re.search(r"^\s*\*\s*(\S+)\s+\(current theme for this Plasma session\)", listing, re.M)
    previous = match.group(1) if match else "default"
    if previous == theme.name:
        previous = "default"
    cfg = configparser.ConfigParser(interpolation=None)
    cfg.optionxform = str
    cfg.read(root / "kwin-effect.ini")
    keys = {("kwinrc", group, key) for group in cfg.sections() for key in cfg[group]}
    keys.update(("kwinrc", "Round-Corners", key) for key in ("Size", "InactiveCornerRadius"))
    keys.add(("kwinrc", "Plugins", "shapecornersEnabled"))
    keys.add(("kdeglobals", "KDE", "AnimationDurationFactor"))
    values = []
    for file, group, key in sorted(keys):
        value = run("kreadconfig6", "--file", str(config / file), "--group", group,
                    "--key", key, "--default", "__MISSING__")
        values.append([file, group, key, None if value == "__MISSING__" else value])
    record.write_text(json.dumps({"theme": previous, "values": values}, indent=2))
elif sys.argv[1] == "restore":
    if not record.exists():
        sys.exit("No saved installation state found.")
    saved = json.loads(record.read_text())
    subprocess.run(["plasma-apply-desktoptheme", saved["theme"]], check=True)
    for file, group, key, value in saved["values"]:
        command = ["kwriteconfig6", "--file", str(config / file), "--group", group, "--key", key]
        command += ["--delete"] if value is None else [value]
        subprocess.run(command, check=True)
    stamp = str(time.time_ns())
    if theme.exists():
        shutil.move(str(theme), str(state / ("removed-theme-" + stamp)))
    record.rename(state / ("restored-" + stamp + ".json"))
    print("Previous style and managed settings restored. Removed theme saved in", state)
else:
    sys.exit("Use save or restore.")
