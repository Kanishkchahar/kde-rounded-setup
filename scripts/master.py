"""Keep the Desktop Effects switch and the managed Plasma appearance in sync."""
import fcntl
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
from contextlib import contextmanager

from compatibility import QDBUS, EFFECT, query

CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
STATE = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
RECORD = STATE / "settings.json"
PAUSED = STATE / "paused.json"
THEME = "Default-Rounded-Popups"
PLUGIN = ("kwinrc", "Plugins", EFFECT + "Enabled")
BLUR = ("kwinrc", "Plugins", "blurEnabled")
MOTION = ("kdeglobals", "KDE", "AnimationDurationFactor")


@contextmanager
def locked():
    STATE.mkdir(parents=True, exist_ok=True)
    with (STATE / "appearance.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        yield


def read(key):
    file, group, field = key
    result = subprocess.check_output(["kreadconfig6", "--file", str(CONFIG / file),
                                      "--group", group, "--key", field, "--default", "__MISSING__"],
                                     text=True, timeout=5).strip()
    return None if result == "__MISSING__" else result


def write(key, value):
    file, group, field = key
    subprocess.run(["kwriteconfig6", "--file", str(CONFIG / file), "--group", group, "--key", field,
                    "--notify", "--delete" if value is None else value], check=True, timeout=5)


def enabled():
    # KWin removes the key when restoring the plugin's enabled-by-default state.
    return read(PLUGIN) not in ("false", "0", "no", "off")


def active_theme():
    output = subprocess.check_output(["plasma-apply-desktoptheme", "--list-themes"], text=True,
                                     env=dict(os.environ, LC_ALL="C"), timeout=8)
    names = re.findall(r"^[ \t]*\*[ \t]*(.+?)[ \t]+\(current theme for this Plasma session\)[ \t]*$", output, re.M)
    if len(names) != 1 or "/" in names[0] or names[0] in (".", "..") or names[0].startswith("-"):
        raise ValueError("Could not identify the current Plasma style.")
    return names[0]


def switch_theme(name):
    subprocess.run(["plasma-apply-desktoptheme", name], check=True, timeout=12, stdout=subprocess.DEVNULL)


def sync_appearance(turn_on):
    """Only restore values owned by this install. Keep unrelated KDE changes."""
    if not RECORD.exists() or PAUSED.exists() != turn_on:
        return
    saved = json.loads(RECORD.read_text())
    original = {tuple(row[:3]): row[3] for row in saved["values"]}
    if PLUGIN not in original:
        return  # A theme-only installation has its own independent lifecycle.
    if turn_on:
        pause = json.loads(PAUSED.read_text())
    else:
        pause = {"theme": None, "values": []}
        if (STATE / "preset.json").exists() and active_theme() == THEME:
            pause["theme"] = saved["theme"]
        for key in (BLUR, MOTION):
            if key in original:
                pause["values"].append([*key, read(key), original[key]])

    # Another theme or global preference chosen while paused takes precedence.
    change_theme = pause["theme"] and (not turn_on or active_theme() == pause["theme"])
    changed = []
    try:
        if change_theme:
            switch_theme(THEME if turn_on else pause["theme"])
        for file, group, field, on_value, off_value in pause["values"]:
            key = (file, group, field)
            if key not in (BLUR, MOTION):
                raise ValueError("Unknown global setting in pause record.")
            before, after = (off_value, on_value) if turn_on else (on_value, off_value)
            if before == after or read(key) != before:
                continue
            write(key, after)
            changed.append((key, before))
        if turn_on:
            PAUSED.unlink()
        else:
            temp = PAUSED.with_suffix(".tmp")
            temp.write_text(json.dumps(pause, indent=2))
            temp.replace(PAUSED)
    except Exception:
        for key, value in reversed(changed):
            write(key, value)
        if change_theme:
            switch_theme(pause["theme"] if turn_on else THEME)
        raise

    if any(key == BLUR for key, _ in changed):
        # Re-read the config when the original value was unset (KWin default).
        try:
            value = read(BLUR)
            if value is None:
                subprocess.run([QDBUS, "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure"],
                               capture_output=True, timeout=5, check=True)
            else:
                query("loadEffect" if value == "true" else "unloadEffect", "blur")
        except (OSError, subprocess.SubprocessError):
            print("Blur was saved but could not be refreshed in KWin.", file=sys.stderr)


def toggle(turn_on):
    before = read(PLUGIN)
    write(PLUGIN, "true" if turn_on else "false")
    try:
        if query("isEffectLoaded", EFFECT) != str(turn_on).lower():
            query("loadEffect" if turn_on else "unloadEffect", EFFECT)
        if query("isEffectLoaded", EFFECT) != str(turn_on).lower():
            raise ValueError("KWin could not switch Rounded Setup. Check Desktop Effects.")
        sync_appearance(turn_on)
    except Exception:
        write(PLUGIN, before)
        query("loadEffect" if enabled() else "unloadEffect", EFFECT)
        raise


if __name__ == "__main__":
    # A helper started from KWin does not have a normal application display.
    os.environ["QT_QPA_PLATFORM"] = "offscreen"
    try:
        command = sys.argv[1] if len(sys.argv) == 2 else ""
        if command == "sync":
            # The Desktop Effects page can commit kwinrc just after unloading.
            time.sleep(0.25)
        with locked():
            if command == "sync":
                initial = enabled()
                sync_appearance(initial)
                # A quick re-enable can overlap the first Plasma style change.
                if enabled() != initial:
                    sync_appearance(not initial)
            elif command in ("on", "off"):
                toggle(command == "on")
            else:
                sys.exit("Use on, off or sync.")
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
