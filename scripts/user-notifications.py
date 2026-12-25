"""Install the patched notification applet per user, with a guarded rollback."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import subprocess
import tempfile

state = Path(os.environ.get("XDG_STATE_HOME", Path.home() / ".local/state")) / "kde-rounded-setup"
manifest = state / "user-notifications.json"
target = Path.home() / ".local/lib/qt6/plugins/plasma/applets/org.kde.plasma.notifications.so"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


if len(sys.argv) != 2:
    sys.exit("Pass the built applet path or --remove.")
previous = json.loads(manifest.read_text()) if manifest.exists() else {}
if target.is_symlink() or (target.exists() and previous.get("sha256") != digest(target)):
    sys.exit(f"Refusing to overwrite an unrelated or modified file: {target}")
if sys.argv[1] == "--remove":
    if not previous:
        sys.exit("No user notification applet installation recorded.")
    target.unlink(missing_ok=True)
    manifest.unlink()
else:
    source = Path(sys.argv[1]).resolve(strict=True)
    subprocess.run([sys.executable,str(Path(__file__).with_name('surface-style.py')),'prepare'],check=True)
    state.mkdir(parents=True, exist_ok=True)
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as temporary:
        staged = Path(temporary) / target.name
        shutil.copy2(source, staged)
        record = {"target": str(target), "sha256": digest(staged), "separateStyle": True}
        staged.replace(target)
    manifest.write_text(json.dumps(record, indent=2))
print("Notification applet updated. Restart Plasma Shell or log out and back in to load it.")
