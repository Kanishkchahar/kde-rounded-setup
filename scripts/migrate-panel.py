"""Retire this project's old sidebar panel after the combined KCM is installed."""
import os
from pathlib import Path
import shutil
import tempfile

home = Path.home()
plugins = home / ".local/lib/qt6/plugins"
combined = plugins / "kwin/effects/configs/kwin_shapecorners_config.so"
if not combined.is_file():
    raise SystemExit("Install the combined effect settings before retiring the old panel.")
data = Path(os.environ.get("XDG_DATA_HOME", home / ".local/share"))
state = Path(os.environ.get("XDG_STATE_HOME", home / ".local/state")) / "kde-rounded-setup"
legacy = [plugins / "plasma/kcms/systemsettings/kcm_kde_rounded_setup.so",
          data / "applications/kcm_kde_rounded_setup.desktop"]
existing = [path for path in legacy if path.exists() or path.is_symlink()]
if existing:
    state.mkdir(parents=True, exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix="retired-panel-", dir=state))
    # Preserve both files before removing either entry. Saved appearance is untouched.
    for path in existing:
        shutil.copy2(path, backup / path.name, follow_symlinks=False)
    for path in existing:
        path.unlink()
    print(f"Duplicate settings panel retired. Backup: {backup}")
