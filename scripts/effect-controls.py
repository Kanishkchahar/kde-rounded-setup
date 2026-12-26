#!/usr/bin/env python3
"""Read and apply the supported ShapeCorners controls."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup/settings.json"
# UI names, KConfig keys, and upstream defaults.
FIELDS = {
    "activeRadius": ("Size", 18),
    "inactiveRadius": ("InactiveCornerRadius", 18),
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

# Additional controls use the same KConfig names as the bundled effect.
EXTRA = []
def add(name, key, label, kind, default, maximum=None):
    FIELDS[name] = (key, default)
    EXTRA.append(dict(name=name, label=label, kind=kind, maximum=maximum))

for layer, prefix in [("Primary", ""), ("Second", "Second"), ("Outer", "Outer")]:
    for side, inactive in [("Active", False), ("Inactive", True)]:
        stem = ("Inactive" if inactive else "") + prefix + "Outline"
        name = side.lower() + layer
        label = side + " " + layer.lower() + " outline"
        if prefix:
            add(name + "Width", stem + "Thickness", label + " width", "decimal",
                0.0 if prefix == "Outer" else 1.0, 20)
        add(name + "Color", stem + "Color", label + " color", "color",
            "255,255,255" if prefix == "Second" else "0,0,0")
        alpha = ("Inactive" if inactive else "Active") + prefix + "OutlineAlpha"
        add(name + "Alpha", alpha, label + " opacity", "int", 85 if prefix == "Second" else 255, 255)
        add(name + "Gradient", stem + "IsGradient", label + " gradient", "bool", False)
        add(name + "Color2", stem + "Color2", label + " end color", "color",
            "255,255,255" if prefix == "Second" else "0,0,0")
        add(name + "Angle", stem + "GradientAngle", label + " gradient angle", "int", 45, 360)
        add(name + "Custom", ("Inactive" if inactive else "Active") + prefix + "OutlineUseCustom",
            label + " custom color", "bool", True)
        add(name + "Palette", ("Inactive" if inactive else "Active") + prefix + "OutlineUsePalette",
            label + " palette color", "bool", False)
        add(name + "Role", ("Inactive" if inactive else "Active") + prefix + "OutlinePalette",
            label + " palette role", "role", 12, 20)

for side, inactive in [("Active", False), ("Inactive", True)]:
    prefix = "Inactive" if inactive else ""
    mode = side.lower() + "Shadow"
    add(mode + "Color", prefix + "ShadowColor", side + " shadow color", "color", "0,0,0")
    add(mode + "Alpha", side + "ShadowAlpha", side + " shadow opacity", "int", 64 if inactive else 128, 255)
    add(mode + "Custom", side + "ShadowUseCustom", side + " shadow custom color", "bool", False)
    add(mode + "Palette", side + "ShadowUsePalette", side + " shadow palette color", "bool", False)
    add(mode + "Role", side + "ShadowPalette", side + " shadow palette role", "role", 11, 20)

for name, key, label, default in [
    ("markTranslucent", "MarkWindowsTranslucent", "Repaint behind rounded corners", True),
    ("includeNormal", "IncludeNormalWindows", "Round normal windows", True),
    ("includePopups", "IncludePopups", "Round menus, tooltips and notifications", False),
    ("includeDialogs", "IncludeDialogs", "Round dialogs", True),
    ("skipTileOutline", "DisableOutlineTile", "Hide outlines on tiled windows", True),
    ("skipMaxOutline", "DisableOutlineMaximize", "Hide outlines on maximized windows", True),
    ("skipFullOutline", "DisableOutlineFullScreen", "Hide outlines on fullscreen windows", True),
]:
    add(name, key, label, "bool", default)

add("inclusions", "Inclusions", "Included window classes (comma-separated)", "text", "")
add("exclusions", "Exclusions", "Excluded window classes (comma-separated)", "text", "")

def color_hex(value):
    if value.lower() in ("black", "white"):
        return "#000000" if value.lower() == "black" else "#ffffff"
    if re.fullmatch(r"#[0-9a-fA-F]{6}", value):
        return value.lower()
    try:
        rgb = [int(part) for part in value.split(",")[:3]]
        if len(rgb) == 3 and all(0 <= part <= 255 for part in rgb):
            return "#" + "".join(f"{part:02x}" for part in rgb)
    except ValueError:
        pass
    return "#000000"

COLOR_NAMES = {field["name"] for field in EXTRA if field["kind"] == "color"}
EXTRA_BY_NAME = {field["name"]: field for field in EXTRA}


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


if sys.argv[1] == "schema":
    print(json.dumps({name: key for name, (key, _) in FIELDS.items()}))
elif sys.argv[1] == "fields":
    print(json.dumps(EXTRA))
elif sys.argv[1] in ("read", "defaults"):
    if sys.argv[1] == "defaults" or not shutil.which("kreadconfig6"):
        print(json.dumps({name: color_hex(default) if name in COLOR_NAMES else default
                          for name, (_, default) in FIELDS.items()}))
    else:
        values = {name: read(key, default) for name, (key, default) in FIELDS.items()}
        for name in COLOR_NAMES:
            values[name] = color_hex(values[name])
        print(json.dumps(values))
elif sys.argv[1] in ("apply", "validate", "keys"):
    values = json.loads(sys.argv[2])
    if not isinstance(values, dict) or not values or values.keys() - FIELDS.keys():
        sys.exit("Expected supported window settings")
    changes = []
    for name, (key, default) in FIELDS.items():
        if name not in values:
            continue
        value = values[name]
        if type(default) is int and type(value) is not int:
            sys.exit("Expected an integer: " + name)
        if type(default) is float and type(value) not in (float, int):
            sys.exit("Expected a number: " + name)
        if name in ("inclusions", "exclusions"):
            if not isinstance(value, str) or any(c in value for c in "\r\n\0"):
                sys.exit("Invalid window classes: " + name)
        elif name in COLOR_NAMES:
            if not isinstance(value, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
                sys.exit("Invalid color: " + name)
            value = ",".join(str(int(value[i:i+2], 16)) for i in (1, 3, 5))
        elif name in EXTRA_BY_NAME and not isinstance(default, bool):
            maximum = EXTRA_BY_NAME[name]["maximum"]
            if not isinstance(value, (int, float)) or not 0 <= value <= maximum:
                sys.exit("Invalid value: " + name)
        elif isinstance(default, bool):
            if not isinstance(value, bool):
                sys.exit("Invalid boolean: " + name)
            value = str(value).lower()
        else:
            limits = {"activeRadius": 100, "inactiveRadius": 100, "squircleness": 1, "duration": 2000,
                      "outline": 20, "inactiveOutline": 20, "shadow": 200, "inactiveShadow": 200}
            if not isinstance(value, (float, int)) or not 0 <= value <= limits[name]:
                sys.exit("Invalid value: " + name)
        changes.append((key, value))
    if sys.argv[1] == "validate":
        sys.exit(0)
    if sys.argv[1] == "keys":
        print(json.dumps([key for key, _ in changes]))
        sys.exit(0)
    # Extend the original restore record before changing additional keys.
    if state.exists():
        saved = json.loads(state.read_text())
    else:
        sys.exit("Install the theme before changing window settings.")
    existing = {tuple(row[:3]) for row in saved["values"]}
    plugin = ("kwinrc", "Plugins", "kwin4_effect_shapecornersEnabled")
    if plugin not in existing:
        result = subprocess.run(["kreadconfig6", "--file", str(config / "kwinrc"),
                                 "--group", plugin[1], "--key", plugin[2],
                                 "--default", "__MISSING__"], capture_output=True, text=True, check=True)
        old = result.stdout.strip()
        saved["values"].append([*plugin, None if old == "__MISSING__" else old])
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
    for key, value in changes:
        subprocess.run(["kwriteconfig6", "--file", str(config / "kwinrc"),
                        "--group", "Round-Corners", "--key", key, str(value)], check=True)
    subprocess.run(["kwriteconfig6", "--file", str(config / "kwinrc"),
                    "--group", "Plugins", "--key", "kwin4_effect_shapecornersEnabled", "true"], check=True)
    if shutil.which("qdbus6"):
        load_result = subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                        "org.kde.kwin.Effects.loadEffect", "kwin4_effect_shapecorners"],
                        capture_output=True, text=True)
        reconf_result = subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                        "org.kde.kwin.Effects.reconfigureEffect", "kwin4_effect_shapecorners"],
                       capture_output=True, text=True)
        if reconf_result.returncode != 0 or reconf_result.stdout.strip() == "false":
            print("Warning: KWin settings were saved, but kwin4_effect_shapecorners could not be loaded or reconfigured.", file=sys.stderr)
else:
    sys.exit("Use read or apply JSON")
