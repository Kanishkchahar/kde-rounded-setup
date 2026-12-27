"""Refresh palette-derived theme assets when KDE colors change."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from looks import load_file
from master import THEME, PAUSED, active_theme, enabled, locked, read, switch_theme

root = Path(__file__).resolve().parent.parent
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
preset = state / "preset.json"
dest = data / "plasma/desktoptheme" / THEME
package = config / "kdedefaults/package"
marker = state / "rounded-style-active"


def package_stamp():
    try:
        return str(package.stat().st_mtime_ns)
    except FileNotFoundError:
        return "missing"


def remember(current, stamp):
    # An explicit Plasma Style change disarms recovery, including a manual
    # switch to Breeze. Re-selecting the rounded style arms it again.
    if current != THEME or PAUSED.exists() or not preset.exists() or not dest.is_dir():
        marker.unlink(missing_ok=True)
        return
    if marker.is_file() and marker.read_text() == stamp:
        return
    temp = marker.with_suffix(".tmp")
    temp.write_text(stamp)
    temp.replace(marker)


def global_reset(current, stamp):
    # A Global Theme writes kdedefaults/package and drops the local override.
    # A color edit alone must never take ownership of the Plasma style.
    return (current == "default" and stamp != "missing" and marker.is_file()
            and marker.read_text() != stamp and not PAUSED.exists() and enabled()
            and read(("plasmarc", "Theme", "name")) is None
            and read(("kdedefaults/plasmarc", "Theme", "name")) == "default")


def refresh():
    settings = load_file(preset)
    if not settings:
        sys.exit("Missing or damaged popup settings. Reapply the theme.")
    # The watcher also runs on Plasma and KWin binary updates. Keep the
    # installed theme intact if the new environment fails its checks.
    subprocess.run(["bash", root / "install.sh", "--check", "--no-build-effect"], check=True)
    with tempfile.TemporaryDirectory() as temp:
        theme = Path(temp) / "theme"
        subprocess.run([sys.executable, str(root / "scripts/stage-theme.py"), str(theme)], check=True)
        subprocess.run([sys.executable, str(root / "scripts/adapt-colors.py"), str(theme),
                        settings["radius"], settings["accent"], settings.get("finish", "solid"),
                        str(settings.get("transparency", 16)), settings.get("tooltipRadius","follow")], check=True)
        subprocess.run([sys.executable, root / "scripts/check-theme.py", "--theme", theme,
                        "--assets-only", "--dialogs-only"], check=True)
        subprocess.run([sys.executable, root / "scripts/surface-style.py", "overlay", theme], check=True)
        # Accent adaptation changes widget art too, and heading fills must stay
        # transparent to preserve the rounded popup contour after updates.
        for path in [*theme.glob("**/dialogs/*.svg*"), *theme.glob("**/widgets/*.svg*")]:
            if path.suffix not in (".svg", ".svgz"):
                continue
            target = dest / path.relative_to(theme)
            if target.is_file() and target.read_bytes() == path.read_bytes():
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_suffix(".new")
            shutil.copy2(path, temporary)
            temporary.replace(target)


if sys.argv[1] == "record":
    state.mkdir(parents=True, exist_ok=True)
    # Keep the independent notification look when legacy popup controls are used.
    import importlib.util
    spec = importlib.util.spec_from_file_location("surface_style", root / "scripts/surface-style.py")
    surface = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(surface)
    separate = surface.settings()
    separate["popups"] = dict(radius=sys.argv[2], glass=(sys.argv[4] if len(sys.argv)>4 else "solid")=="glass", transparency=int(sys.argv[5]) if len(sys.argv)>5 else 16)
    surface_record = state / "surfaces.json"
    surface_temp = surface_record.with_suffix(".tmp")
    surface_temp.write_text(json.dumps(separate,indent=2))
    surface_temp.replace(surface_record)
    temp = preset.with_suffix(".tmp")
    temp.write_text(json.dumps({"radius": sys.argv[2], "accent": sys.argv[3],
                                "tooltipRadius": sys.argv[6] if len(sys.argv)>6 else "follow",
                                "finish": sys.argv[4] if len(sys.argv) > 4 else "solid",
                                "transparency": int(sys.argv[5]) if len(sys.argv) > 5 else 16}))
    temp.replace(preset)
elif sys.argv[1] == "remember":
    with locked():
        remember(active_theme(), package_stamp())
elif sys.argv[1] in ("refresh", "watch"):
    watching = sys.argv[1] == "watch"
    if watching:
        # Plasma writes kdeglobals, plasmarc and the package marker separately.
        time.sleep(0.35)
    with locked():
        if PAUSED.exists() or not preset.exists() or not dest.is_dir():
            marker.unlink(missing_ok=True)
            sys.exit(0)
        stamp = package_stamp()
        current = active_theme()
        recover = watching and global_reset(current, stamp)
        if not recover and watching:
            remember(current, stamp)
        if current == THEME or recover:
            refresh()
        if recover:
            # Artwork generation takes time. Respect a new selection made meanwhile.
            current = active_theme()
            if package_stamp() == stamp and global_reset(current, stamp):
                switch_theme(THEME)
                current = active_theme()
            remember(current, stamp)
else:
    sys.exit("Use record, refresh, remember or watch.")
