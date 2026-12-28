"""Appearance presets for the installer and Desktop Effects panel."""
import json
import re
import sys
from pathlib import Path
import time

ACCENTS = {"system": None, "lavender": "#c4a7e7", "blue": "#64a0eb", "neutral": "#969696"}
RADII = {"small": 12, "medium": 18, "large": 24, "square": 0}


def look(size, accent, strength, duration):
    radius = RADII[size]
    advanced = dict(activeRadius=radius, inactiveRadius=radius, duration=duration,
                    squircle=True, squircleness=strength, outline=3, inactiveOutline=3, skipTileOutline=False)
    for side, alpha in (("active", 255), ("inactive", 204)):
        advanced.update({side+"PrimaryAlpha": alpha, side+"PrimaryPalette": True,
                         side+"PrimaryRole": 12, side+"PrimaryCustom": False,
                         side+"PrimaryGradient": False, side+"SecondWidth": 0,
                         side+"OuterWidth": 0})
    return dict(radius=size, accent=accent, glass=False, transparency=16, advanced=advanced)


profiles = Path(__file__).resolve().parents[1] / "assets/profiles"
LIGHTWEIGHT = json.loads((profiles / "lightweight-effect.json").read_text())
LOOKS = {
    "Minimal": look("small", "neutral", 0.25, 180),
    "Glass": json.loads((profiles / "default.json").read_text()),
    "Soft": look("medium", "lavender", 0.65, 220),
    "Extra Rounded": look("large", "system", 0.8, 200),
}


# The desktop tour uses KWin blur for windows only. Keep app rules,
# animation speed and the color watcher under the user's control.
demo = {key: value for key, value in LOOKS["Glass"].items()
        if key not in ("motion", "effect", "advanced")}
demo["windowBlur"] = True
demo["advanced"] = {key: value for key, value in LOOKS["Glass"]["advanced"].items()
                    if key not in ("appRules", "inclusions", "exclusions")}
demo["advanced"].update(activeRadius=20, inactiveRadius=20, squircle=False,
                        duration=180, activePrimaryAlpha=230, inactivePrimaryAlpha=140,
                        skipMaximized=True)
LOOKS["Match the demo"] = demo


LEGACY_SHADOW_KEYS = {"nativeShadows", "shadow", "inactiveShadow"} | {
    side + "Shadow" + field
    for side in ("active", "inactive")
    for field in ("Color", "Alpha", "Custom", "Palette", "Role")
}


def without_legacy_shadows(values):
    return {key: value for key, value in values.items() if key not in LEGACY_SHADOW_KEYS}


def valid_preset(value):
    if not isinstance(value, dict) or value.get("radius") not in tuple(RADII):
        return False
    if value.get("tooltipRadius", "follow") not in ("follow", *RADII):
        return False
    transparency = value.get("transparency", 16)
    if type(transparency) is not int or not 0 <= transparency <= 100:
        return False
    accent = value.get("accent")
    return isinstance(accent, str) and (accent in ACCENTS or bool(re.fullmatch("#[0-9a-fA-F]{6}", accent)))


def load_file(path):
    if not path.exists():
        return {}
    try:
        data = json.loads(path.read_text())
        if isinstance(data, dict):
            if path.name == "preset.json":
                if valid_preset(data):
                    return data
            else:
                valid = {key: value for key, value in data.items() if valid_preset(value)
                         and all(type(value.get(k, False)) is bool for k in ("motion", "effect", "sync", "glass", "blur", "windowBlur"))
                         and isinstance(value.get("advanced", {}), dict)}
                for value in valid.values():
                    if "advanced" in value:
                        value["advanced"] = without_legacy_shadows(value["advanced"])
                if len(valid) == len(data):
                    return valid
                data = valid
        else:
            data = {}
    except (ValueError, UnicodeError):
        data = {}
    backup = path.with_suffix(f".damaged-{time.time_ns()}.json")
    path.rename(backup)
    print(f"Invalid settings preserved in {backup}", file=sys.stderr)
    if data and path.name != "preset.json":
        path.write_text(json.dumps(data, indent=2))
        return data
    return {}


if __name__ == "__main__":
    print(json.dumps(LOOKS if len(sys.argv) == 1 else load_file(Path(sys.argv[1]))))
