"""Appearance presets shared by the standalone and native settings panels."""
import json
import re
import sys
from pathlib import Path
import time

ACCENTS = {"system": None, "lavender": "#c4a7e7", "blue": "#64a0eb", "neutral": "#969696"}
RADII = {"small": 12, "medium": 18, "large": 24}


def valid_preset(value):
    if not isinstance(value, dict) or value.get("radius") not in tuple(RADII):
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
    print(json.dumps(load_file(Path(sys.argv[1]))))
