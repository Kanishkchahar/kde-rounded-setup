"""Save the original theme and settings as they are first changed."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
record = state / "settings.json"
theme = data / "plasma/desktoptheme/Default-Rounded-Popups"
original = state / "original-theme"

def run(*args):
    return subprocess.check_output(args, text=True).strip()

if sys.argv[1] == "save":
    state.mkdir(parents=True, exist_ok=True)
    if record.exists():
        saved = json.loads(record.read_text())
    else:
        listing = run("env", "LC_ALL=C", "plasma-apply-desktoptheme", "--list-themes")
        match = re.search(r"^\s*\*\s*(\S+)\s+\(current theme for this Plasma session\)", listing, re.M)
        previous = match.group(1) if match else "default"
        if theme.exists() and not original.exists():
            shutil.copytree(theme, original, symlinks=True)
        saved = {"theme": previous, "values": [], "original_theme": original.exists()}
    keys = set()
    if "glass" in sys.argv[2:]:
        keys.add(("kwinrc", "Plugins", "blurEnabled"))
    if "native" in sys.argv[2:]:
        keys.update(("kwinrc", "Round-Corners", key) for key in json.loads(sys.argv[3]))
    if "effect" in sys.argv[2:]:
        keys.update(("kwinrc", "Round-Corners", key) for key in ("Size", "InactiveCornerRadius"))
        keys.add(("kwinrc", "Plugins", "kwin4_effect_shapecornersEnabled"))
    if "motion" in sys.argv[2:]:
        keys.add(("kdeglobals", "KDE", "AnimationDurationFactor"))
    existing = {tuple(row[:3]) for row in saved["values"]}
    for file, group, key in sorted(keys - existing):
        value = run("kreadconfig6", "--file", str(config / file), "--group", group,
                    "--key", key, "--default", "__MISSING__")
        saved["values"].append([file, group, key, None if value == "__MISSING__" else value])
    temporary = record.with_suffix(".tmp")
    temporary.write_text(json.dumps(saved, indent=2))
    temporary.replace(record)
elif sys.argv[1] == "restore":
    if not record.exists():
        sys.exit("No saved installation state found.")
    saved = json.loads(record.read_text())
    stamp = str(time.time_ns())
    if saved.get("original_theme") and not original.exists():
        sys.exit("The saved original theme is missing; restore stopped.")
    removed = state / ("removed-theme-" + stamp)
    # Read all current values before moving the active style.
    def write(file, group, key, value):
        command = ["kwriteconfig6", "--file", str(config / file), "--group", group, "--key", key]
        subprocess.run(command + (["--delete"] if value is None else [value]), check=True)

    rollback = []
    for file, group, key, value in saved["values"]:
        old = run("kreadconfig6", "--file", str(config / file), "--group", group,
                  "--key", key, "--default", "__MISSING__")
        rollback.append((file, group, key, None if old == "__MISSING__" else old))
    if theme.exists():
        shutil.move(str(theme), str(removed))
    attempted = 0
    try:
        if saved.get("original_theme"):
            shutil.copytree(original, theme, symlinks=True)
        subprocess.run(["plasma-apply-desktoptheme", saved["theme"]], check=True)
        for attempted, row in enumerate(saved["values"], 1):
            write(*row)
    except (OSError, subprocess.CalledProcessError) as error:
        if theme.exists():
            shutil.move(str(theme), str(state / ("failed-restore-" + stamp)))
        if removed.exists():
            shutil.move(str(removed), str(theme))
            subprocess.run(["plasma-apply-desktoptheme", theme.name], check=False)
        for row in reversed(rollback[:attempted]):
            write(*row)
        sys.exit(f"Restore failed. The saved settings were retained for retry. {error}")
    (state / "preset.json").unlink(missing_ok=True)
    if shutil.which("qdbus6"):
        subprocess.run(["qdbus6", "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    record.rename(state / ("restored-" + stamp + ".json"))
    if original.exists():
        shutil.move(str(original), str(state / ("original-theme-" + stamp)))
    print("Previous style and managed settings restored.")
else:
    sys.exit("Use save or restore.")
