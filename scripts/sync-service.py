"""Manage the optional systemd user path watcher."""
import os
import shutil
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
units = config / "systemd/user"
name = "kde-rounded-colors"

def systemctl(*args):
    subprocess.run(["systemctl", "--user", *args], check=True)

def quote(value):
    return '"' + str(value).replace("\\", "\\\\").replace('"', '\\"').replace('%', '%%') + '"'

if sys.argv[1] == "enable":
    units.mkdir(parents=True, exist_ok=True)
    (units / (name + ".service")).write_text(
        "[Unit]\nDescription=Refresh KDE Rounded colors\n[Service]\nType=oneshot\nExecStart="
        + quote(sys.executable) + " " + quote(root / "scripts/sync.py") + " refresh\n")
    binaries = [shutil.which(cmd) for cmd in ("plasmashell", "kwin_wayland", "kwin_x11")]
    watch = "".join("PathChanged=" + path.replace("%", "%%") + "\n" for path in binaries if path)
    (units / (name + ".path")).write_text(
        "[Unit]\nDescription=Watch KDE color settings\n[Path]\nPathChanged="
        + str(config / "kdeglobals").replace("%", "%%") + "\n" + watch + "Unit=" + name
        + ".service\n[Install]\nWantedBy=default.target\n")
    systemctl("daemon-reload")
    systemctl("enable", name + ".path")
    systemctl("restart", name + ".path")
elif sys.argv[1] == "disable":
    if (units / (name + ".path")).exists():
        systemctl("disable", "--now", name + ".path")
else:
    sys.exit("Use enable or disable.")
