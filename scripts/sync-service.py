"""Manage the optional systemd user path watcher."""
import os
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
    (units / (name + ".path")).write_text(
        "[Unit]\nDescription=Watch KDE color settings\n[Path]\nPathChanged="
        + str(config / "kdeglobals").replace("%", "%%") + "\nUnit=" + name
        + ".service\n[Install]\nWantedBy=default.target\n")
    systemctl("daemon-reload")
    systemctl("enable", "--now", name + ".path")
elif sys.argv[1] == "disable":
    if (units / (name + ".path")).exists():
        systemctl("disable", "--now", name + ".path")
else:
    sys.exit("Use enable or disable.")
