#!/usr/bin/env python3
"""Read and apply the supported ShapeCorners controls."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup/settings.json"
# UI names, KConfig keys, and upstream defaults.
FIELDS = {
    "activeRadius": ("Size", 18),
    "inactiveRadius": ("InactiveCornerRadius", 20),
    "squircle": ("UseSquircleShape", True),
    "squircleness": ("Squircleness", 0.55),
    "duration": ("AnimationDuration", 250),
    "outline": ("OutlineThickness", 1.0),
    "inactiveOutline": ("InactiveOutlineThickness", 1.0),
    "nativeShadows": ("UseNativeDecorationShadows", True),
    "shadow": ("ShadowSize", 60),
    "inactiveShadow": ("InactiveShadowSize", 40),
    "skipTiled": ("DisableRoundTile", True),
    "skipMaximized": ("DisableRoundMaximize", True),
    "skipFullscreen": ("DisableRoundFullScreen", True),
}


def read(key, default):
    result = subprocess.run(["kreadconfig6", "--file", str(config / "kwinrc"),
                             "--group", "Round-Corners", "--key", key,
                             "--default", str(default).lower()], capture_output=True, text=True, check=True)
    value = result.stdout.strip()
    try:
        if isinstance(default, bool):
            return value.lower() == "true"
        return type(default)(value)
    except ValueError:
        return default


if sys.argv[1] == "read":
    if not shutil.which("kreadconfig6"):
        print(json.dumps({name: default for name, (_, default) in FIELDS.items()}))
    else:
        print(json.dumps({name: read(key, default) for name, (key, default) in FIELDS.items()}))
elif sys.argv[1] == "apply":
    values = json.loads(sys.argv[2])
    # Extend the original restore record before changing additional keys.
    saved = json.loads(state.read_text())
    existing = {tuple(row[:3]) for row in saved["values"]}
    for name, (key, default) in FIELDS.items():
        if name not in values:
            continue
        identity = ("kwinrc", "Round-Corners", key)
        if identity not in existing:
            result = subprocess.run(["kreadconfig6", "--file", str(config / "kwinrc"),
                                     "--group", "Round-Corners", "--key", key,
                                     "--default", "__MISSING__"], capture_output=True, text=True, check=True)
            old = result.stdout.strip()
            saved["values"].append([*identity, None if old == "__MISSING__" else old])
    temporary = state.with_suffix(".tmp")
    temporary.write_text(json.dumps(saved, indent=2))
    temporary.replace(state)
    for name, (key, default) in FIELDS.items():
        if name not in values:
            continue
        value = values[name]
        if isinstance(default, bool):
            if not isinstance(value, bool):
                sys.exit("Invalid boolean: " + name)
            value = str(value).lower()
        else:
            limits = {"activeRadius": 100, "inactiveRadius": 100, "squircleness": 1, "duration": 2000,
                      "outline": 20, "inactiveOutline": 20, "shadow": 200, "inactiveShadow": 200}
            if not isinstance(value, (float, int)) or not 0 <= value <= limits[name]:
                sys.exit("Invalid value: " + name)
        subprocess.run(["kwriteconfig6", "--file", str(config / "kwinrc"),
                        "--group", "Round-Corners", "--key", key, str(value)], check=True)
    subprocess.run(["kwriteconfig6", "--file", str(config / "kwinrc"),
                    "--group", "Plugins", "--key", "shapecornersEnabled", "true"], check=True)
    if shutil.which("qdbus6"):
        subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                        "org.kde.kwin.Effects.loadEffect", "kwin4_effect_shapecorners"], capture_output=True)
        subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                        "org.kde.kwin.Effects.reconfigureEffect", "kwin4_effect_shapecorners"],
                       capture_output=True)
else:
    sys.exit("Use read or apply JSON")
