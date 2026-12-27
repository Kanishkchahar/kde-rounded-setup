"""Refresh palette-derived theme assets when KDE colors change."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from looks import load_file

root = Path(__file__).resolve().parent.parent
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
preset = state / "preset.json"
dest = data / "plasma/desktoptheme/Default-Rounded-Popups"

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
elif sys.argv[1] == "refresh":
    if (state / "paused.json").exists() or not preset.exists() or not dest.exists():
        sys.exit(0)
    current = subprocess.check_output(["plasma-apply-desktoptheme", "--list-themes"], text=True, env=dict(os.environ, LC_ALL="C"))
    if not any("Default-Rounded-Popups" in line and "current theme" in line for line in current.splitlines()):
        sys.exit(0)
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
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_suffix(".new")
            shutil.copy2(path, temporary)
            temporary.replace(target)
else:
    sys.exit("Use record or refresh.")
