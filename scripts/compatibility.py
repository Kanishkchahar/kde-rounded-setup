"""Read-only KWin diagnostics, usable from the installer and settings."""
import shutil
import subprocess

EFFECT = "kwin4_effect_shapecorners"


def status():
    if not shutil.which("qdbus6"):
        return "KWin status unknown (qdbus6 missing)"
    def query(method, *args):
        result = subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                                 "org.kde.kwin.Effects." + method, *args],
                                capture_output=True, text=True, timeout=3)
        return result.stdout.strip() if result.returncode == 0 else None
    try:
        loaded = query("loadedEffects")
        if loaded and EFFECT in loaded.split():
            return "Rounded Corners running"
        supported = query("isEffectSupported", EFFECT)
        if supported == "true":
            return "Rounded Corners supported, not loaded"
        if supported == "false":
            return "Rounded Corners unavailable or unsupported"
    except (OSError, subprocess.TimeoutExpired):
        pass
    return "KWin status unknown (desktop session unavailable)"


if __name__ == "__main__":
    print(status())
