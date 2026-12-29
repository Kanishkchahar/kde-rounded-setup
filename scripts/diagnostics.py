"""Local, shareable installation summary. Omit paths, app names and window titles."""
import json
import os
from pathlib import Path
import re
import subprocess

from compatibility import QDBUS, status, query
from master import STATE, CONFIG, THEME, active_theme, PAUSED, read


def version(command):
    try:
        result = subprocess.run([command, "--version"], capture_output=True, timeout=4, text=True)
        match = re.search(r"\d+\.\d+(?:\.\d+)?", result.stdout)
        return match[0] if match else "unknown"
    except (OSError, subprocess.SubprocessError):
        return "unavailable"


def thumbnail_support():
    """Ask the live KWin module instead of inferring support from installed files."""
    command = [QDBUS, "org.kde.KWin", "/ShapeCornersEffect"]
    try:
        methods = subprocess.check_output(command, stderr=subprocess.DEVNULL,
                                          timeout=3, text=True)
        if "thumbnailEffects()" not in methods:
            if "get_window_titles()" in methods:
                return "Older plugin loaded. Sign out and back in after updating."
            return None
        effects = subprocess.check_output(command + ["org.kde.kwin.ShapeCorners.WindowManager.thumbnailEffects"],
                                          stderr=subprocess.DEVNULL, timeout=3, text=True)
        return [name for name in effects.splitlines() if name in ("overview", "windowview")]
    except (OSError, subprocess.SubprocessError):
        return None


def blur_support(method):
    """Ask the loaded effect which blur features it supports."""
    try:
        value = subprocess.check_output(
            [QDBUS, "org.kde.KWin", "/ShapeCornersEffect",
             "org.kde.kwin.ShapeCorners.WindowManager." + method],
            stderr=subprocess.DEVNULL, timeout=3, text=True).strip()
        return {"true": True, "false": False}.get(value)
    except (OSError, subprocess.SubprocessError):
        return None


def plasma_only_blur():
    try:
        return read(("kwinrc", "Round-Corners", "PlasmaOnlyBlur")) == "true"
    except (OSError, subprocess.SubprocessError):
        return None


def popup_blur():
    theme = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share")) / "plasma/desktoptheme" / THEME
    if not theme.is_dir():
        return None
    try:
        value = read((theme / "plasmarc", "BlurBehindEffect", "enabled"))
        return value not in ("false", "0", "no", "off")
    except (OSError, subprocess.SubprocessError):
        return None


def report():
    try:
        active = active_theme() == THEME
    except (OSError, ValueError, subprocess.SubprocessError):
        active = None
    return {"Plasma": version("plasmashell"), "KWin": version("kwin_wayland"),
            "session": os.getenv("XDG_SESSION_TYPE","unknown"), "effect": status(),
            "thumbnailSupport": thumbnail_support(),
            "blurRadiusSupport": blur_support("supportsBlurRadius"),
            "plasmaBlurSupport": blur_support("supportsPlasmaBlur"),
            "plasmaOnlyBlur": plasma_only_blur(),
            "popupBlurRequested": popup_blur(),
            "blurLoaded": query("isEffectLoaded","blur"), "roundedTheme": active,
            "setupIncomplete": (STATE/"setup-incomplete").is_file(),
            "paused": PAUSED.exists(), "notificationInstall": (STATE/"user-notifications.json").is_file(),
            "scheduled": (STATE/"schedule.json").is_file(),
            "colorWatcher": (CONFIG/"systemd/user/default.target.wants/kde-rounded-colors.path").is_symlink()}


if __name__ == "__main__":
    print(json.dumps(report(), indent=2))
