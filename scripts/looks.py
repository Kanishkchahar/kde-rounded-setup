"""Appearance presets shared by the standalone and native settings panels."""
import json
import re
import sys
from pathlib import Path
import time

ACCENTS = {"system": None, "lavender": "#c4a7e7", "blue": "#64a0eb", "neutral": "#969696"}
RADII = {"small": 12, "medium": 18, "large": 24, "square": 0}


def look(size, accent, strength, duration, shadow, glass=False):
    radius = RADII[size]
    advanced = dict(activeRadius=radius, inactiveRadius=radius, duration=duration,
                    squircle=True, squircleness=strength, nativeShadows=False,
                    shadow=shadow, inactiveShadow=shadow-10, activeShadowAlpha=100,
                    inactiveShadowAlpha=58, outline=1, inactiveOutline=1)
    for side, alpha in (("active", 44), ("inactive", 25)):
        advanced.update({side+"PrimaryAlpha": alpha, side+"PrimaryPalette": True,
                         side+"PrimaryRole": 0, side+"PrimaryCustom": False,
                         side+"PrimaryGradient": False, side+"SecondWidth": 0,
                         side+"OuterWidth": 0, side+"ShadowColor": "#000000",
                         side+"ShadowCustom": True, side+"ShadowPalette": False})
    return dict(radius=size, accent=accent, glass=glass, transparency=16, advanced=advanced)


LOOKS = {
    "Minimal": look("small", "neutral", 0.25, 180, 42),
    "Glass": look("large", "system", 0.55, 200, 68, True),
    "Soft": look("medium", "lavender", 0.65, 220, 60),
    "Extra Rounded": look("large", "system", 0.8, 200, 62),
}


# Glass is the default appearance, with the same lighter window settings as the installer.
LIGHTWEIGHT = json.loads((Path(__file__).resolve().parents[1] / "profiles/lightweight-effect.json").read_text())
LOOKS["Glass"] = json.loads((Path(__file__).resolve().parents[1] / "profiles/default.json").read_text())

def valid_preset(value):
    if not isinstance(value, dict) or value.get("radius") not in tuple(RADII):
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
                         and all(type(value.get(k, False)) is bool for k in ("motion", "effect", "sync", "glass"))
                         and isinstance(value.get("advanced", {}), dict)}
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
