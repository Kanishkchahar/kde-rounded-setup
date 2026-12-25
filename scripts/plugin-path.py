"""Make the bundled user plugin available in future Plasma sessions."""
import json
import os
from pathlib import Path

plugins = str(Path.home() / ".local/lib/qt6/plugins")
paths = [plugins] + [p for p in os.environ.get("QT_PLUGIN_PATH", "").split(":")
                     if p and p != plugins]
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
directory = config / "environment.d"
directory.mkdir(parents=True, exist_ok=True)
(directory / "kde-rounded-setup.conf").write_text(
    "QT_PLUGIN_PATH=" + json.dumps(":".join(paths)) + "\n")
