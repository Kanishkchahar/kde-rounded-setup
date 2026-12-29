"""Save the original theme and settings as they are first changed."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

from compatibility import QDBUS
from master import active_theme

config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
record = state / "settings.json"
theme = data / "plasma/desktoptheme/Default-Rounded-Popups"
original = state / "original-theme"

def run(*args):
    return subprocess.check_output(args, text=True).removesuffix("\n")

def read_value(file, group, key, directory=config):
    value = run("kreadconfig6", "--file", str(directory / file), "--group", group,
                "--key", key, "--default", "__MISSING__")
    return None if value == "__MISSING__" else value

def write_value(file, group, key, value):
    command = ["kwriteconfig6", "--file", str(config / file), "--group", group, "--key", key]
    subprocess.run(command + (["--delete"] if value is None else ["--", value]), check=True)

def managed_keys(options, window_keys=()):
    keys = set()
    if "glass" in options:
        keys.add(("kwinrc", "Plugins", "blurEnabled"))
        keys.add(("kwinrc", "Round-Corners", "PlasmaOnlyBlur"))
    if "effect" in options:
        keys.update(("kwinrc", "Round-Corners", key) for key in ("Size", "InactiveCornerRadius"))
        keys.add(("kwinrc", "Plugins", "kwin4_effect_shapecornersEnabled"))
    if "motion" in options:
        keys.add(("kdeglobals", "KDE", "AnimationDurationFactor"))
    keys.update(("kwinrc", "Round-Corners", key) for key in window_keys)
    return keys

def reload_kwin():
    if shutil.which(QDBUS):
        subprocess.run([QDBUS, "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)

install_records = ("settings.json", "preset.json", "surfaces.json", "paused.json")

if sys.argv[1] == "current-style":
    try:
        print(active_theme())
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        sys.exit(f"Cannot identify the current Plasma style. {error}")
elif sys.argv[1] == "save":
    state.mkdir(parents=True, exist_ok=True)
    if record.exists():
        saved = json.loads(record.read_text())
    else:
        try:
            previous = active_theme()
        except (ValueError, OSError, subprocess.SubprocessError) as error:
            sys.exit(f"Cannot save the current Plasma style. {error}")
        if theme.exists() and not original.exists():
            shutil.copytree(theme, original, symlinks=True)
        saved = {"theme": previous, "values": [], "original_theme": original.exists()}
    options = sys.argv[2:]
    keys = managed_keys(options, json.loads(options[1]) if options[:1] == ["native"] else ())
    existing = {tuple(row[:3]) for row in saved["values"]}
    for file, group, key in sorted(keys - existing):
        saved["values"].append([file, group, key, read_value(file, group, key)])
    temporary = record.with_suffix(".tmp")
    temporary.write_text(json.dumps(saved, indent=2))
    temporary.replace(record)
elif sys.argv[1] == "snapshot-install":
    backup = Path(sys.argv[2])
    keys = managed_keys(sys.argv[4:], json.loads(sys.argv[3]))
    backup.mkdir()
    for name in install_records:
        if (state / name).exists():
            shutil.copy2(state / name, backup / name)
    for file in {file for file, _, _ in keys}:
        if (config / file).exists():
            shutil.copy2(config / file, backup / file)
    (backup / "snapshot.json").write_text(json.dumps(dict(keys=sorted(keys), original=original.exists())))
elif sys.argv[1] == "rollback-install":
    backup = Path(sys.argv[2])
    snapshot = json.loads((backup / "snapshot.json").read_text())
    errors = []
    configuration_changed = False
    for file, group, key in snapshot["keys"]:
        try:
            value = read_value(file, group, key, directory=backup)
            if read_value(file, group, key) != value:
                write_value(file, group, key, value)
                configuration_changed = True
        except (OSError, subprocess.CalledProcessError) as error:
            errors.append(str(error))
    for name in install_records:
        try:
            if (backup / name).exists():
                temporary = (state / name).with_suffix(".tmp")
                shutil.copy2(backup / name, temporary)
                temporary.replace(state / name)
            else:
                (state / name).unlink(missing_ok=True)
        except OSError as error:
            errors.append(str(error))
    if not snapshot["original"] and original.exists():
        shutil.rmtree(original)
    if configuration_changed:
        reload_kwin()
    if errors:
        sys.exit("\n".join(errors))
elif sys.argv[1] == "restore":
    if not record.exists():
        sys.exit("No saved installation state found.")
    saved = json.loads(record.read_text())
    stamp = str(time.time_ns())
    if saved.get("original_theme") and not original.exists():
        sys.exit("The saved original theme is missing; restore stopped.")
    try:
        before_restore = active_theme()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Cannot identify the current style for rollback. {error}")
    removed = state / ("removed-theme-" + stamp)
    rollback = [(*key, read_value(*key)) for *key, _ in saved["values"]]
    if theme.exists():
        shutil.move(str(theme), str(removed))
    attempted = 0
    try:
        if saved.get("original_theme"):
            shutil.copytree(original, theme, symlinks=True)
        subprocess.run(["plasma-apply-desktoptheme", saved["theme"]], check=True)
        if active_theme() != saved["theme"]:
            raise ValueError("Plasma did not activate the saved style.")
        for attempted, row in enumerate(saved["values"], 1):
            write_value(*row)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        if theme.exists():
            shutil.move(str(theme), str(state / ("failed-restore-" + stamp)))
        if removed.exists():
            shutil.move(str(removed), str(theme))
        subprocess.run(["plasma-apply-desktoptheme", before_restore], check=False)
        for row in reversed(rollback[:attempted]):
            write_value(*row)
        sys.exit(f"Restore failed. The saved settings were retained for retry. {error}")
    for name in ("preset.json", "surfaces.json", "paused.json", "rounded-style-active"):
        (state / name).unlink(missing_ok=True)
    reload_kwin()
    record.rename(state / ("restored-" + stamp + ".json"))
    if original.exists():
        shutil.move(str(original), str(state / ("original-theme-" + stamp)))
    print("Previous style and managed settings restored.")
else:
    sys.exit("Use save or restore.")
