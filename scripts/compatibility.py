"""Query KWin and refresh the window effect after settings are saved."""
import shutil
import subprocess

EFFECT = "kwin4_effect_shapecorners"


def query(method, *args):
    try:
        result = subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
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
    if not shutil.which("qdbus6"):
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
    print(status())
