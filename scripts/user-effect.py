"""Install or remove only this project's user-local Wayland effect files."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

plugins = Path.home() / ".local/lib/qt6/plugins"
data = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
manifest = state / "user-effect.json"
targets = {
    "bin/kwin/effects/configs/kwin_shapecorners_config.so": plugins / "kwin/effects/configs/kwin_shapecorners_config.so",
    "bin/kwin/effects/plugins/kwin4_effect_shapecorners.so": plugins / "kwin/effects/plugins/kwin4_effect_shapecorners.so",
    "src/shaders/shapecorners.frag": data / "kwin/shaders/shapecorners.frag",
    "src/shaders/shapecorners_core.frag": data / "kwin/shaders/shapecorners_core.frag",
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def replace(source, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        copy = Path(tmp) / destination.name
        shutil.copy2(source, copy)
        copy.replace(destination)


if len(sys.argv) != 2:
    sys.exit("Expected the effect build directory or --remove.")
remove = sys.argv[1] == "--remove"
build = Path(sys.argv[1])
previous = json.loads(manifest.read_text()) if manifest.exists() else {}
if remove and not previous:
    sys.exit("No user effect installation recorded.")
for name, target in targets.items():
    if target.is_symlink() or (target.exists() and previous.get(str(target)) != digest(target)):
        sys.exit(f"Refusing to overwrite an unrelated or modified file: {target}")
    if not remove and not (build / name).is_file():
        sys.exit(f"Missing build output: {name}")

state.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(dir=state) as tmp:
    backups = {}
    try:
        for name, target in targets.items():
            backup = Path(tmp) / target.name
            if target.exists():
                shutil.copy2(target, backup)
            backups[target] = backup
            if remove:
                target.unlink(missing_ok=True)
            else:
                replace(build / name, target)
        if remove:
            manifest.unlink()
        else:
            record = Path(tmp) / manifest.name
            record.write_text(json.dumps({str(p): digest(p) for p in targets.values()}, indent=2))
            record.replace(manifest)
    except OSError:
        for target, backup in backups.items():
            if backup.exists():
                replace(backup, target)
            else:
                target.unlink(missing_ok=True)
        raise
print("User effect removed." if remove else "Combined user effect installed.")
print("Reopen System Settings. Log out and back in for KWin to load the effect.")
