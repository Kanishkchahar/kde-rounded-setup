"""Local, shareable installation summary. Omit paths, app names and window titles."""
import json
import os
from pathlib import Path
import re
import subprocess

from compatibility import status, query
from master import STATE, CONFIG, THEME, read, PAUSED


def version(command):
    try:
        result = subprocess.run([command, "--version"], capture_output=True, timeout=4, text=True)
        match = re.search(r"\d+\.\d+(?:\.\d+)?", result.stdout)
        return match[0] if match else "unknown"
    except (OSError, subprocess.SubprocessError):
        return "unavailable"


def report():
    try:
        active = read(("plasmarc", "Theme", "name")) == THEME
    except (OSError, subprocess.SubprocessError):
        active = None
    return {"Plasma": version("plasmashell"), "KWin": version("kwin_wayland"),
            "session": os.getenv("XDG_SESSION_TYPE","unknown"), "effect": status(),
            "blurLoaded": query("isEffectLoaded","blur"), "roundedTheme": active,
            "paused": PAUSED.exists(), "notificationInstall": (STATE/"user-notifications.json").is_file(),
            "scheduled": (STATE/"schedule.json").is_file(),
            "colorWatcher": (CONFIG/"systemd/user/default.target.wants/kde-rounded-colors.path").is_symlink()}


if __name__ == "__main__":
    print(json.dumps(report(), indent=2))
