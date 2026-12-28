"""Install or remove only this project's user-local Wayland effect files."""
import hashlib
import json
import os
from pathlib import Path
from itertools import chain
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
        if destination == runtime / "install.sh":
            # Some ZIP extractors discard the Unix executable bit.
            copy.chmod(copy.stat().st_mode | 0o100)
        copy.replace(destination)


if len(sys.argv) != 2:
    sys.exit("Expected the effect build directory or --remove.")
remove = sys.argv[1] == "--remove"
build = Path(sys.argv[1])
previous = json.loads(manifest.read_text()) if manifest.exists() else {}
if remove and not previous:
    sys.exit("No user effect installation recorded.")

# Keep the helpers and their assets alongside the installed panel. Track them
# with the same ownership checks and transactional replacement as the plugins.
root = Path(__file__).resolve().parents[1]
runtime = data / "kde-rounded-setup/runtime"
# Only retire files this installer previously owned and that the user hasn't edited.
legacy = [data / "applications/rounded-setup.desktop", runtime / "uninstall.sh",
          runtime / "scripts/plugin-path.py"]
for pattern in ("install.sh", "scripts/*.py", "assets/profiles/*.json", "assets/plasma/**/*"):
    for source in root.glob(pattern):
        if source.is_file():
            targets[source] = runtime / source.relative_to(root)
            if source.is_relative_to(root / "assets"):
                legacy.append(runtime / source.relative_to(root / "assets"))
retired = [path for path in legacy if str(path) in previous and not path.is_symlink()
           and path.is_file() and previous[str(path)] == digest(path)]
# Register the per-user Qt plugin directory for the next Plasma session.
# Versions before the single installer wrote the same file outside the manifest.
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
environment = config / "environment.d/kde-rounded-setup.conf"
if remove:
    targets = {source: path for source, path in targets.items() if str(path) in previous}
    if str(environment) in previous:
        targets["environment"] = environment
for name, target in targets.items():
    if target.is_symlink() or (target.exists() and previous.get(str(target)) != digest(target)):
        sys.exit(f"Refusing to overwrite an unrelated or modified file: {target}")
    if not remove and not (build / name).is_file():
        sys.exit(f"Missing build output: {name}")

state.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(dir=state) as tmp:
    if not remove:
        paths = [str(plugins)] + [p for p in os.environ.get("QT_PLUGIN_PATH", "").split(":")
                                  if p and p != str(plugins)]
        entry = Path(tmp) / environment.name
        entry.write_text("QT_PLUGIN_PATH=" + json.dumps(":".join(paths)) + "\n")
        if environment.is_symlink() or (environment.exists() and
                digest(environment) not in (previous.get(str(environment)), digest(entry))):
            sys.exit(f"Refusing to overwrite a modified plugin path: {environment}")
        targets[entry] = environment
    backups = {}
    try:
        for name, target in chain(targets.items(), ((None, path) for path in retired)):
            backup = Path(tmp) / str(len(backups))
            if target.exists():
                shutil.copy2(target, backup)
            backups[target] = backup
            if remove or name is None:
                target.unlink(missing_ok=True)
            else:
                replace(build / name, target)
        if remove:
            manifest.unlink()
        else:
            record = Path(tmp) / manifest.name
            record.write_text(json.dumps({str(p): digest(p) for p in targets.values()}, indent=2))
            if not previous and os.environ.get("ROUNDED_FIRST_SETUP") == "1":
                # Only the outer installer can confirm successful style activation.
                (state / "setup-incomplete").touch()
            record.replace(manifest)
    except OSError:
        for target, backup in backups.items():
            if backup.exists():
                replace(backup, target)
            else:
                target.unlink(missing_ok=True)
        raise
if remove:
    print("User effect removed. Sign out and back in to finish unloading it from KWin.")
else:
    print("Reopen System Settings → Desktop Effects → Rounded Setup to see the installed controls.")
    print("Sign out and back in to load the installed KWin plugin.")
