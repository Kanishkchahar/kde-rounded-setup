"""Query KWin and refresh the window effect after settings are saved."""
import shutil
import subprocess
import sys

EFFECT = "kwin4_effect_shapecorners"


# Qt's D-Bus client has different names on Arch, Fedora and Ubuntu.
QDBUS = next((candidate for candidate in ("qdbus6", "qdbus-qt6", "/usr/lib/qt6/bin/qdbus")
              if shutil.which(candidate)), "qdbus6")


def query(method, *args):
    try:
        result = subprocess.run([QDBUS, "org.kde.KWin", "/Effects",
                                 "org.kde.kwin.Effects." + method, *args],
                                capture_output=True, text=True, timeout=3)
        return result.stdout.strip() if result.returncode == 0 else None
    except (OSError, subprocess.TimeoutExpired):
        return None


def window_effect_loaded():
    return query("isEffectLoaded", EFFECT) == "true"


def refresh_windows():
    if not window_effect_loaded():
        query("loadEffect", EFFECT)
        if not window_effect_loaded():
            return False
    return query("reconfigureEffect", EFFECT) not in (None, "false")


def status():
    if not shutil.which(QDBUS):
        return "KWin status unknown (qdbus6 missing)"
    if window_effect_loaded():
        return "Rounded Corners running"
    supported = query("isEffectSupported", EFFECT)
    if supported == "true":
        return "Rounded Corners supported, not loaded"
    if supported == "false":
        return "Rounded Corners unavailable or unsupported"
    return "KWin status unknown (desktop session unavailable)"


if __name__ == "__main__":
    print(QDBUS if sys.argv[1:] == ["client"] else status())
